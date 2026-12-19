/* bsp_wdt.c  —— STC8H 看门狗
 *
 * WDT_CONTR 地址 0xC1，按手册附录 DD 属常规 sfr（直接寻址即可）。
 * 手册 11.1 明确 XFR 指 0xFA00~0xFFFF 的 MOVX 空间，0xC0~0xFF 不在此列，
 * 所以代码里成对置/清 P_SW2.7(EAXFR) 严格讲是多余的；保留只为写法统一，
 * 无副作用。
 *
 * 超时时间：PS=110，IRC32K 下约 2.1 秒。
 * 主循环约 100ms 喂一次，余量 20 倍，正常绝不会误复位；
 * 一旦程序跑飞（例如 LCD 忙等待死循环），2 秒后自动复位，
 * 复位后 Io_Init 会把两路输出置为 OFF，不会出现持续喷水。
 *
 * 注意 IAP 擦扇区约 5~10ms，其间不喂狗也远小于超时。
 */

#include "bsp_wdt.h"

#define WDT_CFG   0x36      /* EN_WDT=1, CLR_WDT=1, PS=110 -> 约 2.1 秒 */

static bit wdt_rst;

void Wdt_Init(void)
{
    P_SW2 |= 0x80;
    wdt_rst = (WDT_CONTR & 0x80) ? 1 : 0;   /* 先读溢出标志，写 0 会清掉 */
    WDT_CONTR = WDT_CFG;
    P_SW2 &= ~0x80;
}

void Wdt_Feed(void)
{
    /* 保存/恢复 EAXFR 而不是无条件清：喂狗可能在别处已经置了 EAXFR
     * 的代码段里被调用（例如 Flash 写流程），无条件清零会把外层上下文
     * 破坏掉，后续对该区的访问全部变空操作。 */
    bit saved;
    saved = (P_SW2 & 0x80) ? 1 : 0;
    P_SW2 |= 0x80;
    WDT_CONTR = WDT_CFG;                    /* 写 CLR_WDT 重装计数器 */
    if(!saved) P_SW2 &= ~0x80;
}

uint8 Wdt_ResetFlag(void)
{
    return wdt_rst ? 1 : 0;
}
