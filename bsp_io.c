/* bsp_io.c  —— 端口模式、三拍滤波、按极性驱动输出 */

#include "bsp_io.h"
#include "cfg.h"

static uint8 cand1, cnt1, st1;
static uint8 cand2, cnt2, st2;

static uint8 Phys1(void) { return IN1 ? 1 : 0; }
static uint8 Phys2(void) { return IN2 ? 1 : 0; }

/* 物理电平 -> 逻辑有效电平 */
static uint8 ToLogic(uint8 raw, uint8 pol)
{
    if(pol) return raw;             /* 高有效 */
    return raw ? 0 : 1;             /* 低有效 */
}

void Io_Init(void)
{
    /* 必须先把输出锁存写成关闭电平，再切推挽模式。
     * P0 的端口锁存器复位值是 0xFF，若先执行 P0M0=0x0C 把 P0.2/P0.3
     * 切成功推挽，切换那一瞬间锁存仍是 1，引脚会被强驱动输出高电平；
     * 而 out_act=1 时高电平就是"给阀 12V"，等于上电瞬间给阀一个毛刺。
     * 先写锁存，切换时引脚就是关闭电平，这个窗口不存在。 */
    OUT1 = g_cfg.out1_act ? 0 : 1;
    OUT2 = g_cfg.out2_act ? 0 : 1;

    /* PxM0/PxM1 地址在 0x91~0xB2，属常规 SFR，直接寻址即可，严格讲
     * 不需要 EAXFR（手册 11.1 明确 XFR 指 0xFA00~0xFFFF 的 MOVX 空间）。
     * 这里保留成对开关只为与 Flash/WDT 段写法统一，无副作用。 */
    P_SW2 |= 0x80;

    /* P0.2/P0.3 推挽输出；P0.0/P0.1 留准双向（粉尘等预留） */
    P0M0 = 0x0C;   P0M1 = 0x00;

    /* P1.3/P1.4/P1.5 DS1302 准双向（IO 要能读回），P1.6 红外上拉输入 */
    P1M1 &= ~0x38; P1M0 &= ~0x38;
    P1M1 |= 0x40;  P1M0 &= ~0x40;

    /* P2 是 LCD 数据口，必须保持准双向：
     * 读忙标志时要把 P2.7 当输入用，配成推挽会写 0xFF 后读回 0xFF，
     * CheckBusy 将永久等待，屏幕一个字都刷不出来。 */
    P2M0 = 0x00;   P2M1 = 0x00;

    /* P3 同为 LCD 控制口与光耦输入脚，全部保持准双向 */
    P3M0 = 0x00;   P3M1 = 0x00;

    P_SW2 &= ~0x80;

    cand1 = ToLogic(Phys1(), g_cfg.in1_pol);  cnt1 = FILTER_N; st1 = cand1;
    cand2 = ToLogic(Phys2(), g_cfg.in2_pol);  cnt2 = FILTER_N; st2 = cand2;
}

void Io_Sample(void)
{
    uint8 raw;

    raw = ToLogic(Phys1(), g_cfg.in1_pol);
    if(raw == cand1)
    {
        if(cnt1 < FILTER_N) cnt1++;
    }
    else
    {
        cand1 = raw;
        cnt1  = 1;
    }
    if(cnt1 >= FILTER_N) st1 = cand1;

    raw = ToLogic(Phys2(), g_cfg.in2_pol);
    if(raw == cand2)
    {
        if(cnt2 < FILTER_N) cnt2++;
    }
    else
    {
        cand2 = raw;
        cnt2  = 1;
    }
    if(cnt2 >= FILTER_N) st2 = cand2;
}

uint8 Io_In1(void) { return st1; }
uint8 Io_In2(void) { return st2; }

uint8 Io_RawIn1(void) { return Phys1(); }
uint8 Io_RawIn2(void) { return Phys2(); }

/* 未滤波的即时逻辑值。三拍滤波要 300ms 才认账，煤流那种一闪而过的
 * 信号会连滤波带锁存一起被吞掉，所以秒内锁存改用这个即时值。 */
uint8 Io_LogicIn1(void) { return ToLogic(Phys1(), g_cfg.in1_pol); }
uint8 Io_LogicIn2(void) { return ToLogic(Phys2(), g_cfg.in2_pol); }

void Io_Output(uint8 o1, uint8 o2)
{
    OUT1 = g_cfg.out1_act ? (o1 & 1) : ((o1 & 1) ^ 1);
    OUT2 = g_cfg.out2_act ? (o2 & 1) : ((o2 & 1) ^ 1);
}
