/* ui.c  —— 9 页界面 + 遥控器交互
 *
 * 刷新方式与上一版一致：每次整屏重绘，选中字段闪烁提示。
 * 闪烁节奏见 BLINK_TICKS：一个刷新拍约 110~130ms（主循环 Delay_ms(100)
 * 加 LCD 提交耗时），取 3 拍即亮约 350ms、灭约 350ms。改大更慢、改小更快。
 *
 * 字段表 PAGE_NF[] 决定每页可选字段数，新增页面只需加一行 + 一个 case。
 */

#include "ui.h"
#include "ui_cn.h"
#include "bsp_lcd.h"
#include "bsp_rtc.h"
#include "bsp_io.h"
#include "cfg.h"
#include "ctrl.h"
#include "modbus.h"

#define PAGE_TIMER   1
#define PAGE_DELAY   2
#define PAGE_MAP     3
#define PAGE_INT     4
#define PAGE_CLOCK   5
#define PAGE_POL     6
#define PAGE_COMM    7
#define PAGE_PRESET  8
#define PAGE_DIAG    9      /* 输入诊断：现场核对光耦与极性用 */

/* 选中字段每 BLINK_TICKS 个刷新拍翻转一次亮/灭。2=快，3=中，4=慢。 */
#define BLINK_TICKS  3

/* 无操作待机：任意界面连续 STANDBY_SEC 秒没有遥控按键就切到待机页。
 * 计时走秒节拍（Ui_Second），不依赖刷新拍周期，RTC 停振时由 app 的
 * 软件秒兜底，待机功能不受影响。 */
#define STANDBY_SEC  60

static uint8 ui_page;
static bit   ui_setup;
static uint8 ui_field;
static uint8 ui_group;
static uint8 ui_preset;     /* 预设页的临时选择：按 OK 才真正套用 */
static uint8 blink_cnt;
static bit   ui_blink;
static bit   ui_standby;    /* 1=待机页 */
static uint8 idle_sec;      /* 距上次按键的秒数 */

static char code PAGE_NF[PAGE_MAX] = {0, 6, 2, 3, 2, 6, 4, 2, 1, 0};

/* 每页实际可选字段数：经典模式下延时页只有"恢复延时"一个字段、
 * 映射页只有"模式"一个字段（阀映射此时不生效，只读显示"同动"）。 */
static uint8 PageNF(uint8 p)
{
    if(g_cfg.mode == MODE_CLASSIC && (p == PAGE_DELAY || p == PAGE_MAP)) return 1;
    return PAGE_NF[p];
}

static char code NUM_KEYS[10] =
{
    K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9
};

static char code BAUD_TXT[4][6] =
{
    "4800 ", "9600 ", "19200", "38400"
};

/* 文案已改为 code 数组，这里用指针表引用，不能再拿字符串初始化二维数组 */
static char code * code PRESET_TXT[5] =
{
    TXT_PS0,
    TXT_PS1,
    TXT_PS2,
    TXT_PS3,
    TXT_PS4
};

/* ---------- 小工具 ---------- */

static uint8 Bcd(uint8 v)
{
    return (uint8)((v >> 4) * 10 + (v & 0x0F));
}

static uint8 IncWrap(uint8 v, uint8 max)
{
    if(v >= max) return 0;
    return v + 1;
}

static uint8 DecWrap(uint8 v, uint8 max)
{
    if(v == 0) return max;
    return v - 1;
}

/* 阀动作时间专用加减（两路延时 + 间歇开/停共用）：
 * 0 = 不启用或不延时，其余必须 >= T_VALVE_MIN。
 *
 * 中间那段 1~14 秒写进去，界面显示"喷003"、实际按 15 秒执行，客户
 * 看到的就是"设了 3 秒却喷了 15 秒"。而且低于阀行程的时间会让阀门在
 * 半行程上被反向，电机堆转发热、密封件磨损。既然没有意义，加减时
 * 直接跳过这一整段。 */
static void AddIntVal(uint16 *p, uint8 up)
{
    if(up)
    {
        if(*p < T_MAX_VAL) (*p)++;
        if(*p > 0 && *p < T_VALVE_MIN) *p = T_VALVE_MIN;
    }
    else
    {
        if(*p > 0) (*p)--;
        if(*p > 0 && *p < T_VALVE_MIN) *p = 0;
    }
}

/* 字段是否处于选中（调整）状态 */
static uint8 IsSel(uint8 f)
{
    if(ui_setup && ui_field == f) return 1;
    return 0;
}

static char code * StateName(uint8 st)
{
    switch(st)
    {
    case ST_SPRAY: return CN_ST_SPRAY;
    case ST_PAUSE: return CN_ST_PAUSE;
    case ST_WAIT:  return CN_ST_WAIT;
    default:       return CN_ST_STOP;
    }
}

/* ---------- 第 0 页：运行监控 ---------- */

static void Page_Monitor(void)
{
    uint8 cd;

    /* 行0  2026-12-07 10:30 —— 数字保持半角 */
    LCD_ShowString(0, 0, "20");
    LCD_Num2(0, 2, Bcd(DS1302_dec[6]), 0, 1);
    LCD_Char(0, 4, '-');
    LCD_Num2(0, 5, Bcd(DS1302_dec[4]), 0, 1);
    LCD_Char(0, 7, '-');
    LCD_Num2(0, 8, Bcd(DS1302_dec[3]), 0, 1);
    LCD_Char(0, 10, ' ');
    LCD_Num2(0, 11, Bcd(DS1302_dec[2]), 0, 1);
    LCD_Char(0, 13, ':');
    LCD_Num2(0, 14, Bcd(DS1302_dec[1]), 0, 1);

    /* 行1  喷雾  热释0 触03
     * ST7920 规定全宽汉字必须从偶数 DDRAM 地址起写，否则首个字节被当半宽
     * 字符画掉、后面整串错位。所以每个汉字前都要凑成偶数列。
     * "热释"占 6-9 列，正好和原来的 "入1:" 同宽，后面的值不动。 */
    LCD_ShowString(1, 0, StateName(g_out.state));   /* 0-3  偶起 */
    LCD_Char(1, 4, ' ');
    LCD_Char(1, 5, ' ');
    LCD_ShowString(1, 6, CN_PIR);                   /* 6-9  偶起 */
    LCD_Char(1, 10, g_in.pir ? '1' : '0');
    LCD_Char(1, 11, ' ');
    LCD_ShowString(1, 12, CN_TOUCH);                /* 12-13 偶起 */
    if(g_cfg.mode == MODE_CLASSIC)
    {
        /* 经典模式：触位显示输入 2 逻辑值，两路输入状态一目了然 */
        LCD_Char(1, 14, g_in.col ? '1' : '0');
        LCD_Char(1, 15, ' ');
    }
    else
    {
        cd = (uint8)(g_out.col_cd > 99 ? 99 : g_out.col_cd);
        LCD_Num2(1, 14, cd, 0, 1);
    }

    /* 行2  阀1:关 阀2:关   —— 汉字均在 0/4/8/12 列 */
    LCD_ShowString(2, 0, CN_V1C);
    LCD_ShowString(2, 4, g_out.o1 ? CN_OPEN : CN_CLOSE);
    LCD_Char(2, 6, ' ');
    LCD_Char(2, 7, ' ');
    LCD_ShowString(2, 8, CN_V2C);
    LCD_ShowString(2, 12, g_out.o2 ? CN_OPEN : CN_CLOSE);

    /* 行3  高级：间020/040 定时01；经典：延时030秒 经典 */
    if(g_cfg.mode == MODE_CLASSIC)
    {
        LCD_ShowString(3, 0, CN_DELAY2);            /* 0-3  偶起 */
        LCD_Num3(3, 4, g_out.cls_cd, 0, 1);         /* 4-6 */
        LCD_Char(3, 7, ' ');
        LCD_ShowString(3, 8, CN_SEC);               /* 8-9  偶起 */
        LCD_Char(3, 10, ' ');
        LCD_Char(3, 11, ' ');
        LCD_ShowString(3, 12, CN_CLASSIC);          /* 12-15 偶起 */
    }
    else
    {
        LCD_ShowString(3, 0, CN_INT_S);             /* 0-1 */
        LCD_Num3(3, 2, Cfg_EffIntOn(), 0, 1);       /* 2-4 */
        LCD_Char(3, 5, '/');
        LCD_Num3(3, 6, Cfg_EffIntOff(), 0, 1);      /* 6-8 */
        LCD_Char(3, 9, ' ');
        LCD_ShowString(3, 10, CN_TIMER);            /* 10-13 偶起 */
        if(g_out.tim_hit != 0xFF) LCD_Num2(3, 14, (uint8)(g_out.tim_hit + 1), 0, 1);
        else                      LCD_ShowString(3, 14, "--");
    }
}

/* ---------- 第 1 页：定时组 ---------- */

static void Page_Timer(void)
{
    /* 行0  定时01/10 启用  —— 14 列 */
    LCD_ShowString(0, 0, CN_TIMER);
    LCD_Num2(0, 4, (uint8)(ui_group + 1), IsSel(0), ui_blink);
    LCD_ShowString(0, 6, "/10");
    LCD_Char(0, 9, ' ');
    if(IsSel(1) && !ui_blink) LCD_ShowString(0, 10, "    ");
    else                      LCD_ShowString(0, 10, g_cfg.tim[ui_group].en ? CN_EN : CN_DIS);

    /* 行1  开 08:00 */
    LCD_ShowString(1, 0, CN_OPEN);
    LCD_Char(1, 2, ' ');
    LCD_Num2(1, 3, g_cfg.tim[ui_group].on_h, IsSel(2), ui_blink);
    LCD_Char(1, 5, ':');
    LCD_Num2(1, 6, g_cfg.tim[ui_group].on_m, IsSel(3), ui_blink);

    /* 行2  关 18:00 */
    LCD_ShowString(2, 0, CN_CLOSE);
    LCD_Char(2, 2, ' ');
    LCD_Num2(2, 3, g_cfg.tim[ui_group].off_h, IsSel(4), ui_blink);
    LCD_Char(2, 5, ':');
    LCD_Num2(2, 6, g_cfg.tim[ui_group].off_m, IsSel(5), ui_blink);

    /* 行3  热释030 触控015  —— 15 列，单位秒见延时页 */
    LCD_ShowString(3, 0, CN_PIR);
    LCD_Num3(3, 4, g_cfg.pir_dly, 0, 1);
    LCD_Char(3, 7, ' ');
    LCD_ShowString(3, 8, CN_COL);
    LCD_Num3(3, 12, g_cfg.col_dly, 0, 1);
}

/* ---------- 第 2 页：延时 ---------- */

static void Page_Delay(void)
{
    LCD_ShowString(0, 0, CN_DLY_TITLE);

    if(g_cfg.mode == MODE_CLASSIC)
    {
        /* 行1  延时030 秒 —— 经典模式唯一的延时参数（关阀/恢复共用） */
        LCD_ShowString(1, 0, CN_DELAY2);
        LCD_Num3(1, 4, g_cfg.cls_dly, IsSel(0), ui_blink);
        LCD_Char(1, 7, ' ');
        LCD_ShowString(1, 8, CN_SEC);

        /* 行2  触喷热释停 —— 提示经典模式的业务口径 */
        LCD_ShowString(2, 0, CN_CLS_HINT);
    }
    else
    {
        /* 行1  热释030 秒  —— 秒从第 8 列起（偶） */
        LCD_ShowString(1, 0, CN_PIR);
        LCD_Num3(1, 4, g_cfg.pir_dly, IsSel(0), ui_blink);
        LCD_Char(1, 7, ' ');
        LCD_ShowString(1, 8, CN_SEC);

        /* 行2  触控015 秒 */
        LCD_ShowString(2, 0, CN_COL);
        LCD_Num3(2, 4, g_cfg.col_dly, IsSel(1), ui_blink);
        LCD_Char(2, 7, ' ');
        LCD_ShowString(2, 8, CN_SEC);
    }

    /* 行3  入1:低  入2:低  —— 第二个"入"从第 8 列起（偶） */
    LCD_ShowString(3, 0, CN_IN1C);
    LCD_ShowString(3, 4, g_cfg.in1_pol ? CN_HIGH : CN_LOW);
    LCD_Char(3, 6, ' ');
    LCD_Char(3, 7, ' ');
    LCD_ShowString(3, 8, CN_IN2C);
    LCD_ShowString(3, 12, g_cfg.in2_pol ? CN_HIGH : CN_LOW);
}

/* ---------- 第 3 页：输出映射 ---------- */

static void Page_Map(void)
{
    /* 行0  模式 经典  —— 字段0，上下键切换经典/高级 */
    LCD_ShowString(0, 0, CN_MODE2);                 /* 0-3 偶起 */
    if(IsSel(0) && !ui_blink) LCD_ShowString(0, 4, "    ");
    else                      LCD_ShowString(0, 4, g_cfg.mode ? CN_ADV : CN_CLASSIC);

    if(g_cfg.mode == MODE_CLASSIC)
    {
        /* 经典模式两阀永远同开同关，映射不可选，只读显示"同动" */
        LCD_ShowString(1, 0, CN_V1E);
        LCD_ShowString(1, 4, CN_SYNC);
        LCD_ShowString(2, 0, CN_V2E);
        LCD_ShowString(2, 4, CN_SYNC);
    }
    else
    {
        /* 行1  阀1=定时  —— 字段1 */
        LCD_ShowString(1, 0, CN_V1E);
        if(IsSel(1) && !ui_blink) LCD_ShowString(1, 4, "    ");
        else                      LCD_ShowString(1, 4, Cfg_SrcName(g_cfg.out1_src));

        /* 行2  阀2=触控  —— 字段2 */
        LCD_ShowString(2, 0, CN_V2E);
        if(IsSel(2) && !ui_blink) LCD_ShowString(2, 4, "    ");
        else                      LCD_ShowString(2, 4, Cfg_SrcName(g_cfg.out2_src));
    }

    /* 行3  入1:低  入2:低  —— 汉字对齐偶数列 */
    LCD_ShowString(3, 0, CN_IN1C);
    LCD_ShowString(3, 4, g_cfg.in1_pol ? CN_HIGH : CN_LOW);
    LCD_Char(3, 6, ' ');
    LCD_Char(3, 7, ' ');
    LCD_ShowString(3, 8, CN_IN2C);
    LCD_ShowString(3, 12, g_cfg.in2_pol ? CN_HIGH : CN_LOW);
}

/* ---------- 第 4 页：间歇喷雾 ---------- */

static void Page_Intermit(void)
{
    LCD_ShowString(0, 0, CN_INT_TITLE);

    /* 行1  喷020 秒  —— 秒从第 6 列起（偶） */
    LCD_ShowString(1, 0, CN_SPRAY_S);
    LCD_Num3(1, 2, g_cfg.int_on, IsSel(0), ui_blink);
    LCD_Char(1, 5, ' ');
    LCD_ShowString(1, 6, CN_SEC);

    /* 行2  停040 秒 */
    LCD_ShowString(2, 0, CN_STOP_S);
    LCD_Num3(2, 2, g_cfg.int_off, IsSel(1), ui_blink);
    LCD_Char(2, 5, ' ');
    LCD_ShowString(2, 6, CN_SEC);

    /* 行3  最短015 秒 */
    LCD_ShowString(3, 0, CN_MIN);
    LCD_Num3(3, 4, T_VALVE_MIN, 0, 1);
    LCD_Char(3, 7, ' ');
    LCD_ShowString(3, 8, CN_SEC);
}

/* ---------- 第 5 页：时钟 ---------- */

static void Page_Clock(void)
{
    LCD_ShowString(0, 0, "20");
    LCD_Num2(0, 2, Bcd(DS1302_dec[6]), IsSel(0), ui_blink);
    LCD_Char(0, 4, '-');
    LCD_Num2(0, 5, Bcd(DS1302_dec[4]), IsSel(1), ui_blink);
    LCD_Char(0, 7, '-');
    LCD_Num2(0, 8, Bcd(DS1302_dec[3]), IsSel(2), ui_blink);

    LCD_Num2(1, 0, Bcd(DS1302_dec[2]), IsSel(3), ui_blink);
    LCD_Char(1, 2, ':');
    LCD_Num2(1, 3, Bcd(DS1302_dec[1]), IsSel(4), ui_blink);
    LCD_Char(1, 5, ':');
    LCD_Num2(1, 6, Bcd(DS1302_dec[0]), IsSel(5), ui_blink);

    LCD_ShowString(2, 0, CN_CLK_TITLE);
}

/* ---------- 第 6 页：输入输出极性 ---------- */

static void Page_Polarity(void)
{
    LCD_ShowString(0, 0, CN_POL_TITLE);

    /* 行1  入1 低 */
    LCD_ShowString(1, 0, CN_IN1);
    if(IsSel(0) && !ui_blink) LCD_ShowString(1, 4, "  ");
    else                      LCD_ShowString(1, 4, g_cfg.in1_pol ? CN_HIGH : CN_LOW);

    /* 行2  入2 低 */
    LCD_ShowString(2, 0, CN_IN2);
    if(IsSel(1) && !ui_blink) LCD_ShowString(2, 4, "  ");
    else                      LCD_ShowString(2, 4, g_cfg.in2_pol ? CN_HIGH : CN_LOW);

    /* 行3  出1 高 出2 高  —— 第二个"出"从第 8 列起（偶） */
    LCD_ShowString(3, 0, CN_O1);
    if(IsSel(2) && !ui_blink) LCD_ShowString(3, 4, "  ");
    else                      LCD_ShowString(3, 4, g_cfg.out1_act ? CN_HIGH : CN_LOW);
    LCD_Char(3, 6, ' ');
    LCD_Char(3, 7, ' ');
    LCD_ShowString(3, 8, CN_O2);
    if(IsSel(3) && !ui_blink) LCD_ShowString(3, 12, "  ");
    else                      LCD_ShowString(3, 12, g_cfg.out2_act ? CN_HIGH : CN_LOW);
}

/* ---------- 第 7 页：通讯 ---------- */

static void Page_Comm(void)
{
    LCD_ShowString(0, 0, CN_COMM_TITLE);

    /* 行1  地址 001 */
    LCD_ShowString(1, 0, CN_ADDR);
    LCD_Num3(1, 5, g_cfg.addr, IsSel(0), ui_blink);

    /* 行2  波特 9600 */
    LCD_ShowString(2, 0, CN_BAUD);
    if(IsSel(1) && !ui_blink) LCD_ShowString(2, 5, "     ");
    else                      LCD_ShowString(2, 5, BAUD_TXT[g_cfg.baud & 3]);

    /* 行3  模式 RTU */
    LCD_ShowString(3, 0, CN_MODE);
    LCD_ShowString(3, 5, "RTU");
}

/* ---------- 第 8 页：预设 ----------
 * 套用预设会清空全部 10 组定时并重写映射，属破坏性操作。
 * 所以上下键只改临时编号，必须按 OK 才落地；按 * 退出等于放弃。
 * 原来按一下上下键就立即套用，客户误碰一下精心配好的定时组就全没了。 */

static void Page_Preset(void)
{
    uint8 n;

    n = ui_setup ? ui_preset : g_cfg.preset;
    if(n > 4) n = 0;

    /* 行0  预设 0/4 */
    LCD_ShowString(0, 0, CN_PRESET);
    if(IsSel(0) && !ui_blink) LCD_Char(0, 5, ' ');
    else                      LCD_Char(0, 5, (uint8)('0' + n));
    LCD_Char(0, 6, '/');
    LCD_Char(0, 7, '4');

    /* 行1  方案名 */
    LCD_ShowString(1, 0, PRESET_TXT[n]);

    /* 行2  确定应用 */
    LCD_ShowString(2, 0, CN_APPLY);
}

/* ---------- 第 9 页：输入诊断 ----------
 * 现场排查专用。R = 光耦送到 MCU 引脚的原始电平，L = 按 P6 页极性换算后的逻辑值。
 * 遮挡热释时 R 必须翻转；R 会翻而 L 不动，说明极性设反了；R 一直不动就是硬件侧。
 * 本页不走秒节拍，每 100ms 直接读脚重绘，按一下就见效。
 */
static void Page_Diag(void)
{
    uint8 r1, r2;

    r1 = Io_RawIn1();
    r2 = Io_RawIn2();

    LCD_ShowString(0, 0, "IO");
    LCD_ShowString(0, 2, CN_DIAG);              /* 诊断，从偶列 2 起 */

    LCD_ShowString(1, 0, CN_PIR);               /* 热释 0-3 */
    LCD_Char(1, 4, ' ');
    LCD_Char(1, 5, 'R');
    LCD_Char(1, 6, ':');
    LCD_Char(1, 7, (uint8)('0' + (r1 & 1)));
    LCD_Char(1, 8, ' ');
    LCD_Char(1, 9, 'L');
    LCD_Char(1, 10, ':');
    LCD_Char(1, 11, (uint8)('0' + (Io_In1() & 1)));

    LCD_ShowString(2, 0, CN_COL);               /* 触控 0-3 */
    LCD_Char(2, 4, ' ');
    LCD_Char(2, 5, 'R');
    LCD_Char(2, 6, ':');
    LCD_Char(2, 7, (uint8)('0' + (r2 & 1)));
    LCD_Char(2, 8, ' ');
    LCD_Char(2, 9, 'L');
    LCD_Char(2, 10, ':');
    LCD_Char(2, 11, (uint8)('0' + (Io_In2() & 1)));

    LCD_ShowString(3, 0, CN_O1);                /* 出1:0 */
    LCD_Char(3, 3, ':');
    LCD_Char(3, 4, (uint8)('0' + (g_out.o1 & 1)));
    LCD_Char(3, 5, ' ');
    LCD_ShowString(3, 6, CN_O2);                /* 出2:0，从偶列 6 起 */
    LCD_Char(3, 9, ':');
    LCD_Char(3, 10, (uint8)('0' + (g_out.o2 & 1)));
}

/* ---------- 待机页 ----------
 * 任意界面 60 秒无按键自动进入。只读，无字段：
 *   行0  模式 经典 喷雾      —— 当前模式 + 状态词
 *   行1  热释0   触控0       —— 两路输入逻辑值
 *   行2  阀1:关  阀2:关      —— 两路输出
 *   行3  2026-12-15 10:30    —— 日期时间
 * 按任意键唤醒回监控页，该次按键只唤醒、不再执行原功能，防误触改参数。
 */
static void Page_Standby(void)
{
    /* 行0  模式(0-3) 值(4-7) 状态词(10-13)，汉字全部偶起 */
    LCD_ShowString(0, 0, CN_MODE2);
    LCD_ShowString(0, 4, g_cfg.mode ? CN_ADV : CN_CLASSIC);
    LCD_Char(0, 8, ' ');
    LCD_Char(0, 9, ' ');
    LCD_ShowString(0, 10, StateName(g_out.state));
    LCD_Char(0, 14, ' ');
    LCD_Char(0, 15, ' ');

    /* 行1  热释(0-3) 值(4) 触控(8-11) 值(12) */
    LCD_ShowString(1, 0, CN_PIR);
    LCD_Char(1, 4, g_in.pir ? '1' : '0');
    LCD_Char(1, 5, ' ');
    LCD_Char(1, 6, ' ');
    LCD_Char(1, 7, ' ');
    LCD_ShowString(1, 8, CN_COL);
    LCD_Char(1, 12, g_in.col ? '1' : '0');
    LCD_Char(1, 13, ' ');
    LCD_Char(1, 14, ' ');
    LCD_Char(1, 15, ' ');

    /* 行2  阀1:关 阀2:关 —— 与监控页行2同布局 */
    LCD_ShowString(2, 0, CN_V1C);
    LCD_ShowString(2, 4, g_out.o1 ? CN_OPEN : CN_CLOSE);
    LCD_Char(2, 6, ' ');
    LCD_Char(2, 7, ' ');
    LCD_ShowString(2, 8, CN_V2C);
    LCD_ShowString(2, 12, g_out.o2 ? CN_OPEN : CN_CLOSE);

    /* 行3  2026-12-15 10:30 —— 16 列满，与监控页行0同布局 */
    LCD_ShowString(3, 0, "20");
    LCD_Num2(3, 2, Bcd(DS1302_dec[6]), 0, 1);
    LCD_Char(3, 4, '-');
    LCD_Num2(3, 5, Bcd(DS1302_dec[4]), 0, 1);
    LCD_Char(3, 7, '-');
    LCD_Num2(3, 8, Bcd(DS1302_dec[3]), 0, 1);
    LCD_Char(3, 10, ' ');
    LCD_Num2(3, 11, Bcd(DS1302_dec[2]), 0, 1);
    LCD_Char(3, 13, ':');
    LCD_Num2(3, 14, Bcd(DS1302_dec[1]), 0, 1);
}

/* ---------- 对外接口 ---------- */

void Ui_Init(void)
{
    ui_page   = 0;
    ui_setup  = 0;
    ui_field  = 0;
    ui_group  = 0;
    ui_preset = 0;
    blink_cnt = 0;
    ui_blink  = 1;
    ui_standby = 0;
    idle_sec  = 0;
}

void Ui_Second(void)
{
    if(ui_standby) return;
    if(idle_sec < STANDBY_SEC) idle_sec++;
    if(idle_sec >= STANDBY_SEC)
    {
        /* 设置态超时：先保存未落盘的改动再退出，与按 * 退出同口径，
         * 不能让客户改了一半的参数因为走开一分钟就丢了 */
        if(ui_setup)
        {
            if(ui_page == PAGE_CLOCK) Rtc_Write();
            if(cfg_dirty) Cfg_Save();
            ui_setup = 0;
            Ctrl_ResetMod();
        }
        ui_standby = 1;
    }
}

void Ui_Refresh(void)
{
    /* 待机页只读无闪烁，独立绘制 */
    if(ui_standby)
    {
        LCD_Clear();
        Page_Standby();
        LCD_Flush();
        return;
    }

    /* 每 BLINK_TICKS 拍翻转一次。用显式计数而不是位掩码，
     * 这样改周期只要动一个宏，不必推算掩码值。 */
    blink_cnt++;
    if(blink_cnt >= BLINK_TICKS)
    {
        blink_cnt = 0;
        ui_blink  = (bit)(!ui_blink);
    }

    LCD_Clear();

    switch(ui_page)
    {
    case PAGE_TIMER:  Page_Timer();    break;
    case PAGE_DELAY:  Page_Delay();    break;
    case PAGE_MAP:    Page_Map();      break;
    case PAGE_INT:    Page_Intermit(); break;
    case PAGE_CLOCK:  Page_Clock();    break;
    case PAGE_POL:    Page_Polarity(); break;
    case PAGE_COMM:   Page_Comm();     break;
    case PAGE_PRESET: Page_Preset();   break;
    case PAGE_DIAG:   Page_Diag();     break;
    default:          Page_Monitor();  break;
    }

    /* 整页画完再一次性推到屏上，每行只设一次地址 */
    LCD_Flush();
}

/* ---------- 字段加减 ---------- */

static void Clock_Step(uint8 up);

static void Field_Inc(void)
{
    switch(ui_page)
    {
    case PAGE_TIMER:
        switch(ui_field)
        {
        case 0: ui_group = IncWrap(ui_group, TIM_GROUPS - 1); return;
        case 1: g_cfg.tim[ui_group].en ^= 1; break;
        case 2: g_cfg.tim[ui_group].on_h  = IncWrap(g_cfg.tim[ui_group].on_h, 23); break;
        case 3: g_cfg.tim[ui_group].on_m  = IncWrap(g_cfg.tim[ui_group].on_m, 59); break;
        case 4: g_cfg.tim[ui_group].off_h = IncWrap(g_cfg.tim[ui_group].off_h, 23); break;
        case 5: g_cfg.tim[ui_group].off_m = IncWrap(g_cfg.tim[ui_group].off_m, 59); break;
        default: return;
        }
        break;

    case PAGE_DELAY:
        if(g_cfg.mode == MODE_CLASSIC) AddIntVal(&g_cfg.cls_dly, 1);
        else if(ui_field == 0)         AddIntVal(&g_cfg.pir_dly, 1);
        else                           AddIntVal(&g_cfg.col_dly, 1);
        break;

    case PAGE_MAP:
        if(ui_field == 0)      g_cfg.mode ^= 1;
        else if(ui_field == 1) g_cfg.out1_src = IncWrap(g_cfg.out1_src, SRC_NUM - 1);
        else                   g_cfg.out2_src = IncWrap(g_cfg.out2_src, SRC_NUM - 1);
        break;

    case PAGE_INT:
        if(ui_field == 0) AddIntVal(&g_cfg.int_on, 1);
        else              AddIntVal(&g_cfg.int_off, 1);
        break;

    case PAGE_CLOCK:
        Clock_Step(1);
        return;

    case PAGE_POL:
        if(ui_field == 0)      g_cfg.in1_pol ^= 1;
        else if(ui_field == 1) g_cfg.in2_pol ^= 1;
        else if(ui_field == 2) g_cfg.out1_act ^= 1;
        else                   g_cfg.out2_act ^= 1;
        break;

    case PAGE_COMM:
        if(ui_field == 0)
        {
            if(g_cfg.addr < 247) g_cfg.addr++;
        }
        else
        {
            g_cfg.baud = IncWrap(g_cfg.baud, 3);
        }
        break;

    case PAGE_PRESET:
        if(ui_preset < 4) ui_preset++;
        return;                     /* 只改编号，按 OK 才套用 */

    default:
        return;
    }

    cfg_dirty = 1;
    Ctrl_ResetMod();
}

static void Field_Dec(void)
{
    switch(ui_page)
    {
    case PAGE_TIMER:
        switch(ui_field)
        {
        case 0: ui_group = DecWrap(ui_group, TIM_GROUPS - 1); return;
        case 1: g_cfg.tim[ui_group].en ^= 1; break;
        case 2: g_cfg.tim[ui_group].on_h  = DecWrap(g_cfg.tim[ui_group].on_h, 23); break;
        case 3: g_cfg.tim[ui_group].on_m  = DecWrap(g_cfg.tim[ui_group].on_m, 59); break;
        case 4: g_cfg.tim[ui_group].off_h = DecWrap(g_cfg.tim[ui_group].off_h, 23); break;
        case 5: g_cfg.tim[ui_group].off_m = DecWrap(g_cfg.tim[ui_group].off_m, 59); break;
        default: return;
        }
        break;

    case PAGE_DELAY:
        if(g_cfg.mode == MODE_CLASSIC) AddIntVal(&g_cfg.cls_dly, 0);
        else if(ui_field == 0)         AddIntVal(&g_cfg.pir_dly, 0);
        else                           AddIntVal(&g_cfg.col_dly, 0);
        break;

    case PAGE_MAP:
        if(ui_field == 0)      g_cfg.mode ^= 1;
        else if(ui_field == 1) g_cfg.out1_src = DecWrap(g_cfg.out1_src, SRC_NUM - 1);
        else                   g_cfg.out2_src = DecWrap(g_cfg.out2_src, SRC_NUM - 1);
        break;

    case PAGE_INT:
        if(ui_field == 0) AddIntVal(&g_cfg.int_on, 0);
        else              AddIntVal(&g_cfg.int_off, 0);
        break;

    case PAGE_CLOCK:
        Clock_Step(0);
        return;

    case PAGE_POL:
        if(ui_field == 0)      g_cfg.in1_pol ^= 1;
        else if(ui_field == 1) g_cfg.in2_pol ^= 1;
        else if(ui_field == 2) g_cfg.out1_act ^= 1;
        else                   g_cfg.out2_act ^= 1;
        break;

    case PAGE_COMM:
        if(ui_field == 0)
        {
            if(g_cfg.addr > 1) g_cfg.addr--;
        }
        else
        {
            g_cfg.baud = DecWrap(g_cfg.baud, 3);
        }
        break;

    case PAGE_PRESET:
        if(ui_preset > 0) ui_preset--;
        return;                     /* 只改编号，按 OK 才套用 */

    default:
        return;
    }

    cfg_dirty = 1;
    Ctrl_ResetMod();
}

/* 时钟页：年 0~99、月 1~12、日 1~31、时 0~23、分/秒 0~59 */
static void Clock_Step(uint8 up)
{
    uint8 i, v;

    switch(ui_field)
    {
    case 0: i = 6; break;       /* 年 */
    case 1: i = 4; break;       /* 月 */
    case 2: i = 3; break;       /* 日 */
    case 3: i = 2; break;       /* 时 */
    case 4: i = 1; break;       /* 分 */
    case 5: i = 0; break;       /* 秒 */
    default: return;
    }

    v = Bcd(DS1302_dec[i]);

    /* 芯片读回脏值时先归位再增减：月/日为 0 时按减键 v-- 会下溢成
     * 255，(255/10)<<4|5 = 0x95 这种非法 BCD 会被写进芯片。 */
    if(ui_field == 1)      { if(v < 1 || v > 12) v = 1; }
    else if(ui_field == 2) { if(v < 1 || v > 31) v = 1; }
    else if(v > ((i == 6) ? 99 : (i == 2 ? 23 : 59))) v = 0;

    if(ui_field == 1)           /* 月 1~12 */
    {
        if(up) { v++; if(v > 12) v = 1; }
        else   { v--; if(v < 1)  v = 12; }
    }
    else if(ui_field == 2)      /* 日 1~31 */
    {
        if(up) { v++; if(v > 31) v = 1; }
        else   { v--; if(v < 1)  v = 31; }
    }
    else
    {
        if(up) v = IncWrap(v, (i == 6) ? 99 : (i == 2 ? 23 : 59));
        else   v = DecWrap(v, (i == 6) ? 99 : (i == 2 ? 23 : 59));
    }

    DS1302_dec[i] = (uint8)((v / 10) << 4) | (v % 10);

    /* 立即写回。主循环每 100ms 会 Rtc_Read 一次，
     * 只改内存不写芯片的话，下一拍就被真时间冲掉了。 */
    Rtc_Write();
}

/* ---------- 按键 ---------- */

void Ui_Key(uint8 key)
{
    uint8 n;

    idle_sec = 0;

    /* 待机态：任意键只唤醒回监控页，本次按键不再执行原功能，
     * 防止唤醒的那一下误进设置或误改参数 */
    if(ui_standby)
    {
        ui_standby = 0;
        ui_page    = 0;
        return;
    }

    if(!ui_setup)
    {
        /* 浏览态：* 进设置，左右翻页，数字键直达 */
        if(key == K_STAR)
        {
            /* 监控页没有字段，按 * 直接落到定时页，保证按键总有反应 */
            if(PageNF(ui_page) == 0) ui_page = PAGE_TIMER;
            ui_preset = g_cfg.preset;   /* 预设页从当前值开始选 */
            ui_setup = 1;
            ui_field = 0;
            return;
        }
        if(key == K_LEFT)
        {
            if(ui_page == 0) ui_page = PAGE_MAX - 1;
            else             ui_page--;
            return;
        }
        if(key == K_RIGHT)
        {
            if(ui_page >= PAGE_MAX - 1) ui_page = 0;
            else                        ui_page++;
            return;
        }

        n = 0xFF;
        if(key == NUM_KEYS[1]) n = 1;
        else if(key == NUM_KEYS[2]) n = 2;
        else if(key == NUM_KEYS[3]) n = 3;
        else if(key == NUM_KEYS[4]) n = 4;
        else if(key == NUM_KEYS[5]) n = 5;
        else if(key == NUM_KEYS[6]) n = 6;
        else if(key == NUM_KEYS[7]) n = 7;
        else if(key == NUM_KEYS[8]) n = 8;
        else if(key == NUM_KEYS[9]) n = 9;
        else if(key == NUM_KEYS[0]) n = 0;

        /* 0 回监控页，1~8 直达 P1~P8。页面号与按键号一致，不再偏移一位，
         * 否则按 1 会停在监控页、按 8 却进了通讯页。 */
        if(n != 0xFF)
        {
            if(n == 0)                  ui_page = 0;
            else if(n <= PAGE_MAX - 1)  ui_page = n;
        }
        return;
    }

    /* 调整态：* 或 OK 保存退出，左右换字段，上下改值
     * 预设页的区别：只有 OK 才套用方案，* 等于放弃这次选择。 */
    switch(key)
    {
    case K_OK:
        if(ui_page == PAGE_PRESET)
        {
            g_cfg.preset = ui_preset;
            Cfg_ApplyPreset(ui_preset);     /* 会清空定时组并重写映射 */
        }
        if(ui_page == PAGE_CLOCK) Rtc_Write();
        if(cfg_dirty) Cfg_Save();
        ui_setup = 0;
        Ctrl_ResetMod();
        break;

    case K_STAR:
        if(ui_page == PAGE_CLOCK) Rtc_Write();
        if(cfg_dirty) Cfg_Save();
        ui_setup = 0;
        Ctrl_ResetMod();
        break;

    case K_LEFT:
        if(ui_field == 0) ui_field = PageNF(ui_page) - 1;
        else              ui_field--;
        break;

    case K_RIGHT:
        if(ui_field >= (uint8)(PageNF(ui_page) - 1)) ui_field = 0;
        else                                         ui_field++;
        break;

    case K_UP:
        if(ui_page == PAGE_CLOCK) Clock_Step(1);
        else                      Field_Inc();
        break;

    case K_DOWN:
        if(ui_page == PAGE_CLOCK) Clock_Step(0);
        else                      Field_Dec();
        break;

    default:
        break;
    }
}
