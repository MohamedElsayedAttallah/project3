/**
 * App.c
 *
 *  Created on: 4/28/2026
 *  Author    : Team32
 *
 *  Application layer for the Auto-Cooler project.
 *  Implements peripheral initialization and the Mealy State Machine.
 *
 *  Hardware:
 *    PA0  → LM35 analog output  (ADC1 Channel 0)
 *    PA6  → BC547 base via 1kΩ  (TIM3 CH1, AF2 — PWM for DC fan)
 *    PB4–PB7  → LCD D4–D7       (4-bit data bus)
 *    PC0  → LCD RS
 *    PC1  → LCD EN
 *    PC2  → Alarm LED (via 330Ω)
 */

#include "App.h"
#include "Gpio.h"
#include "Rcc.h"
#include "Adc.h"
#include "Pwm.h"
#include "Timer.h"
#include "Lcd.h"
#include "Utils.h"

/* ================================================================== */
/*  Pin Definitions                                                    */
/* ================================================================== */
#define ALARM_LED_PORT      GPIO_C
#define ALARM_LED_PIN       2

#define FAN_TIMER           TIMER3
#define FAN_CHANNEL         CH1

/* PWM time-base: 16 MHz / (PSC+1) / (ARR+1)
 * PSC = 15, ARR = 999  →  16 MHz / 16 / 1000 = 1 kHz            */
#define FAN_PWM_PSC         15U
#define FAN_PWM_ARR         999U

/* ================================================================== */
/*  Temperature Thresholds (in tenths of °C for fixed-point)          */
/* ================================================================== */
#define TEMP_THRESH_LOW     250U    /* 25.0 °C */
#define TEMP_THRESH_MID     300U    /* 30.0 °C */
#define TEMP_THRESH_HIGH    350U    /* 35.0 °C */
#define TEMP_THRESH_OVERHEAT 400U   /* 40.0 °C */

/* ================================================================== */
/*  Mealy State Machine States                                         */
/* ================================================================== */
typedef enum
{
    STATE_IDLE,
    STATE_COOLING,
    STATE_OVERHEAT
} SystemState;

/* ================================================================== */
/*  Module-level Variables                                              */
/* ================================================================== */
static SystemState currentState = STATE_IDLE;
static uint16 temp_x10   = 0;
static uint8  dutyPercent = 0;

/* ADC interrupt-driven readout buffer */
static volatile uint16 g_AdcRawValue  = 0;
static volatile uint8  g_NewDataReady = 0;

/* Sampling period for the Timer2-driven ADC readout */
#define ADC_SAMPLE_PERIOD_MS    100U

/* ================================================================== */
/*  Timer2 Interrupt Callback                                          */
/*  Fires every ADC_SAMPLE_PERIOD_MS.  Reads the ADC result via the   */
/*  ISR (interrupt-driven readout) and stores it in a software buffer. */
/*  Then re-arms the timer for the next sample.                        */
/* ================================================================== */
static void Adc_TimerCallback(void)
{
    /* Trigger a single ADC conversion and read the result */
    Adc_StartConversion();
    g_AdcRawValue  = Adc_ReadSingleChannel();
    g_NewDataReady = 1;

    /* Re-arm Timer2 for the next periodic sample */
    Timer_DelayMsAsync(TIMER2, ADC_SAMPLE_PERIOD_MS, Adc_TimerCallback);
}

/* ================================================================== */
/*  Helper: convert raw ADC value to temperature × 10  (fixed-point)  */
/*  LM35: 10 mV/°C,  ADC 12-bit over 3.3 V                          */
/*  voltage_mV = (raw * 3300) / 4096                                  */
/*  temp_x10   = voltage_mV   (since 10 mV = 1 °C → 1 mV = 0.1 °C)  */
/* ================================================================== */
static uint16 ConvertToTempX10(uint16 raw)
{
    return (uint16)(((uint32)raw * 3300UL) / 4096UL);
}

/* ================================================================== */
/*  Helper: determine fan duty-cycle percentage from temperature       */
/* ================================================================== */
static uint8 GetFanDutyPercent(uint16 temp_x10)
{
    if (temp_x10 < TEMP_THRESH_LOW)
    {
        return 0;    /* Fan OFF */
    }
    else if (temp_x10 < TEMP_THRESH_MID)
    {
        return 33;
    }
    else if (temp_x10 < TEMP_THRESH_HIGH)
    {
        return 66;
    }
    else
    {
        return 100;  /* Full speed */
    }
}

/* ================================================================== */
/*  Helper: write a decimal number to the LCD  (up to 3 digits)       */
/* ================================================================== */
static void Lcd_WriteNumber(uint16 num)
{
    char buf[6];
    uint8 i = 0;

    if (num == 0)
    {
        Lcd_SendData('0');
        return;
    }

    /* Extract digits in reverse */
    while (num > 0 && i < 5)
    {
        buf[i++] = '0' + (num % 10);
        num /= 10;
    }

    /* Print digits in correct order */
    while (i > 0)
    {
        i--;
        Lcd_SendData((uint8)buf[i]);
    }
}

/* ================================================================== */
/*  Helper: update the LCD display                                     */
/*  Line 1:  "Temp: XX.X C"                                          */
/*  Line 2:  "Fan:  XX%"   or   "OVERHEAT!   "                       */
/* ================================================================== */
static void UpdateLcd(uint16 temp_x10, uint8 dutyPercent, SystemState state)
{
    uint16 intPart  = temp_x10 / 10;
    uint16 fracPart = temp_x10 % 10;

    /* ---- Line 1: Temperature ---- */
    Lcd_SetCursor(0, 0);
    Lcd_WriteString("Temp: ");
    Lcd_WriteNumber(intPart);
    Lcd_SendData('.');
    Lcd_WriteNumber(fracPart);
    Lcd_WriteString(" C  ");

    /* ---- Line 2: Fan speed or OVERHEAT ---- */
    Lcd_SetCursor(1, 0);
    if (state == STATE_OVERHEAT)
    {
        Lcd_WriteString("OVERHEAT!       ");
    }
    else
    {
        Lcd_WriteString("Fan:  ");
        Lcd_WriteNumber(dutyPercent);
        Lcd_WriteString("%   ");
    }
}

/* ================================================================== */
/*                     PUBLIC FUNCTIONS                                 */
/* ================================================================== */

void App_Init(void)
{
    /* ---- Clock enable ---- */
    Rcc_Init();
    Rcc_Enable(RCC_GPIOA);
    Rcc_Enable(RCC_GPIOB);
    Rcc_Enable(RCC_GPIOC);
    Rcc_Enable(RCC_TIM3);
    Rcc_Enable(RCC_ADC1);

    /* ---- GPIO: Alarm LED (PC2) ---- */
    Gpio_Init(ALARM_LED_PORT, ALARM_LED_PIN, GPIO_OUTPUT, GPIO_PUSH_PULL);
    Gpio_WritePin(ALARM_LED_PORT, ALARM_LED_PIN, LOW);

    /* ---- GPIO: PA6 as AF2 (TIM3_CH1 PWM output) ---- */
    Gpio_Init(GPIO_A, 6, GPIO_AF, GPIO_PUSH_PULL);
    Gpio_SetAF(GPIO_A, 6, GPIO_AF2);

    /* ---- GPIO: PA0 as analog input (ADC channel 0) ---- */
    Gpio_Init(GPIO_A, 0, GPIO_ANALOG, GPIO_PUSH_PULL);

    /* ---- PWM: TIM3 CH1, 1 kHz ---- */
    Pwm_Init(FAN_TIMER, FAN_CHANNEL, FAN_PWM_PSC, FAN_PWM_ARR);
    Pwm_SetDutyPercent(FAN_TIMER, FAN_CHANNEL, 0);
    Pwm_Start(FAN_TIMER, FAN_CHANNEL);

    /* ---- LCD: 4-bit mode init ---- */
    Lcd_Init();

    /* Show initial display */
    Lcd_SetCursor(0, 0);
    Lcd_WriteString("Temp: --.- C");
    Lcd_SetCursor(1, 0);
    Lcd_WriteString("Fan:  0%");

    /* ---- ADC: 12-bit, channel 0, interrupt-driven via Timer2 ---- */
    Adc_Init(ADC_RES_12BIT);
    Adc_ConfigSingleChannel_OneShot(ADC_CHANNEL_0);

    /* Start periodic ADC sampling using Timer2 interrupt (every 100 ms) */
    Rcc_Enable(RCC_TIM2);
    Timer_DelayMsAsync(TIMER2, ADC_SAMPLE_PERIOD_MS, Adc_TimerCallback);
}

void App_Run(void)
{
    /* Wait for the ISR to deliver a new ADC result */
    if (g_NewDataReady == 0)
    {
        return;  /* No new data yet — yield back to main loop */
    }
    g_NewDataReady = 0;

    /* Convert raw ADC to temperature × 10 */
    temp_x10 = ConvertToTempX10(g_AdcRawValue);

    /* ---- Mealy State Machine ---- */
    switch (currentState)
    {
        /* ====================================================== */
        case STATE_IDLE:
        /* ====================================================== */
            if (temp_x10 >= TEMP_THRESH_LOW)
            {
                /* Transition IDLE → COOLING */
                dutyPercent = GetFanDutyPercent(temp_x10);
                Pwm_SetDutyPercent(FAN_TIMER, FAN_CHANNEL, dutyPercent);
                Gpio_WritePin(ALARM_LED_PORT, ALARM_LED_PIN, LOW);
                UpdateLcd(temp_x10, dutyPercent, STATE_COOLING);
                currentState = STATE_COOLING;
            }
            else
            {
                /* Remain in IDLE — fan OFF */
                dutyPercent = 0;
                Pwm_SetDutyPercent(FAN_TIMER, FAN_CHANNEL, 0);
                Gpio_WritePin(ALARM_LED_PORT, ALARM_LED_PIN, LOW);
                UpdateLcd(temp_x10, dutyPercent, STATE_IDLE);
            }
            break;

        /* ====================================================== */
        case STATE_COOLING:
        /* ====================================================== */
            if (temp_x10 < TEMP_THRESH_LOW)
            {
                /* Transition COOLING → IDLE */
                dutyPercent = 0;
                Pwm_SetDutyPercent(FAN_TIMER, FAN_CHANNEL, 0);
                Gpio_WritePin(ALARM_LED_PORT, ALARM_LED_PIN, LOW);
                UpdateLcd(temp_x10, dutyPercent, STATE_IDLE);
                currentState = STATE_IDLE;
            }
            else if (temp_x10 >= TEMP_THRESH_OVERHEAT)
            {
                /* Transition COOLING → OVERHEAT */
                dutyPercent = 100;
                Pwm_SetDutyPercent(FAN_TIMER, FAN_CHANNEL, 100);
                Gpio_WritePin(ALARM_LED_PORT, ALARM_LED_PIN, HIGH);
                UpdateLcd(temp_x10, dutyPercent, STATE_OVERHEAT);
                currentState = STATE_OVERHEAT;
            }
            else
            {
                /* Remain in COOLING — adjust fan speed */
                dutyPercent = GetFanDutyPercent(temp_x10);
                Pwm_SetDutyPercent(FAN_TIMER, FAN_CHANNEL, dutyPercent);
                Gpio_WritePin(ALARM_LED_PORT, ALARM_LED_PIN, LOW);
                UpdateLcd(temp_x10, dutyPercent, STATE_COOLING);
            }
            break;

        /* ====================================================== */
        case STATE_OVERHEAT:
        /* ====================================================== */
            if (temp_x10 < TEMP_THRESH_OVERHEAT)
            {
                /* Transition OVERHEAT → COOLING */
                dutyPercent = GetFanDutyPercent(temp_x10);
                Pwm_SetDutyPercent(FAN_TIMER, FAN_CHANNEL, dutyPercent);
                Gpio_WritePin(ALARM_LED_PORT, ALARM_LED_PIN, LOW);
                UpdateLcd(temp_x10, dutyPercent, STATE_COOLING);
                currentState = STATE_COOLING;
            }
            else
            {
                /* Remain in OVERHEAT — fan locked at 100% */
                dutyPercent = 100;
                Pwm_SetDutyPercent(FAN_TIMER, FAN_CHANNEL, 100);
                Gpio_WritePin(ALARM_LED_PORT, ALARM_LED_PIN, HIGH);
                UpdateLcd(temp_x10, dutyPercent, STATE_OVERHEAT);
            }
            break;

        default:
            currentState = STATE_IDLE;
            break;
    }
}
