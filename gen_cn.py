# -*- coding: utf-8 -*-
"""生成中文文案的数组表（GB2312 编码）。

为什么不用字符串字面量：
  BL51 会把字符串常量合并（相同后缀共享存储），这次合并把以 0xFD 结尾的
  "等待""通讯参数" 截断了（0xFD 被写成 0x00），屏上会显示成 "等" + 乱码。
  改成 char code 数组后，数组是独立的只读数据段，不参与字符串合并，
  实测四种写法只有数组在链接后仍保持原始字节。

产出两个文件：
  ui_text.c   GB2312 编码，char code TXT_xxx[] = "中文";
  ui_cn.h     纯 ASCII，extern 声明 + 宏别名，供各 .c 使用
"""

MACROS = [
    ("TITLE",      "洒水降尘控制器"),

    ("ST_SPRAY",   "喷雾"),
    ("ST_STOP",    "停止"),
    ("ST_PAUSE",   "暂停"),
    ("ST_WAIT",    "等待"),

    ("IN1C",       "入1:"),
    ("IN2C",       "入2:"),
    ("IN1",        "入1 "),
    ("IN2",        "入2 "),
    ("TOUCH",      "触"),
    ("V1C",        "阀1:"),
    ("V2C",        "阀2:"),
    ("V1E",        "阀1="),
    ("V2E",        "阀2="),
    ("OPEN",       "开"),
    ("CLOSE",      "关"),
    ("TIMER",      "定时"),
    ("INT",        "间歇"),
    ("INT_S",      "间"),

    ("SEC",        "秒"),
    ("EN",         "启用"),
    ("DIS",        "停用"),
    ("PIR",        "热释"),
    ("COL",        "触控"),
    ("LOW",        "低"),
    ("HIGH",       "高"),

    ("DLY_TITLE",  "延时设置"),

    ("MAP_TITLE",  "输出映射"),
    ("SRC_OFF",    "关闭"),
    ("SRC_TIM",    "定时"),
    ("SRC_COL",    "触控"),
    ("SRC_ON",     "常开"),
    ("SRC_TC",     "组合"),

    ("INT_TITLE",  "间歇喷洒"),
    ("SPRAY_S",    "喷"),
    ("STOP_S",     "停"),
    ("MIN",        "最短"),

    ("CLK_TITLE",  "设置时间"),

    ("POL_TITLE",  "输入输出极性"),
    ("O1",         "出1 "),
    ("O2",         "出2 "),

    ("DIAG",       "诊断"),

    ("COMM_TITLE", "通讯参数"),
    ("ADDR",       "地址 "),
    ("BAUD",       "波特 "),
    ("MODE",       "模式 "),

    ("PRESET",     "预设 "),
    ("APPLY",      "确定应用"),
    ("PS0",        "关闭"),
    ("PS1",        "大巷常喷"),
    ("PS2",        "纯定时"),
    ("PS3",        "转载触控"),
    ("PS4",        "联锁控制"),

    ("MODE2",      "模式"),
    ("CLASSIC",    "经典"),
    ("ADV",        "高级"),
    ("DELAY2",     "延时"),
    ("SYNC",       "同动"),
    ("CLS_HINT",   "触喷热释停"),
]

# ---------- ui_cn.h：纯 ASCII ----------
h = []
h.append("/* ui_cn.h -- interface text, ASCII only. Text lives in ui_text.c */")
h.append("/* Each Chinese char occupies 2 LCD columns. */")
h.append("#ifndef UI_CN_H")
h.append("#define UI_CN_H")
h.append("")
for name, _ in MACROS:
    h.append("extern char code TXT_%s[];" % name)
h.append("")
for name, _ in MACROS:
    h.append("#define CN_%-11s TXT_%s" % (name, name))
h.append("")
h.append("#endif")
h.append("")
open("ui_cn.h", "wb").write("\r\n".join(h).encode("ascii"))

# ---------- ui_text.c：纯 ASCII，八进制转义 ----------
# 实测：源文件里直接写 GB2312 原始字节时，C51 会把串尾的 0xFD 变成 0x00
# （"等待" 变 "等"+乱码，"通讯参数" 变 "通讯参"）。八进制转义写法无此问题。
def oct_escape(text):
    return "".join("\\%03o" % b for b in text.encode("gb2312"))


c = []
c.append("/* ui_text.c -- GB2312 text tables in octal escapes, ASCII source. */")
c.append("/* Octal escapes are used on purpose: writing raw GB2312 bytes in the")
c.append("   source makes C51 drop a trailing 0xFD byte. */")
c.append("")
c.append('#include "ui_cn.h"')
c.append("")
for name, text in MACROS:
    b = text.encode("gb2312")          # 编码校验，失败直接抛异常
    assert len(b) <= 16, "%s too wide: %d" % (name, len(b))
    c.append('char code TXT_%-11s[] = "%s";' % (name, oct_escape(text)))
c.append("")
open("ui_text.c", "wb").write("\r\n".join(c).encode("ascii"))

print("ui_cn.h (ASCII) + ui_text.c (GB2312) written, %d texts" % len(MACROS))
for name, text in MACROS:
    print("  TXT_%-11s %-8s %2d cols" % (name, text, len(text.encode("gb2312"))))
