# 测试：AST 节点记录的源文件位置（行号和列号）是否正确。
#
# sed 只把输出里的绝对路径去掉，保留 @文件名:行:列。
# RUN: %mini-triton %s -emit=ast 2>&1 | sed "s|%S/||" | FileCheck %s

def f() {
    var a = 1.;
    return a;
}

# CHECK: Proto 'f' @location.dsl:6:1
# CHECK: VarDecl a<> @location.dsl:7:5
# CHECK: 1.000000e+00 @location.dsl:7:13
# CHECK: var: a @location.dsl:8:12
