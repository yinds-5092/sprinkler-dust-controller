/* bsp_flash.c  —— IAP 底层，逻辑与已测通版本一致 */

#include "bsp_flash.h"

/* IAP_CONTR/IAP_CMD/IAP_TRIG/IAP_TPS 地址在 0xC2~0xC7 与 0xF5，按手册
 * 附录 DD 都属于常规 sfr（直接寻址）。手册 11.1 把 XFR 限定在
 * 0xFA00~0xFFFF 的 MOVX 空间，因此严格讲这里不需要 EAXFR。
 *
 * 但仍保留成对置位/恢复：无副作用，且能兼容手册不同版本的表述，
 * 万一某版内核真要求置位也不会踩坑。 */

static void Iap_Enable(void)
{
    P_SW2 |= 0x80;             /* EAXFR = 1 */
    IAP_CONTR = 0x80;
    IAP_TPS   = 24;            /* 24MHz / 1e6 */
}

static void Iap_Disable(void)
{
    IAP_CONTR = 0;
    IAP_CMD   = 0;
    IAP_TRIG  = 0;
    IAP_ADDRH = 0xFF;
    IAP_ADDRL = 0xFF;
    P_SW2 &= ~0x80;            /* 恢复 */
}

static void Iap_Trig(void)
{
    bit ea_save;
    ea_save = EA;              /* 序列期间必须关中断 */
    EA = 0;
    IAP_TRIG = 0x5A;
    IAP_TRIG = 0xA5;
    _nop_();
    _nop_();
    EA = ea_save;
}

void Flash_Erase(uint16 addr)
{
    Iap_Enable();
    IAP_CMD   = 3;
    IAP_ADDRH = addr >> 8;
    IAP_ADDRL = addr;
    Iap_Trig();
    Iap_Disable();
}

uint8 Flash_Read(uint16 addr)
{
    uint8 d;
    Iap_Enable();
    IAP_CMD   = 1;
    IAP_ADDRH = addr >> 8;
    IAP_ADDRL = addr;
    Iap_Trig();
    d = IAP_DATA;
    Iap_Disable();
    return d;
}

void Flash_Write(uint16 addr, uint8 *buf, uint8 len)
{
    uint8 i;
    Flash_Erase(addr);
    Iap_Enable();
    IAP_CMD = 2;
    for(i = 0; i < len; i++)
    {
        IAP_ADDRH = (uint16)(addr + i) >> 8;
        IAP_ADDRL = (uint8)(addr + i);
        IAP_DATA  = buf[i];
        Iap_Trig();
    }
    Iap_Disable();
}
