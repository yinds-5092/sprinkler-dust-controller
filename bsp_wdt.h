/* bsp_wdt.h  —— 看门狗 */

#ifndef __BSP_WDT_H
#define __BSP_WDT_H

#include "config.h"

void  Wdt_Init(void);        /* 启动看门狗，同时记录本次是否为看门狗复位 */
void  Wdt_Feed(void);        /* 喂狗，主循环每拍调一次 */
uint8 Wdt_ResetFlag(void);   /* 1 = 上次复位是看门狗造成的 */

#endif
