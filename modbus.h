/* modbus.h  —— RS485 / MODBUS-RTU 预留（当前为空桩，不占主循环时间） */

#ifndef __MODBUS_H
#define __MODBUS_H

#include "config.h"

void Modbus_Init(void);         /* 配置 UART2 + DE，波特率按 g_cfg.baud */
void Modbus_Poll(void);         /* 主循环轮询：无帧立即返回 */
void Modbus_SetForce(uint8 o1, uint8 o2, uint8 on);

#endif
