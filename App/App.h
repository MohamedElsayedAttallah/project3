/**
 * App.h
 *
 *  Created on: 4/28/2026
 *  Author    : Team32
 *
 *  Application layer for the Auto-Cooler project.
 *  Contains all initialization and the Mealy State Machine logic.
 */

#ifndef APP_H
#define APP_H

/**
 * @brief  Initialize all peripherals: RCC, GPIO, PWM, LCD, ADC.
 */
void App_Init(void);

/**
 * @brief  Run one iteration of the Mealy State Machine.
 *         Reads temperature, updates fan speed, LCD, and alarm LED.
 *         Must be called repeatedly from the main loop.
 */
void App_Run(void);

#endif /* APP_H */
