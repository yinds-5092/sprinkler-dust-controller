/* bsp_lcd.h  —— ST7920 并口 12864 驱动（影子缓冲版）
 *
 * 页面只改影子缓冲，画完调 LCD_Flush() 一次性提交。
 */

#ifndef __BSP_LCD_H
#define __BSP_LCD_H

#include "config.h"

void Delay_ms(uint16 ms);
void Delay50us(void);

void LCD_Init(void);
void LCD_Clear(void);            /* 只把影子缓冲填满空格，不碰硬件 */
void LCD_Flush(void);            /* 把影子缓冲推到屏上 */
void LCD_Pos(uint8 row, uint8 col);
void LCD_ShowString(uint8 row, uint8 col, char code *str);
void LCD_Char(uint8 row, uint8 col, uint8 ch);
void LCD_Num2(uint8 row, uint8 col, uint8 val, uint8 sel, uint8 blink_on);
void LCD_Num3(uint8 row, uint8 col, uint16 val, uint8 sel, uint8 blink_on);

#endif
