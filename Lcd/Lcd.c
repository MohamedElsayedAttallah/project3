/**
 * Lcd.c
 *
 *  Created on: 4/28/2026
 *  Author    : Team32
 */

#include "Lcd.h"
#include "Gpio.h"
#include "Utils.h"

/* ------------------------------------------------------------------ */
/*  Private: microsecond-level busy-wait (approximate at 16 MHz HSI)  */
/* ------------------------------------------------------------------ */
static void Lcd_DelayUs(uint32 us)
{
    for (volatile uint32 i = 0; i < us * 4; i++)
    {
        /* busy wait */
    }
}

/* ------------------------------------------------------------------ */
/*  Private: pulse the Enable pin (high → low) to latch data          */
/* ------------------------------------------------------------------ */
static void Lcd_PulseEnable(void)
{
    Gpio_WritePin(LCD_EN_PORT, LCD_EN_PIN, HIGH);
    Lcd_DelayUs(2);
    Gpio_WritePin(LCD_EN_PORT, LCD_EN_PIN, LOW);
    Lcd_DelayUs(100);
}

/* ------------------------------------------------------------------ */
/*  Private: write one nibble (4 bits) to the data pins               */
/* ------------------------------------------------------------------ */
static void Lcd_SendNibble(uint8 nibble)
{
    Gpio_WritePin(LCD_D4_PORT, LCD_D4_PIN, (nibble >> 0) & 0x01);
    Gpio_WritePin(LCD_D5_PORT, LCD_D5_PIN, (nibble >> 1) & 0x01);
    Gpio_WritePin(LCD_D6_PORT, LCD_D6_PIN, (nibble >> 2) & 0x01);
    Gpio_WritePin(LCD_D7_PORT, LCD_D7_PIN, (nibble >> 3) & 0x01);
    Lcd_PulseEnable();
}

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

void Lcd_SendCommand(uint8 cmd)
{
    Gpio_WritePin(LCD_RS_PORT, LCD_RS_PIN, LOW);  /* RS = 0 → command */
    Lcd_SendNibble(cmd >> 4);                     /* High nibble first */
    Lcd_SendNibble(cmd & 0x0F);                   /* Low nibble second */
    Lcd_DelayUs(2000);                            /* Wait for command */
}

void Lcd_SendData(uint8 data)
{
    Gpio_WritePin(LCD_RS_PORT, LCD_RS_PIN, HIGH); /* RS = 1 → data */
    Lcd_SendNibble(data >> 4);
    Lcd_SendNibble(data & 0x0F);
    Lcd_DelayUs(100);
}

void Lcd_Init(void)
{
    /* Configure GPIO pins as outputs (push-pull) */
    Gpio_Init(LCD_RS_PORT, LCD_RS_PIN, GPIO_OUTPUT, GPIO_PUSH_PULL);
    Gpio_Init(LCD_EN_PORT, LCD_EN_PIN, GPIO_OUTPUT, GPIO_PUSH_PULL);
    Gpio_Init(LCD_D4_PORT, LCD_D4_PIN, GPIO_OUTPUT, GPIO_PUSH_PULL);
    Gpio_Init(LCD_D5_PORT, LCD_D5_PIN, GPIO_OUTPUT, GPIO_PUSH_PULL);
    Gpio_Init(LCD_D6_PORT, LCD_D6_PIN, GPIO_OUTPUT, GPIO_PUSH_PULL);
    Gpio_Init(LCD_D7_PORT, LCD_D7_PIN, GPIO_OUTPUT, GPIO_PUSH_PULL);

    /* LCD power-on initialization sequence (HD44780 datasheet) */
    DelayMs(50);    /* Wait > 40 ms after VCC rises to 2.7V */

    Gpio_WritePin(LCD_RS_PORT, LCD_RS_PIN, LOW);

    /* Step 1: send 0x03 three times to reliably enter 8-bit mode */
    Lcd_SendNibble(0x03);
    DelayMs(5);             /* Wait > 4.1 ms */
    Lcd_SendNibble(0x03);
    Lcd_DelayUs(200);       /* Wait > 100 us */
    Lcd_SendNibble(0x03);
    Lcd_DelayUs(200);

    /* Step 2: switch to 4-bit mode */
    Lcd_SendNibble(0x02);
    Lcd_DelayUs(200);

    /* Step 3: Function Set — 4-bit, 2-line, 5×8 font */
    Lcd_SendCommand(LCD_CMD_4BIT_2LINE);

    /* Step 4: Display ON, cursor OFF, blink OFF */
    Lcd_SendCommand(LCD_CMD_DISPLAY_ON);

    /* Step 5: Clear display */
    Lcd_SendCommand(LCD_CMD_CLEAR);
    DelayMs(2);

    /* Step 6: Entry mode — increment cursor, no display shift */
    Lcd_SendCommand(LCD_CMD_ENTRY_MODE);
}

void Lcd_SetCursor(uint8 row, uint8 col)
{
    uint8 addr;

    if (row == 0)
    {
        addr = LCD_ROW0_ADDR + col;
    }
    else
    {
        addr = LCD_ROW1_ADDR + col;
    }

    Lcd_SendCommand(LCD_CMD_SET_CURSOR | addr);
}

void Lcd_WriteString(const char* str)
{
    while (*str != '\0')
    {
        Lcd_SendData((uint8)*str);
        str++;
    }
}

void Lcd_Clear(void)
{
    Lcd_SendCommand(LCD_CMD_CLEAR);
    DelayMs(2);
}
