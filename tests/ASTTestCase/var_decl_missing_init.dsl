# 测试：变量声明缺少初始化表达式时，解析器必须报错并以非零状态退出。
#
# not 会反转 mini-triton 的退出码：mini-triton 失败时测试才算通过。
# 期望的错误信息用 ERR 前缀来匹配，这样不会和 CHECK 前缀混在一起。
# RUN: not %mini-triton %s -emit=ast 2>&1 | FileCheck %s --check-prefix=ERR

def f() {
    var x;
}

# ERR: Parse error (8, 10) : expected '=' in variable declaration but has Token 59 ';'
