# 测试（非法样例 2）：函数调用的括号没有闭合。
#
# not 会反转 mini-triton 的退出码：mini-triton 失败时测试才算通过。
# --match-full-lines 要求整行完全一致，用来钉死报错格式：行:列 expected ... but got ...
# RUN: not %mini-triton %s -emit=ast 2>&1 | FileCheck %s --match-full-lines

def f() {
    var x = add(a, b;
}

# 第 8 行 add(a, b 之后没有 ')' 就遇到了 ';'（第 21 列），解析器指出 ')' 应该出现的位置。
# CHECK: 8:21 expected ')' to close argument list but got ';'
