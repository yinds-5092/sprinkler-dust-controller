/*
 * config.h  —— 全局配置：类型、引脚、扩展 SFR、模块开关
 * STC8H8K64U-32PIN / LQFP32 / 24MHz
 *
 * 引脚分配（已由实物板确认）
 *   LCD12864(ST7920 并口)  RS=P3.5  RW=P3.6  E=P3.7  RST=P3.4  DB0~7=P2.0~P2.7
 *   IN1 热释   = P3.2       IN2 触控  = P3.3
 *   OUT1 输出1 = P0.2       OUT2 输出2 = P0.3
 *   红外 IRM-3638T = P1.6
 *   DS1302   CE=P1.3  IO=P1.4  SCLK=P1.5
 *   RS485 预留 UART2: RxD2=P1.0  TxD2=P1.1  DE=P1.7
 */

#ifndef __CONFIG_H
#define __CONFIG_H

#include <reg51.h>
#include <intrins.h>

typedef unsigned char uint8;
typedef unsigned int  uint16;

/* ================= 模块开关（不需要的置 0，不进目标码） ================= */
#define USE_RS485        1      /* RS485 预留桩 */
#define USE_INTERMITTENT 1      /* 间歇喷雾 */

/* ================= 引脚 ================= */
sbit LCD_RS  = P3^5;
sbit LCD_RW  = P3^6;
sbit LCD_E   = P3^7;
sbit LCD_RST = P3^4;
#define LCD_DATA P2

sbit IN1  = P3^2;
sbit IN2  = P3^3;
sbit OUT1 = P0^2;
sbit OUT2 = P0^3;

sbit IR_PIN = P1^6;

sbit DS1302_CE   = P1^3;
sbit DS1302_IO   = P1^4;
sbit DS1302_SCLK = P1^5;

sbit RS485_DE = P1^7;

/* ================= STC8H 端口模式（常规 SFR，0x91~0xB2，不需 EAXFR） ================= */
sfr P0M0   = 0x94;
sfr P0M1   = 0x93;
sfr P1M0   = 0x92;
sfr P1M1   = 0x91;
sfr P2M0   = 0x96;
sfr P2M1   = 0x95;
sfr P3M0   = 0xB2;
sfr P3M1   = 0xB1;
sfr P_SW2  = 0xBA;
sfr AUXR   = 0x8E;

/* ================= IAP / Data Flash ================= */
sfr IAP_DATA  = 0xC2;
sfr IAP_ADDRH = 0xC3;
sfr IAP_ADDRL = 0xC4;
sfr IAP_CMD   = 0xC5;
sfr IAP_TRIG  = 0xC6;
sfr IAP_CONTR = 0xC7;
sfr IAP_TPS   = 0xF5;

/* ================= 看门狗 ================= */
sfr WDT_CONTR = 0xC1;

/* ================= UART2（RS485 预留） ================= */
sfr S2CON  = 0x9A;
sfr S2BUF  = 0x9B;
sfr IE2    = 0xAF;

/* ================= 通用宏 ================= */
#define EA_ON()   (EA = 1)
#define EA_OFF()  (EA = 0)

#define PIR_PIN   IN1
#define COL_PIN   IN2

/* BCD -> 十进制 */
#define BCD2DEC(v)   ((uint8)((((v) >> 4) * 10) + ((v) & 0x0F)))

#endif
