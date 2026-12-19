/* cfg.h  —— 参数模型、默认值、Flash 持久化、预设 */

#ifndef __CFG_H
#define __CFG_H

#include "config.h"

#define TIM_GROUPS   10

/* 输出信号源编码 */
#define SRC_OFF  0
#define SRC_TIM  1
#define SRC_COL  2
#define SRC_ON   3
#define SRC_TC   4      /* TIM 或 COL */
#define SRC_NUM  5

/* 延时与间歇时间的硬边界（秒） */
#define T_MIN_VAL   0
#define T_MAX_VAL   999
/* 球阀单程约 9s，一个完整开关周期约 18s。开/停若只给 10s，阀门到位后
 * 只剩 1s 稳定期就又反向动作，长期这样跑电机发热、密封件磨损快。
 * 取 15s 让两端各留约 6s 稳定期。 */
#define T_VALVE_MIN 15

typedef struct
{
    uint8 en;
    uint8 on_h;
    uint8 on_m;
    uint8 off_h;
    uint8 off_m;
} TimGroup;

/* 控制模式 */
#define MODE_CLASSIC  0   /* 经典：双输入 AND + 共用恢复延时（复刻原厂逻辑） */
#define MODE_ADV      1   /* 高级：独立映射 + 定时 + 间歇（V2.3 全部功能） */

typedef struct
{
    uint8    ver;
    uint8    mode;           /* 0=经典 1=高级 */
    uint16   cls_dly;        /* 经典：触控断信号延时关阀 / 热释人走延时恢复，秒，0=立即 */
    uint16   pir_dly;        /* 热释：人走延时恢复喷雾 */
    uint16   col_dly;        /* 触控：无煤延时关阀 */
    uint16   int_on;         /* 间歇喷雾时长，0=不启用 */
    uint16   int_off;        /* 间歇停喷时长，0=只喷不停 */
    uint8    out1_src;
    uint8    out2_src;
    uint8    in1_pol;        /* 0=低有效 1=高有效 */
    uint8    in2_pol;
    uint8    out1_act;       /* 1=逻辑ON输出高 0=逻辑ON输出低 */
    uint8    out2_act;
    uint8    preset;
    uint8    addr;           /* 485 站号 1~247 */
    uint8    baud;           /* 0=4800 1=9600 2=19200 3=38400 */
    TimGroup tim[TIM_GROUPS];
} Cfg;

#define CFG_VERSION   4        /* 4: 新增经典/高级模式与经典恢复延时 */
#define CFG_LEN       72

extern Cfg  xdata g_cfg;
extern bit  cfg_dirty;

void   Cfg_Default(void);
void   Cfg_Clamp(void);
void   Cfg_Load(void);
void   Cfg_Save(void);
void   Cfg_ApplyPreset(uint8 n);

uint16 Cfg_EffIntOn(void);      /* 间歇喷雾时长，已按球阀行程钳位 */
uint16 Cfg_EffIntOff(void);
uint16 Cfg_EffClsDly(void);     /* 经典恢复延时，已按球阀行程钳位 */

char code * Cfg_SrcName(uint8 src);  /* 返回 3 字符缩写，code 区 */

#endif
