# -*- coding: utf-8 -*-
"""静态检查：所有含汉字的字符串是否都从偶数列开始。

ST7920 的全宽字符必须落在偶数 DDRAM 地址，否则会被拆成半宽显示并
把后面整串挤乱。这里把 ui.c 里每处 LCD_ShowString 的列参数和文案字节数
对上，找出落在奇数列的中文串。
"""

import re

src = open("ui_text.c").read()
width = {}
for m in re.finditer(r'char code TXT_(\w+)\s*\[\]\s*=\s*"([^"]*)";', src):
    name, esc = m.group(1), m.group(2)
    n = len(re.findall(r"\\\d{3}", esc))
    width["TXT_" + name] = n
    width["CN_" + name] = n

uic = open("ui.c").read()
bad = []
total = 0
for m in re.finditer(r"LCD_ShowString\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(CN_\w+|TXT_\w+)\s*\)", uic):
    row, col, name = int(m.group(1)), int(m.group(2)), m.group(3)
    total += 1
    n = width.get(name)
    if n is None:
        bad.append((row, col, name, "unknown"))
        continue
    if n >= 2 and col % 2 == 1:
        bad.append((row, col, name, n))

print("checked %d targeted draws" % total)
if bad:
    for row, col, name, n in bad:
        print("  ODD START: row %d col %d  %s (%s bytes)" % (row, col, name, n))
else:
    print("OK: every Chinese string starts on an even column")

# 顺带确认每行的最后一个可用列没有越界（列 + 字节数 <= 16）
overflow = []
for m in re.finditer(r"LCD_ShowString\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(CN_\w+|TXT_\w+)\s*\)", uic):
    row, col, name = int(m.group(1)), int(m.group(2)), m.group(3)
    n = width.get(name, 0)
    if col + n > 16:
        overflow.append((row, col, name, n))
print("overflow rows: %s" % (overflow if overflow else "none"))
