/* modbus.c  —— RS485 预留桩
 *
 * 现在只做两件事：
 *   1. 把 UART2 的 RxD2/TxD2 切到 P1.0/P1.1，DE 设 P1.7 并置为接收态
 *   2. 提供 Modbus_Poll() 空实现，主循环可以直接调用，将来填协议不影响上层
 *
 * 后续接 MODBUS-RTU 时，在这里补：帧接收状态机、CRC16(0xA001)、
 * 03/06/10 功能码、寄存器表映射（对应控制方案第 9 章）。
 */

#include "modbus.h"
#include "cfg.h"

static uint8 modbus_force_o1 = 0;
static uint8 modbus_force_o2 = 0;

void Modbus_Init(void)
{
#if USE_RS485
    P_SW2 |= 0x80;
    /* S2_S 是 P_SW2 的 bit0：0 = RxD2/TxD2 落在 P1.0/P1.1，1 = P4.6/P4.7。
     * 本机要的是 P1.0/P1.1，所以显式清 bit0。原先写的是 bit6，
     * 而 bit6 在 STC8H 上是保留位，改了个空位，实际全靠默认值生效。 */
    P_SW2 &= ~0x01;

    /* P1.0 改成上拉输入（接收），DE(P1.7) 推挽输出 */
    P1M1 |= 0x01;
    P1M0 &= ~0x01;
    P1M1 &= ~0x80;
    P1M0 |= 0x80;

    P_SW2 &= ~0x80;

    RS485_DE = 0;                   /* 0 = 接收 */
#endif
}

void Modbus_Poll(void)
{
#if USE_RS485
    /* 预留：收到完整帧后解析，写 g_cfg / 下发强制命令 */
#endif
}

void Modbus_SetForce(uint8 o1, uint8 o2, uint8 on)
{
    if(on)
    {
        modbus_force_o1 = o1;
        modbus_force_o2 = o2;
    }
    else
    {
        modbus_force_o1 = 0;
        modbus_force_o2 = 0;
    }
}
