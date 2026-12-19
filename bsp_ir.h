/* bsp_ir.h  —— 红外 NEC 接收（Timer0 100us 采样，实机验证版） */

#ifndef __BSP_IR_H
#define __BSP_IR_H

#include "config.h"

extern uint8 ir_ir_code;        /* 最后一次收到的命令码 */
extern uint16 ir_user_code;

void  Ir_Init(void);
uint8 Ir_Available(void);       /* 有新键返回 1（自清标志） */

#endif
