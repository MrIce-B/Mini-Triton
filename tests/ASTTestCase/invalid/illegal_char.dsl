# 测试（非法样例 3）：表达式里出现语言不支持的字符 '$'。
#
# not 会反转 mini-triton 的退出码：mini-triton 失败时测试才算通过。
# --match-full-lines 要求整行完全一致，用来钉死报错格式：行:列 expected ... but got ...
# RUN: not %mini-triton %s -emit=ast 2>&1 | FileCheck %s --match-full-lines

def f() {
    var x = a + $2.;
}

# 第 8 行 a + 之后本该是一个操作数，解析器在 '$' 所在的位置（第 17 列）报错。
# CHECK: 8:17 expected 'expression' but got '$'
