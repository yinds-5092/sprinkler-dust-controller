# -*- coding: utf-8 -*-
"""校验 spray.HEX 里确实烧进了 GB2312 编码的中文文案。

HEX 里若出现 UTF-8 字节（一个汉字 3 字节，如 洒 = E6 B4 92），
说明源文件还是 UTF-8，屏上一定乱码。这里逐条比对。
"""

import sys

# 收集所有文案（与 gen_cn.py 同步）
MACROS = [
    "洒水降尘控制器", "喷雾", "停止", "暂停", "等待",
    "入1:", "入2:", "触", "阀1:", "阀2:", "阀1=", "阀2=",
    "开", "关", "定时", "间歇", "间", "秒", "启用", "停用",
    "热释", "触控", "低", "高", "延时设置", "输出映射",
    "关闭", "常开", "组合", "间歇喷洒", "喷", "停", "最短",
    "设置时间", "输入输出极性", "出1 ", "出2 ", "通讯参数",
    "地址 ", "波特 ", "模式 ", "预设 ", "确定应用",
    "大巷常喷", "纯定时", "转载触控", "联锁控制",
    "模式", "经典", "高级", "延时", "同动", "触喷热释停",
]

mem = {}
with open("spray.HEX", "r") as f:
    for line in f:
        line = line.strip()
        if not line.startswith(":"):
            continue
        n = int(line[1:3], 16)
        addr = int(line[3:7], 16)
        typ = int(line[7:9], 16)
        if typ != 0:
            continue
        payload = bytes.fromhex(line[9:9 + n * 2])
        for i, b in enumerate(payload):
            mem[addr + i] = b

blob = bytes(mem.get(i, 0) for i in range(max(mem) + 1)) if mem else b""
print("HEX payload: %d bytes" % len(blob))

missing = []
utf8_hit = []
for t in MACROS:
    g = t.encode("gb2312")
    u = t.encode("utf-8")
    if g not in blob:
        missing.append(t)
    if len(u) > 2 and u in blob:
        utf8_hit.append(t)

print("checked %d texts" % len(MACROS))
print("missing in HEX : %s" % (missing if missing else "none"))
print("utf8 in HEX    : %s" % (utf8_hit if utf8_hit else "none"))

if missing or utf8_hit:
    sys.exit(1)
print("OK: all interface text is GB2312 in the HEX")
