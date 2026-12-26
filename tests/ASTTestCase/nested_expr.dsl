# 测试（合法样例 3）：一元负号、括号和运算符优先级组合后的 AST 树形结构。
#
# 期望结构：-(a + 1.) 先和 2. 相乘，再减去 (-b) / 3.，即
#   (- (a + 1.)) * 2.  -  (- b) / 3.
# RUN: %mini-triton %s -emit=ast 2>&1 | sed 's|@[^ ]*||' | FileCheck %s

# CHECK:      Module:
# CHECK-NEXT:     Function
# CHECK-NEXT:        Proto 'main'
# CHECK-NEXT:        Params: []
# CHECK-NEXT:        Block {
# CHECK-NEXT:            VarDecl a<>
# CHECK-NEXT:                1.000000e+00
# CHECK-NEXT:            VarDecl b<>
# CHECK-NEXT:                2.000000e+00
# CHECK-NEXT:            VarDecl p<>
# CHECK-NEXT:                BinOp: -
# CHECK-NEXT:                    BinOp: *
# CHECK-NEXT:                        UnOp: -
# CHECK-NEXT:                            BinOp: +
# CHECK-NEXT:                                var: a
# CHECK-NEXT:                                1.000000e+00
# CHECK-NEXT:                        2.000000e+00
# CHECK-NEXT:                    BinOp: /
# CHECK-NEXT:                        UnOp: -
# CHECK-NEXT:                            var: b
# CHECK-NEXT:                        3.000000e+00
# CHECK-NEXT:        } //Block
def main() {
    var a = 1.;
    var b = 2.;
    var p = -(a + 1.) * 2. - -b / 3.;
}
