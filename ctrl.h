/* ctrl.h  —— 喷雾判定引擎（纯逻辑，不碰任何端口/外设）
 *
 * 双模式（g_cfg.mode）：
 *   经典（出厂默认，矿用洒水行业标准逻辑）：
 *     触控触发：有信号开阀喷雾，消失延时 cls_dly 关阀；
 *     热释保护：有人立即停喷，人走延时 cls_dly 恢复。
 *     两阀同开同关，共用一个延时；定时/间歇/映射不参与。
 *   高级（V2.3 全部功能），判定顺序（每秒一次）：
 *   1 输入滤波后的逻辑量     -> Inputs
 *   2 热释压制 / 触控延时保持
 *   3 10 组定时时段判定
 *   4 按信号源合成两路请求
 *   5 热释压制：有人则两路全停（安全优先，一律全停）
 *   6 间歇调制（喷雾时长 / 停喷时长）
 *   7 输出交给 app 落到端口
 *
 * 数据由 xdata 全局单例承载，避免 C51 结构体传参的栈压力。
 */

#ifndef __CTRL_H
#define __CTRL_H

#include "config.h"

/* 显示用状态 */
#define ST_STOP    0
#define ST_SPRAY   1
#define ST_PAUSE   2
#define ST_WAIT    3

typedef struct
{
    uint8 pir;          /* 1=热释有效 */
    uint8 col;          /* 1=触控有效 */
    uint8 sec;
    uint8 min;          /* 十进制 0~59 */
    uint8 hour;         /* 十进制 0~23 */
} Inputs;

typedef struct
{
    uint8  o1;
    uint8  o2;
    uint8  state;
    uint8  tim_hit;     /* 命中的定时组 0~9，0xFF = 无 */
    uint8  col_on;      /* 触控延时保持中 */
    uint8  pir_block;   /* 热释压制中 */
    uint16 pir_cd;      /* 热释压制剩余秒 */
    uint16 col_cd;      /* 触控保持剩余秒 */
    uint8  int_phase;   /* 0=喷雾段 1=停喷段 */
    uint16 cls_cd;      /* 经典模式恢复延时剩余秒 */
} Outputs;

extern Inputs  xdata g_in;
extern Outputs xdata g_out;

void Ctrl_Init(void);
void Ctrl_Step(void);           /* 每秒调用一次 */
void Ctrl_ResetMod(void);       /* 复位间歇相位（改参数后调用） */

#endif
