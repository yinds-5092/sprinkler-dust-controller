/* bsp_ir.c  —— 红外 NEC 解码
 * 采样状态机与超时常量完全沿用已实机验证（17 键全部可用）的版本，未改动。
 */

#include "bsp_ir.h"

#define IR_SAMPLE_US      100
#define IR_SYNC_MAX       (15000 / IR_SAMPLE_US)
#define IR_SYNC_MIN       (9700  / IR_SAMPLE_US)
#define IR_SYNC_DIVIDE    (12375 / IR_SAMPLE_US)
#define IR_DATA_MAX       (3000  / IR_SAMPLE_US)
#define IR_DATA_MIN       (600   / IR_SAMPLE_US)
#define IR_DATA_DIVIDE    (1687  / IR_SAMPLE_US)
#define IR_BIT_NUMBER     32

static uint8 ir_sample_cnt;
static uint8 ir_bit_cnt;
static uint8 ir_user_h;
static uint8 ir_user_l;
static uint8 ir_data;
static uint8 ir_shift;
static bit   ir_last_high;
static bit   ir_sync;

static bit   ir_press_flag = 0;
uint16       ir_user_code  = 0;
uint8        ir_ir_code    = 0;
static uint8 ir_raw[4] = {0, 0, 0, 0};

void Timer0_ISR(void) interrupt 1
{
    uint8 sample_time;

    ir_sample_cnt++;

    if(ir_last_high && IR_PIN == 0)
    {
        sample_time = ir_sample_cnt;
        ir_sample_cnt = 0;

        if(sample_time > IR_SYNC_MAX)
        {
            ir_sync = 0;
        }
        else if(sample_time >= IR_SYNC_MIN)
        {
            if(sample_time >= IR_SYNC_DIVIDE)
            {
                ir_sync = 1;
                ir_bit_cnt = IR_BIT_NUMBER;
            }
        }
        else if(ir_sync)
        {
            if(sample_time > IR_DATA_MAX)
            {
                ir_sync = 0;
            }
            else
            {
                ir_shift >>= 1;
                if(sample_time >= IR_DATA_DIVIDE) ir_shift |= 0x80;

                if(--ir_bit_cnt == 0)
                {
                    ir_sync = 0;
                    ir_raw[0] = ir_user_l;
                    ir_raw[1] = ir_user_h;
                    ir_raw[2] = ir_data;
                    ir_raw[3] = ir_shift;
                    ir_user_code = ((uint16)ir_user_h << 8) + ir_user_l;
                    ir_ir_code   = ir_data;
                    ir_press_flag = 1;
                }
                else if((ir_bit_cnt & 7) == 0)
                {
                    ir_user_l = ir_user_h;
                    ir_user_h = ir_data;
                    ir_data    = ir_shift;
                }
            }
        }
    }
    ir_last_high = IR_PIN;
}

void Ir_Init(void)
{
    /* P1M1 在 0x91，属常规 SFR；这里的 EAXFR 无必要，保留仅为写法统一 */
    P_SW2 |= 0x80;
    P1M1 |= 0x40;               /* P1.6 高阻输入（靠模块自带上拉） */
    P1M0 &= ~0x40;
    P_SW2 &= ~0x80;

    ir_last_high  = IR_PIN;
    ir_sync       = 0;
    ir_sample_cnt = 0;

    AUXR &= 0x7F;               /* Timer0 12T */
    TMOD &= 0xF0;
    TL0 = 0x38;                 /* 100us @24MHz */
    TH0 = 0xFF;
    ET0 = 1;
    TR0 = 1;
    EA  = 1;
}

uint8 Ir_Available(void)
{
    if(ir_press_flag)
    {
        ir_press_flag = 0;
        return 1;
    }
    return 0;
}
