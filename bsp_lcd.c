/* bsp_lcd.c —— ST7920 并口 12864（基本指令集）
 *
 * 【V2.2 显示架构】整屏影子缓冲 + 一次性提交
 *
 * 踩过两次坑之后定下的写法：
 *   1. ST7920 一条指令要 72us 以上，而这块模块的忙标志读回来并不可靠。
 *      页面上每拼一个字段就重设一次地址，只要有一次没生效，
 *      后面的字符就整体后移，屏幕上看就是"字段之间空档忽大忽小"。
 *   2. 直接一次连续写一整行（如标定图、"SET CLOCK"）从来没错过。
 *
 * 所以这里不再让页面直接怼硬件：
 *   - LCD_Clear / LCD_Pos / LCD_WriteData / LCD_Char / LCD_Num2 / LCD_Num3
 *     只操作 RAM 里的影子缓冲 lcd_shadow[4][16]
 *   - 页面画完，Ui_Refresh 调 LCD_Flush()，每行只设一次地址，
 *     连续送 16 个字节，行为和标定图完全一致
 *
 * 附带好处：不再每拍发 0x01 清屏，屏幕不会闪。
 */

#include "bsp_lcd.h"

void Delay_ms(uint16 ms)
{
    uint16 i, j;
    for(i = 0; i < ms; i++)
        for(j = 0; j < 5000; j++)
            _nop_();
}

void Delay50us(void)
{
    unsigned char i, j;
    _nop_();
    i = 2; j = 140;
    do { while(--j); } while(--i);
}

/* ---------------- 影子缓冲 ---------------- */

static uint8 lcd_row;
static uint8 lcd_col;
static char xdata lcd_shadow[4][16];

/* ---------------- 真正驱动硬件 ---------------- */

static bit LCD_CheckBusy(void)
{
    bit busy;
    LCD_RS = 0;
    LCD_RW = 1;
    LCD_DATA = 0xFF;
    LCD_E = 1;
    Delay50us();
    busy = (LCD_DATA & 0x80) ? 1 : 0;
    LCD_E = 0;
    return busy;
}

static void LCD_SendCmd(uint8 cmd)
{
    while(LCD_CheckBusy());
    LCD_RS = 0;
    LCD_RW = 0;
    LCD_E  = 0;
    LCD_DATA = cmd;
    Delay50us();
    LCD_E = 1;
    Delay50us();
    LCD_E = 0;
    Delay50us();
    Delay50us();
}

static void LCD_SendData(uint8 dat)
{
    while(LCD_CheckBusy());
    LCD_RS = 1;
    LCD_RW = 0;
    LCD_E  = 0;
    LCD_DATA = dat;
    Delay50us();
    LCD_E = 1;
    Delay50us();
    LCD_E = 0;
    Delay50us();
    Delay50us();
}

void LCD_Init(void)
{
    LCD_RST = 1;
    Delay_ms(1);
    LCD_RST = 0;
    Delay_ms(20);
    LCD_RST = 1;
    Delay_ms(20);

    LCD_SendCmd(0x34);          /* 扩展指令集 */
    Delay_ms(1);
    LCD_SendCmd(0x30);          /* 基本指令集 */
    Delay_ms(1);
    LCD_SendCmd(0x0C);          /* 开显示，关光标 */
    Delay_ms(1);
    LCD_SendCmd(0x01);          /* 清屏 */
    Delay_ms(2);
    LCD_SendCmd(0x02);          /* 地址归零 */
    Delay_ms(1);
    LCD_SendCmd(0x80);
    Delay_ms(1);

    LCD_Clear();
    LCD_Flush();
}

/* ---------------- 影子缓冲接口 ---------------- */

void LCD_Clear(void)
{
    uint8 r, c;
    for(r = 0; r < 4; r++)
        for(c = 0; c < 16; c++)
            lcd_shadow[r][c] = ' ';
}

void LCD_Pos(uint8 row, uint8 col)
{
    lcd_row = row & 3;
    lcd_col = col & 0x0F;
}

void LCD_WriteData(uint8 dat)
{
    if(lcd_col < 16) lcd_shadow[lcd_row][lcd_col] = (char)dat;
    lcd_col++;
}

void LCD_Char(uint8 row, uint8 col, uint8 ch)
{
    LCD_Pos(row, col);
    LCD_WriteData(ch);
}

void LCD_ShowString(uint8 row, uint8 col, char code *str)
{
    LCD_Pos(row, col);
    while(*str) LCD_WriteData(*str++);
}

static char code LCD_ROW_ADDR[4] = {0x80, 0x90, 0x88, 0x98};

/* 一次性把影子缓冲推到屏上：每行只设一次地址，连续送 16 字节 */
void LCD_Flush(void)
{
    uint8 r, c;

    for(r = 0; r < 4; r++)
    {
        LCD_SendCmd(LCD_ROW_ADDR[r]);
        for(c = 0; c < 16; c++)
            LCD_SendData((uint8)lcd_shadow[r][c]);
    }
}

/* 两位十进制 */
void LCD_Num2(uint8 row, uint8 col, uint8 val, uint8 sel, uint8 blink_on)
{
    if(val > 99) val = 99;

    LCD_Pos(row, col);
    if(sel && !blink_on)
    {
        LCD_WriteData(' ');
        LCD_WriteData(' ');
    }
    else
    {
        LCD_WriteData(val / 10 + '0');
        LCD_WriteData(val % 10 + '0');
    }
}

/* 三位十进制 */
void LCD_Num3(uint8 row, uint8 col, uint16 val, uint8 sel, uint8 blink_on)
{
    if(val > 999) val = 999;

    LCD_Pos(row, col);
    if(sel && !blink_on)
    {
        LCD_WriteData(' ');
        LCD_WriteData(' ');
        LCD_WriteData(' ');
    }
    else
    {
        LCD_WriteData((uint8)(val / 100) + '0');
        LCD_WriteData((uint8)(val / 10 % 10) + '0');
        LCD_WriteData((uint8)(val % 10) + '0');
    }
}
