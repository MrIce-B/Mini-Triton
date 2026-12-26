# 测试（非法样例 1）：语句末尾少分号。
#
# not 会反转 mini-triton 的退出码：mini-triton 失败时测试才算通过。
# --match-full-lines 要求整行完全一致，用来钉死报错格式：行:列 expected ... but got ...
# 第二条 RUN 要求只输出一行报错，不允许同一个错误被重复报告。
# RUN: not %mini-triton %s -emit=ast 2>&1 | FileCheck %s --match-full-lines
# RUN: not %mini-triton %s -emit=ast 2>&1 | count 1

def f() {
    var a = 1.
    var b = 2.;
}

# 第 10 行 var a = 1. 之后没有分号，解析器在第 11 行行首的 var 处发现缺少 ';'。
# CHECK: 11:5 expected ';' after expression but got 'var'
