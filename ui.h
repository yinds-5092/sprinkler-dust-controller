/* ui.h  —— 显示与遥控器交互（页面表：加一页只改 ui.c 里的页表 + 一个 case） */

#ifndef __UI_H
#define __UI_H

#include "config.h"

/* 遥控器命令码（实机采集） */
#define K_1     0x45
#define K_2     0x46
#define K_3     0x47
#define K_4     0x44
#define K_5     0x40
#define K_6     0x43
#define K_7     0x07
#define K_8     0x15
#define K_9     0x09
#define K_0     0x19
#define K_UP    0x18
#define K_DOWN  0x52
#define K_LEFT  0x08
#define K_RIGHT 0x5A
#define K_OK    0x1C
#define K_STAR  0x16
#define K_HASH  0x0D

#define PAGE_MAX  10      /* P0 监控 ~ P8 预设，外加 P9 输入诊断 */

void Ui_Init(void);
void Ui_Key(uint8 key);
void Ui_Refresh(void);
void Ui_Second(void);       /* 秒节拍调用：无操作计时，60 秒进待机 */

#endif
