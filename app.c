/* app.c  —— 应用层：装配所有模块，唯一同时看到 ctrl / ui / cfg / modbus 的地方
 *
 * 主循环 100ms 一拍：
 *   红外按键 -> 输入滤波 -> 秒节拍里跑一次判定 -> 输出 -> 刷新显示
 */

#include "config.h"
#include "ui_cn.h"
#include "bsp_lcd.h"
#include "bsp_rtc.h"
#include "bsp_ir.h"
#include "bsp_io.h"
#include "cfg.h"
#include "ctrl.h"
#include "ui.h"
#include "modbus.h"
#include "bsp_wdt.h"

static uint8 rtc_lost;      /* 连续未检测到秒变化的拍数 */
static uint8 sw_tick;       /* 晶振停振后的软件分频计数 */
static uint8 pir_latch;     /* 本秒内热释曾有效 */
static uint8 col_latch;     /* 本秒内触控曾有效 */

void main(void)
{
    uint8 u;

    /* 1. 参数先就位，输出初始电平才正确 */
    Cfg_Load();

    /* 2. 端口模式（内部会按极性把两路输出置为 OFF） */
    Io_Init();

    /* 3. 看门狗尽早启动：LCD 初始化里有一串忙等待，模块排线松或未接时
     *    CheckBusy 会死等，那时若还没开狗就会永久卡死，现场表现为上电黑屏、
     *    断电重来还是黑屏。放在 LCD 之前，最坏情况 2 秒后自动复位重试。
     *    LCD_Init 自身最长约 50ms，远小于超时，不需要中途喂狗。 */
    Wdt_Init();

    /* 4. 外设 */
    LCD_Init();
    Rtc_Init();
    Ir_Init();

    /* 5. 业务层 */
    Ctrl_Init();
    Ui_Init();
    Modbus_Init();

    /* 6. 上电标定图：第一行中文，用来确认字库和 GB2312 编码正常；
     *    后三行各 16 个递增字符，用来确认行宽和行地址正确。
     *    这段 3 秒必须每 200ms 喂一次狗，否则看门狗会把它打断。 */
    LCD_Clear();
    LCD_ShowString(0, 0, CN_TITLE);            /* 洒水降尘控制器，14 列 */
    LCD_ShowString(1, 0, "0123456789ABCDEF");
    LCD_ShowString(2, 0, "GHIJKLMNOPQRSTUV");
    LCD_ShowString(3, 0, "mnopqrstuvwxyz01");
    LCD_Flush();
    for(u = 0; u < 15; u++) { Delay_ms(200); Wdt_Feed(); }

    /* 7. 首次判定，避免上电后输出状态与界面不一致 */
    g_in.pir  = Io_In1();
    g_in.col  = Io_In2();
    g_in.sec  = BCD2DEC(DS1302_dec[0]);
    g_in.min  = BCD2DEC(DS1302_dec[1]);
    g_in.hour = BCD2DEC(DS1302_dec[2]);
    Ctrl_Step();
    Io_Output(g_out.o1, g_out.o2);

    while(1)
    {
        uint8 tick;

        Wdt_Feed();

        /* 遥控器：解出完整帧才处理，不会拖慢刷新 */
        if(Ir_Available()) Ui_Key(ir_ir_code);

        /* 两路输入三拍滤波 */
        Io_Sample();

        /* 输入锁存：判定是 1 秒一拍跑的，若信号在本秒内出现又消失
         * （料流通过、人快步走过），只读当前电平会漏掉。这里只要本秒
         * 内出现过有效电平就记下来，交给下一次判定。
         *
         * 注意这里取的是【未滤波】的即时逻辑值，不是 Io_In1()。三拍滤波
         * 要连续 300ms 同电平才认账，用它做锁存等于把短于 300ms 的脉冲
         * 又筛掉一遍——煤流一闪而过时阀门根本不开，现场表现就是"输入没反应"。 */
        if(Io_LogicIn1()) pir_latch = 1;
        if(Io_LogicIn2()) col_latch = 1;

        /* 秒节拍：判定 + 落地
         * 若 RTC 停振（晶振失效），秒永远不变，用一个看门狗兜底：
         * 连续约 2 秒没跳秒就自己走一拍，保证触控/热释功能不至于整体瘫痪。
         */
        tick = Rtc_Tick();
        if(tick)
        {
            rtc_lost = 0;
            sw_tick  = 0;
        }
        else if(rtc_lost < 20)
        {
            rtc_lost++;             /* 先观察约 2 秒，排除偶发漏读 */
        }
        else
        {
            /* 晶振确实不走了。主循环一拍约 100ms，这里每 10 拍才自走一秒：
             * 若每拍都算一秒，所有延时和间歇时间会被拉快 10 倍。 */
            if(++sw_tick >= 10)
            {
                sw_tick = 0;
                tick    = 1;
            }
        }

        if(tick)
        {
            g_in.pir  = (pir_latch || Io_LogicIn1() || Io_In1()) ? 1 : 0;
            g_in.col  = (col_latch || Io_LogicIn2() || Io_In2()) ? 1 : 0;
            pir_latch = 0;
            col_latch = 0;

            g_in.sec  = BCD2DEC(DS1302_dec[0]);
            g_in.min  = BCD2DEC(DS1302_dec[1]);
            g_in.hour = BCD2DEC(DS1302_dec[2]);

            Ctrl_Step();
            Io_Output(g_out.o1, g_out.o2);

            /* 无操作计时：60 秒没按键进待机页（含 RTC 停振的软件秒兜底） */
            Ui_Second();
        }

        /* 通讯预留桩，无帧立即返回 */
        Modbus_Poll();

        /* 显示 */
        Ui_Refresh();

        /* 喂狗：放在循环末尾，前面任何一环死等都会在约 2.1 秒后复位 */
        Wdt_Feed();

        Delay_ms(100);
    }
}
