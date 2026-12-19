/* ctrl.c  —— 判定引擎实现 */

#include "ctrl.h"
#include "cfg.h"

Inputs  xdata g_in;
Outputs xdata g_out;

static uint16 pir_cnt;      /* 人走后已计秒数 */
static uint16 col_cnt;      /* 无煤后已计秒数 */
static uint16 int_tick;     /* 间歇调制计数 */

void Ctrl_Init(void)
{
    g_in.pir = 0;  g_in.col = 0;
    g_in.sec = 0;  g_in.min = 0;  g_in.hour = 0;

    g_out.o1 = 0;  g_out.o2 = 0;
    g_out.state = ST_STOP;
    g_out.tim_hit = 0xFF;
    g_out.col_on = 0;
    g_out.pir_block = 0;
    g_out.pir_cd = 0;
    g_out.col_cd = 0;
    g_out.int_phase = 0;
    g_out.cls_cd = 0;

    pir_cnt = 0;
    col_cnt = 0;
    int_tick = 0;
}

void Ctrl_ResetMod(void)
{
    int_tick = 0;
    /* 经典模式改参数后两个延时从头计：宁可多等一轮，不让阀在半行程被反向 */
    if(g_cfg.mode == MODE_CLASSIC)
    {
        pir_cnt = 0;
        col_cnt = 0;
    }
}

/* 10 组定时时段：命中返回组号，否则 0xFF。
 * on < off 为同日段；on > off 视为跨午夜段（22:00-次日06:00）。
 */
static uint8 Tim_Match(void)
{
    uint8  i;
    uint16 now, t_on, t_off;

    /* 时间非法一律视为"无定时命中"（fail-safe，阀关）。
     * DS1302 总线受扰或排线松动时读回 0xFF，掩码后 BCD2DEC 能算出
     * "45 点 75 分"；若不拦截，跨午夜段（22:00-06:00）的 now >= t_on
     * 恒成立，阀门会一直开着喷水。Rtc_Init 只在上电校验，运行中
     * 读脏必须在这里兜住。 */
    if(g_in.hour > 23 || g_in.min > 59) return 0xFF;

    now = (uint16)g_in.hour * 60 + g_in.min;

    for(i = 0; i < TIM_GROUPS; i++)
    {
        if(!g_cfg.tim[i].en) continue;

        t_on  = (uint16)g_cfg.tim[i].on_h * 60 + g_cfg.tim[i].on_m;
        t_off = (uint16)g_cfg.tim[i].off_h * 60 + g_cfg.tim[i].off_m;
        if(t_on == t_off) continue;

        if(t_on < t_off)
        {
            if(now >= t_on && now < t_off) return i;
        }
        else
        {
            if(now >= t_on || now < t_off) return i;
        }
    }
    return 0xFF;
}

static uint8 Src_Eval(uint8 src)
{
    switch(src)
    {
    case SRC_ON:  return 1;
    case SRC_TIM: return (g_out.tim_hit != 0xFF) ? 1 : 0;
    case SRC_COL: return g_out.col_on;
    case SRC_TC:  return (g_out.tim_hit != 0xFF || g_out.col_on) ? 1 : 0;
    default:      return 0;
    }
}

/* ---------- 经典模式（矿用洒水降尘装置行业标准逻辑） ----------
 * 依据 ZP-127 系列说明书 / MT/T 504-1996 / 斯达 ZP127 工作模式：
 *   触控 = 触发源：有信号立即开阀喷雾，信号消失延时 cls_dly 秒关阀；
 *   热释 = 保护源：有人立即停喷（防淋湿人员），人走延时 cls_dly 秒恢复。
 * 两路输出同开同关，共用一个延时参数；定时/间歇/映射不参与。
 * 2026-12-15 前曾按原厂 main.hex 的"双输入 AND"实现，现场验证不符：
 * 触控单独来信号永远开不了阀。原厂 AND 口径废弃。
 * 节拍用 RTC 真 1 秒；延时 1~14 秒死区抬到 15 秒防球阀半行程反向。
 * 输入极性沿用 in1_pol/in2_pol，输出有效电平沿用 out1_act/out2_act。
 */
static void Ctrl_StepClassic(void)
{
    uint16 dly = Cfg_EffClsDly();

    /* 高级模式的显示量归位，监控页/诊断页不残留旧状态 */
    g_out.tim_hit   = 0xFF;
    g_out.int_phase = 0;

    /* 热释：有人立即压制，人走延时恢复 */
    if(g_in.pir)
    {
        g_out.pir_block = 1;
        pir_cnt = 0;
        g_out.pir_cd = 0;
    }
    else if(g_out.pir_block)
    {
        if(dly == 0)
        {
            g_out.pir_block = 0;
            g_out.pir_cd = 0;
        }
        else
        {
            pir_cnt++;
            if(pir_cnt >= dly)
            {
                g_out.pir_block = 0;
                pir_cnt = 0;
                g_out.pir_cd = 0;
            }
            else
            {
                g_out.pir_cd = dly - pir_cnt;
            }
        }
    }

    /* 触控：有信号立即喷雾，信号消失延时关阀 */
    if(g_in.col)
    {
        g_out.col_on = 1;
        col_cnt = 0;
        g_out.col_cd = 0;
    }
    else if(g_out.col_on)
    {
        if(dly == 0)
        {
            g_out.col_on = 0;
            g_out.col_cd = 0;
        }
        else
        {
            col_cnt++;
            if(col_cnt >= dly)
            {
                g_out.col_on = 0;
                col_cnt = 0;
                g_out.col_cd = 0;
            }
            else
            {
                g_out.col_cd = dly - col_cnt;
            }
        }
    }

    /* 合成：热释压制优先（安全），其次触控保持 */
    if(g_out.pir_block)
    {
        g_out.o1 = 0;
        g_out.o2 = 0;
        g_out.state = ST_PAUSE;
        g_out.cls_cd = g_out.pir_cd;      /* 监控页显示人走恢复倒计时 */
    }
    else if(g_out.col_on)
    {
        g_out.o1 = 1;
        g_out.o2 = 1;
        g_out.state = ST_SPRAY;
        g_out.cls_cd = g_out.col_cd;      /* 监控页显示断煤关阀倒计时 */
    }
    else
    {
        g_out.o1 = 0;
        g_out.o2 = 0;
        g_out.state = ST_STOP;
        g_out.cls_cd = 0;
    }
}

void Ctrl_Step(void)
{
    uint16 dly;
    uint8  req1, req2;
    uint16 on_s, off_s;

    if(g_cfg.mode == MODE_CLASSIC)
    {
        Ctrl_StepClassic();
        return;
    }

    /* ---------- 1. 热释：来人就压制，人走后延时恢复 ---------- */
    if(g_in.pir)
    {
        g_out.pir_block = 1;
        pir_cnt = 0;
        g_out.pir_cd = 0;
    }
    else if(g_out.pir_block)
    {
        dly = g_cfg.pir_dly;
        if(dly == 0)
        {
            g_out.pir_block = 0;
            g_out.pir_cd = 0;
        }
        else
        {
            pir_cnt++;
            if(pir_cnt >= dly)
            {
                g_out.pir_block = 0;
                pir_cnt = 0;
                g_out.pir_cd = 0;
            }
            else
            {
                g_out.pir_cd = dly - pir_cnt;
            }
        }
    }

    /* ---------- 2. 触控：有信号即开，断煤延时关 ---------- */
    if(g_in.col)
    {
        g_out.col_on = 1;
        col_cnt = 0;
        g_out.col_cd = 0;
    }
    else if(g_out.col_on)
    {
        dly = g_cfg.col_dly;
        if(dly == 0)
        {
            g_out.col_on = 0;
            g_out.col_cd = 0;
        }
        else
        {
            col_cnt++;
            if(col_cnt >= dly)
            {
                g_out.col_on = 0;
                col_cnt = 0;
                g_out.col_cd = 0;
            }
            else
            {
                g_out.col_cd = dly - col_cnt;
            }
        }
    }

    /* ---------- 3. 定时时段 ---------- */
    g_out.tim_hit = Tim_Match();

    /* ---------- 4. 两路请求合成 ---------- */
    req1 = Src_Eval(g_cfg.out1_src);
    req2 = Src_Eval(g_cfg.out2_src);

    /* ---------- 5. 热释压制（现场安全：有人一律全停） ---------- */
    if(g_out.pir_block)
    {
        req1 = 0;
        req2 = 0;
        int_tick = 0;           /* 压制期间调制器复位，人走后从头计 */
        g_out.int_phase = 0;
    }
    else
    {
        /* ---------- 6. 间歇调制 ---------- */
        on_s  = Cfg_EffIntOn();
        off_s = Cfg_EffIntOff();

        if(on_s != 0 && off_s != 0 && (req1 | req2))
        {
            if(int_tick >= (uint16)(on_s + off_s)) int_tick = 0;

            if(int_tick >= on_s)
            {
                req1 = 0;
                req2 = 0;
                g_out.int_phase = 1;
            }
            else
            {
                g_out.int_phase = 0;
            }
            int_tick++;
        }
        else
        {
            int_tick = 0;
            g_out.int_phase = 0;
        }
    }

    /* ---------- 7. 落地 ---------- */
    g_out.o1 = req1;
    g_out.o2 = req2;

    if(req1 | req2)                 g_out.state = ST_SPRAY;
    else if(g_out.pir_block)        g_out.state = ST_PAUSE;
    else if(g_out.col_on)           g_out.state = ST_WAIT;
    else                            g_out.state = ST_STOP;
}
