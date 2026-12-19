/* cfg.c  —— 参数默认值、钳位、Flash 存取、预设 */

#include "cfg.h"
#include "ui_cn.h"
#include "bsp_flash.h"

Cfg  xdata g_cfg;
bit  cfg_dirty = 0;

/* 序列化缓存（73 字节 = 魔数 + 72，放 xdata 避免占用 data） */
static uint8 xdata cfg_buf[CFG_LEN + 1];

/* 信号源名称：2 汉字 = 4 字节，界面按 4 列显示。
 * 文案是 code 数组，这里用指针表，避免链接器合并字符串时截断。 */
static char code * code SRC_CODE[SRC_NUM] =
{
    TXT_SRC_OFF, TXT_SRC_TIM, TXT_SRC_COL, TXT_SRC_ON, TXT_SRC_TC
};

char code * Cfg_SrcName(uint8 src)
{
    if(src >= SRC_NUM) src = 0;
    return SRC_CODE[src];
}

void Cfg_Default(void)
{
    uint8 i;

    g_cfg.ver      = CFG_VERSION;
    g_cfg.mode     = MODE_CLASSIC; /* 出厂经典模式：与原厂行为一致，客户零学习成本 */
    g_cfg.cls_dly  = 30;
    g_cfg.pir_dly  = 30;
    g_cfg.col_dly  = 15;
    g_cfg.int_on   = 20;
    g_cfg.int_off  = 40;
    g_cfg.out1_src = SRC_TC;      /* 定时或触控 */
    g_cfg.out2_src = SRC_COL;     /* 触控 */
    g_cfg.in1_pol  = 1;           /* 高有效：实测有信号时 P3.2 = 1 */
    g_cfg.in2_pol  = 1;           /* 高有效：实测有信号时 P3.3 = 1 */
    g_cfg.out1_act = 1;           /* 逻辑ON -> 高电平 */
    g_cfg.out2_act = 1;
    g_cfg.preset   = 0;
    g_cfg.addr     = 1;
    g_cfg.baud     = 1;           /* 9600 */

    for(i = 0; i < TIM_GROUPS; i++)
    {
        g_cfg.tim[i].en    = 0;
        g_cfg.tim[i].on_h  = 8;
        g_cfg.tim[i].on_m  = 0;
        g_cfg.tim[i].off_h = 18;
        g_cfg.tim[i].off_m = 0;
    }
    g_cfg.tim[0].en = 1;          /* 第 1 组 08:00-18:00 出厂使能 */
}

void Cfg_Clamp(void)
{
    uint8 i;

    if(g_cfg.pir_dly > T_MAX_VAL) g_cfg.pir_dly = T_MAX_VAL;
    if(g_cfg.col_dly > T_MAX_VAL) g_cfg.col_dly = T_MAX_VAL;
    if(g_cfg.int_on  > T_MAX_VAL) g_cfg.int_on  = T_MAX_VAL;
    if(g_cfg.int_off > T_MAX_VAL) g_cfg.int_off = T_MAX_VAL;
    if(g_cfg.cls_dly > T_MAX_VAL) g_cfg.cls_dly = T_MAX_VAL;

    g_cfg.mode &= 1;

    /* 球阀单程约 9s、完整开关周期约 18s。任何一次"给信号"短于 15s，
     * 阀门都会在半行程被反向，电机堵转发热、齿轮和密封件磨损快。
     * 所以两个延时和间歇的开/停都受这个下限约束。
     *
     * 落在死区（1 ~ T_VALVE_MIN-1）里的值统一抬到下限：屏幕上显示多少
     * 就按多少执行，不会出现"设了 3 秒实际跑 15 秒"。
     * 0 保留原义（0 = 不延时），那是客户明确选择立即动作。 */
    if(g_cfg.pir_dly > 0 && g_cfg.pir_dly < T_VALVE_MIN) g_cfg.pir_dly = T_VALVE_MIN;
    if(g_cfg.col_dly > 0 && g_cfg.col_dly < T_VALVE_MIN) g_cfg.col_dly = T_VALVE_MIN;
    if(g_cfg.int_on  > 0 && g_cfg.int_on  < T_VALVE_MIN) g_cfg.int_on  = T_VALVE_MIN;
    if(g_cfg.int_off > 0 && g_cfg.int_off < T_VALVE_MIN) g_cfg.int_off = T_VALVE_MIN;
    if(g_cfg.cls_dly > 0 && g_cfg.cls_dly < T_VALVE_MIN) g_cfg.cls_dly = T_VALVE_MIN;

    if(g_cfg.out1_src >= SRC_NUM) g_cfg.out1_src = SRC_OFF;
    if(g_cfg.out2_src >= SRC_NUM) g_cfg.out2_src = SRC_OFF;

    g_cfg.in1_pol  &= 1;
    g_cfg.in2_pol  &= 1;
    g_cfg.out1_act &= 1;
    g_cfg.out2_act &= 1;

    if(g_cfg.preset > 4) g_cfg.preset = 0;   /* 脏值会让预设页 OK 后什么都不套用 */

    if(g_cfg.addr < 1)   g_cfg.addr = 1;
    if(g_cfg.addr > 247) g_cfg.addr = 247;
    if(g_cfg.baud > 3)   g_cfg.baud = 1;

    for(i = 0; i < TIM_GROUPS; i++)
    {
        /* en 必须是 0/1：界面用 en ^= 1 切换，若 Flash 脏值给了偶数
         * （如 2），只会在 2<->3 之间跳，永远停不下来 */
        g_cfg.tim[i].en &= 1;
        if(g_cfg.tim[i].on_h  > 23) g_cfg.tim[i].on_h  = 23;
        if(g_cfg.tim[i].off_h > 23) g_cfg.tim[i].off_h = 23;
        if(g_cfg.tim[i].on_m  > 59) g_cfg.tim[i].on_m  = 59;
        if(g_cfg.tim[i].off_m > 59) g_cfg.tim[i].off_m = 59;
    }
}

/* 间歇参数生效值：球阀全行程约 9s，低于 10s 的开/停会造成半行程动作 */
uint16 Cfg_EffIntOn(void)
{
    if(g_cfg.int_on == 0) return 0;
    if(g_cfg.int_on < T_VALVE_MIN) return T_VALVE_MIN;
    return g_cfg.int_on;
}

uint16 Cfg_EffIntOff(void)
{
    if(g_cfg.int_off == 0) return 0;
    if(g_cfg.int_off < T_VALVE_MIN) return T_VALVE_MIN;
    return g_cfg.int_off;
}

/* 经典恢复延时生效值：延时结束的瞬间阀门要反向开阀，若此时距上次
 * 关阀不足一个行程（约 9s），电机在半行程被反向。与其余延时同规则。 */
uint16 Cfg_EffClsDly(void)
{
    if(g_cfg.cls_dly == 0) return 0;
    if(g_cfg.cls_dly < T_VALVE_MIN) return T_VALVE_MIN;
    return g_cfg.cls_dly;
}

/* ---------- 序列化 ----------
 * 布局： [0]=0xA5 魔数  [1]=ver  [2..18] 单值  [19..68] 10 组 ×5 = 50
 *       [69]=mode  [70..71]=cls_dly
 * 共 72 字节，一次性整块写入（IAP 写前会整扇区擦除，分两次写会互相擦掉）
 */

static void PutW(uint8 *p, uint16 v)
{
    p[0] = (uint8)(v & 0xFF);
    p[1] = (uint8)(v >> 8);
}

static uint16 GetW(uint8 *p)
{
    return (uint16)p[0] + ((uint16)p[1] << 8);
}

static void Cfg_Pack(void)
{
    uint8 *p;
    uint8 i;

    cfg_buf[0]  = 0xA5;
    cfg_buf[1]  = g_cfg.ver;
    PutW(&cfg_buf[2],  g_cfg.pir_dly);
    PutW(&cfg_buf[4],  g_cfg.col_dly);
    PutW(&cfg_buf[6],  g_cfg.int_on);
    PutW(&cfg_buf[8],  g_cfg.int_off);
    cfg_buf[10] = g_cfg.out1_src;
    cfg_buf[11] = g_cfg.out2_src;
    cfg_buf[12] = g_cfg.in1_pol;
    cfg_buf[13] = g_cfg.in2_pol;
    cfg_buf[14] = g_cfg.out1_act;
    cfg_buf[15] = g_cfg.out2_act;
    cfg_buf[16] = g_cfg.preset;
    cfg_buf[17] = g_cfg.addr;
    cfg_buf[18] = g_cfg.baud;

    p = &cfg_buf[19];
    for(i = 0; i < TIM_GROUPS; i++)
    {
        p[0] = g_cfg.tim[i].en;
        p[1] = g_cfg.tim[i].on_h;
        p[2] = g_cfg.tim[i].on_m;
        p[3] = g_cfg.tim[i].off_h;
        p[4] = g_cfg.tim[i].off_m;
        p += 5;
    }

    cfg_buf[69] = g_cfg.mode;
    PutW(&cfg_buf[70], g_cfg.cls_dly);
}

static void Cfg_Unpack(void)
{
    uint8 *p;
    uint8 i;

    g_cfg.ver      = cfg_buf[1];
    g_cfg.pir_dly  = GetW(&cfg_buf[2]);
    g_cfg.col_dly  = GetW(&cfg_buf[4]);
    g_cfg.int_on   = GetW(&cfg_buf[6]);
    g_cfg.int_off  = GetW(&cfg_buf[8]);
    g_cfg.out1_src = cfg_buf[10];
    g_cfg.out2_src = cfg_buf[11];
    g_cfg.in1_pol  = cfg_buf[12];
    g_cfg.in2_pol  = cfg_buf[13];
    g_cfg.out1_act = cfg_buf[14];
    g_cfg.out2_act = cfg_buf[15];
    g_cfg.preset   = cfg_buf[16];
    g_cfg.addr     = cfg_buf[17];
    g_cfg.baud     = cfg_buf[18];

    p = &cfg_buf[19];
    for(i = 0; i < TIM_GROUPS; i++)
    {
        g_cfg.tim[i].en    = p[0];
        g_cfg.tim[i].on_h  = p[1];
        g_cfg.tim[i].on_m  = p[2];
        g_cfg.tim[i].off_h = p[3];
        g_cfg.tim[i].off_m = p[4];
        p += 5;
    }

    g_cfg.mode    = cfg_buf[69];
    g_cfg.cls_dly = GetW(&cfg_buf[70]);
}

void Cfg_Load(void)
{
    uint8 i;

    for(i = 0; i <= CFG_LEN; i++)
        cfg_buf[i] = Flash_Read(FLASH_CFG_BASE + i);

    if(cfg_buf[0] != 0xA5)
    {
        Cfg_Default();
        return;
    }
    Cfg_Unpack();

    /* 从 v2 升上来：v2 的出厂值把两路输入当"低有效"，但实测这块板
     * 有信号时 P3.2/P3.3 读到的是 1（诊断页 R 位），即高有效。
     * 极性反了会让热释常驻"有人"、输出被永久压制，看着就是输入没反应。 */
    if(g_cfg.ver == 2)
    {
        g_cfg.in1_pol = 1;
        g_cfg.in2_pol = 1;
    }

    /* v2/v3 老用户升级：现场已按高级逻辑配好参数，升级不能悄悄改变
     * 设备行为，所以迁移时保持高级模式；经典模式只作为新板出厂默认。
     * 旧布局没有 mode/cls_dly 字节（读回 0xFF 脏值），必须显式赋值。 */
    if(g_cfg.ver == 2 || g_cfg.ver == 3)
    {
        g_cfg.mode    = MODE_ADV;
        g_cfg.cls_dly = 30;
        g_cfg.ver     = CFG_VERSION;
        Cfg_Clamp();
        Cfg_Save();
        return;
    }

    if(g_cfg.ver != CFG_VERSION)
    {
        Cfg_Default();          /* 版本不符，回落出厂值 */
        return;
    }
    Cfg_Clamp();
}

void Cfg_Save(void)
{
    Cfg_Clamp();
    Cfg_Pack();
    Flash_Write(FLASH_CFG_BASE, cfg_buf, CFG_LEN + 1);
    cfg_dirty = 0;
}

/* ---------- 预设：现场一键套用常用工艺 ----------
 * 预设都是高级模式的配方（信号源映射/定时/间歇），套用即切到高级模式。 */
void Cfg_ApplyPreset(uint8 n)
{
    uint8 i;

    for(i = 0; i < TIM_GROUPS; i++) g_cfg.tim[i].en = 0;
    g_cfg.mode = MODE_ADV;

    switch(n)
    {
    case 0:                     /* 关闭：两路都不出，选它就是停机 */
        g_cfg.out1_src  = SRC_OFF;
        g_cfg.out2_src  = SRC_OFF;
        break;

    case 1:                     /* 大巷常喷 */
        g_cfg.out1_src  = SRC_ON;
        g_cfg.out2_src  = SRC_OFF;
        g_cfg.pir_dly   = 30;
        g_cfg.int_on    = 0;
        g_cfg.int_off   = 0;
        break;

    case 2:                     /* 纯定时 */
        g_cfg.out1_src  = SRC_TIM;
        g_cfg.out2_src  = SRC_OFF;
        g_cfg.tim[0].en = 1;
        g_cfg.tim[0].on_h = 8;  g_cfg.tim[0].on_m = 0;
        g_cfg.tim[0].off_h = 18; g_cfg.tim[0].off_m = 0;
        break;

    case 3:                     /* 转载点触控 */
        g_cfg.out1_src  = SRC_COL;
        g_cfg.out2_src  = SRC_OFF;
        g_cfg.col_dly   = 15;
        g_cfg.int_on    = 0;
        g_cfg.int_off   = 0;
        break;

    case 4:                     /* 定时+触控联锁，双路 */
        g_cfg.out1_src  = SRC_TC;
        g_cfg.out2_src  = SRC_COL;
        g_cfg.tim[0].en = 1;
        g_cfg.tim[0].on_h = 8;  g_cfg.tim[0].on_m = 0;
        g_cfg.tim[0].off_h = 18; g_cfg.tim[0].off_m = 0;
        g_cfg.int_on    = 20;
        g_cfg.int_off   = 40;
        break;

    default:
        return;
    }
    g_cfg.preset = n;
    Cfg_Clamp();
    cfg_dirty = 1;
}
