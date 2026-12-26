# 测试（合法样例 2）：多函数模块，用户自定义函数带形状参数、带返回值，并被另一个函数调用。
#
# RUN: %mini-triton %s -emit=ast 2>&1 | sed 's|@[^ ]*||' | FileCheck %s

# CHECK:      Module:
# CHECK-NEXT:     Function
# CHECK-NEXT:        Proto 'double'
# CHECK-NEXT:        Params: [x<2>]
# CHECK-NEXT:        Block {
# CHECK-NEXT:            Return
# CHECK-NEXT:                BinOp: *
# CHECK-NEXT:                    var: x
# CHECK-NEXT:                    2.000000e+00
# CHECK-NEXT:        } //Block
def double(x<2>) {
    return x * 2.;
}

# CHECK-NEXT:     Function
# CHECK-NEXT:        Proto 'main'
# CHECK-NEXT:        Params: []
# CHECK-NEXT:        Block {
# CHECK-NEXT:            VarDecl y<>
# CHECK-NEXT:                Call 'double' [
# CHECK-NEXT:                    Literal: <2>[ 1.000000e+00, 2.000000e+00]
# CHECK-NEXT:                ]
# CHECK-NEXT:            Print [
# CHECK-NEXT:                var: y
# CHECK-NEXT:            ]
# CHECK-NEXT:        } //Block
def main() {
    var y = double([1., 2.]);    # 实参是张量字面量
    print(y);
}
