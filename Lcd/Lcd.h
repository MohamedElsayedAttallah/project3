/**
 * Lcd.h
 *
 *  Created on: 4/28/2026
 *  Author    : Team32
 */

#ifndef LCD_H
#define LCD_H

#include "Std_Types.h"

/* LCD Pin Configuration (matching Proteus schematic) */
#define LCD_RS_PORT    GPIO_C
#define LCD_RS_PIN     0
#define LCD_EN_PORT    GPIO_C
#define LCD_EN_PIN     1

#define LCD_D4_PORT    GPIO_B
#define LCD_D4_PIN     4
#define LCD_D5_PORT    GPIO_B
#define LCD_D5_PIN     5
#define LCD_D6_PORT    GPIO_B
#define LCD_D6_PIN     6
#define LCD_D7_PORT    GPIO_B
#define LCD_D7_PIN     7

/* LCD Commands */
#define LCD_CMD_CLEAR           0x01U
#define LCD_CMD_HOME            0x02U
#define LCD_CMD_ENTRY_MODE      0x06U
#define LCD_CMD_DISPLAY_ON      0x0CU
#define LCD_CMD_DISPLAY_OFF     0x08U
#define LCD_CMD_4BIT_2LINE      0x28U
#define LCD_CMD_SET_CURSOR      0x80U

/* LCD Row addresses */
#define LCD_ROW0_ADDR           0x00U
#define LCD_ROW1_ADDR           0x40U

/**
 * @brief  Initialize the LCD in 4-bit mode, 2-line, 5x8 dots.
 *         Configures GPIO pins and sends the initialization sequence.
 */
void Lcd_Init(void);

/**
 * @brief  Send a command byte to the LCD.
 * @param  cmd  Command to send (e.g. LCD_CMD_CLEAR)
 */
void Lcd_SendCommand(uint8 cmd);

/**
 * @brief  Send a data byte (character) to the LCD.
 * @param  data  ASCII character to display
 */
void Lcd_SendData(uint8 data);

/**
 * @brief  Set the cursor position on the LCD.
 * @param  row  Row number (0 or 1)
 * @param  col  Column number (0–15)
 */
void Lcd_SetCursor(uint8 row, uint8 col);

/**
 * @brief  Write a null-terminated string to the LCD at the current cursor.
 * @param  str  Pointer to the string
 */
void Lcd_WriteString(const char* str);

/**
 * @brief  Clear the entire LCD display.
 */
void Lcd_Clear(void);

#endif /* LCD_H */
