/* bsp_rtc.h  —— DS1302 三线时钟 */

#ifndef __BSP_RTC_H
#define __BSP_RTC_H

#include "config.h"

/* 0秒 1分 2时 3日 4月 5周 6年 */
extern uint8 DS1302_dec[7];

void Rtc_Init(void);
void Rtc_Read(void);
void Rtc_Write(void);
uint8 Rtc_Tick(void);       /* 读一次时间，秒变化返回 1 */

#endif
