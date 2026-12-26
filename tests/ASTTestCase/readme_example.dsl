# 测试（合法样例 1）：README「一分钟示例」，检查 dump 出的 AST 树形结构。
#
# sed 用来去掉输出里的源文件位置，只保留结构；CHECK-NEXT 要求紧跟在上一行之后。
# RUN: %mini-triton %s -emit=ast 2>&1 | sed 's|@[^ ]*||' | FileCheck %s

# CHECK:      Module:
# CHECK-NEXT:     Function
# CHECK-NEXT:        Proto 'main'
# CHECK-NEXT:        Params: []
# CHECK-NEXT:        Block {
# CHECK-NEXT:            VarDecl a<>
# CHECK-NEXT:                Literal: <2, 2>[ <2>[ 1.000000e+00, 2.000000e+00], <2>[ 3.000000e+00, 4.000000e+00]]
# CHECK-NEXT:            VarDecl b<>
# CHECK-NEXT:                Literal: <2, 2>[ <2>[ 5.000000e+00, 6.000000e+00], <2>[ 7.000000e+00, 8.000000e+00]]
# CHECK-NEXT:            Print [
# CHECK-NEXT:                Call 'matmul' [
# CHECK-NEXT:                    var: a
# CHECK-NEXT:                    var: b
# CHECK-NEXT:                ]
# CHECK-NEXT:            ]
# CHECK-NEXT:            Print [
# CHECK-NEXT:                Call 'reduce_sum' [
# CHECK-NEXT:                    BinOp: *
# CHECK-NEXT:                        var: a
# CHECK-NEXT:                        var: b
# CHECK-NEXT:                ]
# CHECK-NEXT:            ]
# CHECK-NEXT:        } //Block
def main() {
  var a = [[1., 2.], [3., 4.]];
  var b = [[5., 6.], [7., 8.]];
  print(matmul(a, b));
  print(reduce_sum(a * b));   # 逐元素乘 + 归约，验证前端两级表达式都通了
}
