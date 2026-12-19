/* bsp_rtc.c  —— DS1302，读写时序与已测通版本一致 */

#include "bsp_rtc.h"

uint8 DS1302_dec[7];

/* 命令码 */
#define RTC_RD_SEC  0x81
#define RTC_WR_SEC  0x80
#define RTC_RD_MIN  0x83
#define RTC_RD_HR   0x85
#define RTC_RD_DATE 0x87
#define RTC_RD_MON  0x89
#define RTC_RD_DAY  0x8B
#define RTC_RD_YEAR 0x8D
#define RTC_WR_MIN  0x82
#define RTC_WR_HR   0x84
#define RTC_WR_DATE 0x86
#define RTC_WR_MON  0x88
#define RTC_WR_DAY  0x8A    /* 星期，绝非 0x8C */
#define RTC_WR_YEAR 0x8C    /* 年，           绝非 0x8E */
#define RTC_WR_WP   0x8E    /* 写保护：bit7=1 禁止写 */

static void DLY(void)
{
    _nop_(); _nop_(); _nop_(); _nop_();
}

static void WrByte(uint8 dat)
{
    uint8 i;
    for(i = 0; i < 8; i++)
    {
        DS1302_IO = dat & 0x01;
        dat >>= 1;
        DS1302_SCLK = 1;
        DLY();
        DS1302_SCLK = 0;
        DLY();
    }
}

static uint8 RdByte(void)
{
    uint8 i, dat;
    dat = 0;
    for(i = 0; i < 8; i++)
    {
        dat >>= 1;
        if(DS1302_IO) dat |= 0x80;
        DS1302_SCLK = 1;
        DLY();
        DS1302_SCLK = 0;
        DLY();
    }
    return dat;
}

static void WrReg(uint8 cmd, uint8 dat)
{
    DS1302_CE = 0;
    DS1302_SCLK = 0;
    DS1302_CE = 1;
    WrByte(cmd);
    WrByte(dat);
    DS1302_CE = 0;
}

static uint8 RdReg(uint8 cmd)
{
    uint8 d;
    DS1302_CE = 0;
    DS1302_SCLK = 0;
    DS1302_CE = 1;
    WrByte(cmd);
    d = RdByte();
    DS1302_CE = 0;
    return d;
}

static uint8 Bcd2Dec(uint8 v)
{
    return (uint8)(((v >> 4) & 0x0F) * 10 + (v & 0x0F));
}

void Rtc_Init(void)
{
    uint8 s, h, dec, mon, date, hr, yr;

    DS1302_CE   = 0;
    DS1302_SCLK = 0;

    s    = RdReg(RTC_RD_SEC);
    mon  = Bcd2Dec((uint8)(RdReg(RTC_RD_MON)  & 0x1F));
    date = Bcd2Dec((uint8)(RdReg(RTC_RD_DATE) & 0x3F));
    hr   = Bcd2Dec((uint8)(RdReg(RTC_RD_HR)   & 0x3F));
    yr   = RdReg(RTC_RD_YEAR);

    /* 三种情况都写默认时间：
     *   1. CH=1，振荡器停着（首次上电或掉过电池）
     *   2. 月/日/时不落在合法范围——芯片里有电、时钟在走，但寄存器里是
     *      之前调试遗留的脏值（比如月份 25、日期 37）。这种光看 CH 位
     *      是发现不了的，不纠正就会一直显示错误日期。
     *   3. 年份 BCD 半字节非法（如 0x85 会显示成 2085 年）。年 0~99
     *      全在"合法范围"内，只能靠半字节 <=9 来识别脏值。
     */
    if((s & 0x80) || mon < 1 || mon > 12 || date < 1 || date > 31 || hr > 23
       || (yr & 0x0F) > 9 || (yr >> 4) > 9)
    {
        WrReg(RTC_WR_WP,   0x00);    /* 解写保护，否则下面全部无效 */
        WrReg(RTC_WR_YEAR, 0x26);
        WrReg(RTC_WR_MON,  0x12);
        WrReg(RTC_WR_DATE, 0x07);
        WrReg(RTC_WR_DAY,  0x01);
        WrReg(RTC_WR_HR,   0x08);    /* bit7=0 -> 24 小时制 */
        WrReg(RTC_WR_MIN,  0x00);
        WrReg(RTC_WR_SEC,  0x00);    /* 清 CH，起振 */
        WrReg(RTC_WR_WP,   0x80);    /* 恢复写保护，与 Rtc_Write 保持一致 */
    }
    else
    {
        /* 已在走时：只在发现是 12 小时制时才改小时寄存器。
         * 绝不能无条件写小时，否则每次上电时间都会跳成固定值。 */
        h = RdReg(RTC_RD_HR);
        if(h & 0x80)
        {
            dec = (uint8)(((h & 0x10) ? 10 : 0) + (h & 0x0F));  /* BCD -> 十进制 */
            if(dec == 12) dec = 0;                              /* 12 AM 即 0 点 */
            if(h & 0x20) dec = (uint8)(dec + 12);               /* PM */
            WrReg(RTC_WR_WP,   0x00);                           /* 解保护才能改 */
            WrReg(RTC_WR_HR, (uint8)(((dec / 10) << 4) | (dec % 10)));
            WrReg(RTC_WR_WP,   0x80);                           /* 改完恢复 */
        }
    }
    Rtc_Read();
}

void Rtc_Read(void)
{
    uint8 v;
    v = RdReg(RTC_RD_SEC);  DS1302_dec[0] = v & 0x7F;
    v = RdReg(RTC_RD_MIN);  DS1302_dec[1] = v & 0x7F;
    v = RdReg(RTC_RD_HR);   DS1302_dec[2] = v & 0x3F;
    v = RdReg(RTC_RD_DATE); DS1302_dec[3] = v & 0x3F;
    v = RdReg(RTC_RD_MON);  DS1302_dec[4] = v & 0x1F;
    v = RdReg(RTC_RD_DAY);  DS1302_dec[5] = v & 0x07;
    v = RdReg(RTC_RD_YEAR); DS1302_dec[6] = v;
}

void Rtc_Write(void)
{
    /* 先停振（CH=1）再改日期，全套写完最后清 CH 起振。
     *
     * 原来只把秒放最后写，但前面 6 个寄存器是在时钟仍在走的时候写的：
     * 若正好写到一半碰上秒进位，正在写的月/日/时会被进位逻辑覆盖，
     * 存进去的时间就差了整整一分钟。停振写法把这个窗口彼底关掉，
     * 代价只是秒计数从零重新开始——调时本来就不在意这不到 1 秒。 */
    WrReg(RTC_WR_WP,   0x00);
    WrReg(RTC_WR_SEC,  (uint8)(DS1302_dec[0] | 0x80));   /* 停振 */
    WrReg(RTC_WR_YEAR, DS1302_dec[6]);
    WrReg(RTC_WR_MON,  DS1302_dec[4] & 0x1F);
    WrReg(RTC_WR_DATE, DS1302_dec[3] & 0x3F);
    WrReg(RTC_WR_DAY,  DS1302_dec[5] & 0x07);
    WrReg(RTC_WR_HR,   DS1302_dec[2] & 0x3F);
    WrReg(RTC_WR_MIN,  DS1302_dec[1] & 0x7F);
    WrReg(RTC_WR_SEC,  DS1302_dec[0] & 0x7F);            /* 清 CH 起振 */
    WrReg(RTC_WR_WP,   0x80);                            /* 恢复写保护 */
}

uint8 Rtc_Tick(void)
{
    uint8 old_sec;
    old_sec = DS1302_dec[0];
    Rtc_Read();
    if(DS1302_dec[0] != old_sec) return 1;
    return 0;
}
