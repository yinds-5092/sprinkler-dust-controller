/* bsp_io.h  —— 端口模式、输入滤波、输出驱动 */

#ifndef __BSP_IO_H
#define __BSP_IO_H

#include "config.h"

#define FILTER_N  3        /* 连续 3 拍一致才认账，约 300ms */

void  Io_Init(void);       /* 端口模式 + 输出安全态（需先 Cfg_Load） */
void  Io_Sample(void);     /* 每 100ms 调一次，更新已确认的逻辑电平 */
uint8 Io_In1(void);        /* 1=热释有效 */
uint8 Io_In2(void);        /* 1=触控有效 */
void  Io_Output(uint8 o1, uint8 o2);
uint8 Io_RawIn1(void);     /* 物理脚电平，供现场核对极性 */
uint8 Io_RawIn2(void);
uint8 Io_LogicIn1(void);   /* 未滤波的即时逻辑值，用于秒内锁存 */
uint8 Io_LogicIn2(void);

#endif
