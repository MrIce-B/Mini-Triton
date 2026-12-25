# 测试：覆盖文法全部 18 条产生式的 AST 结构。
#
# %s 是这个文件自身的路径；sed 用来去掉输出里的源文件位置，只保留结构。
# 每一行 CHECK 对应 dump 输出中的一行，CHECK-NEXT 要求紧跟在上一行之后。
# RUN: %mini-triton %s -emit=ast 2>&1 | sed 's|@[^ ]*||' | FileCheck %s

# CHECK:      Module:
# CHECK-NEXT:     Function
# CHECK-NEXT:        Proto 'add'
# CHECK-NEXT:        Params: [a<2, 2>, b<2, 2>]
# CHECK-NEXT:        Block {
# CHECK-NEXT:            Return
# CHECK-NEXT:                BinOp: +
# CHECK-NEXT:                    var: a
# CHECK-NEXT:                    var: b
# CHECK-NEXT:        } //Block
def add(a<2, 2>, b<2, 2>) {                  # 03 17：带形状的多个参数
    return a + b;                             # 07：带返回值的 return；10：加法
}

# CHECK-NEXT:     Function
# CHECK-NEXT:        Proto 'noShape'
# CHECK-NEXT:        Params: [x<>, y<>]
# CHECK-NEXT:        Block {
# CHECK-NEXT:            Return
# CHECK-NEXT:                (void)
# CHECK-NEXT:        } //Block
def noShape(x, y) {                           # 03：省略形状的参数
    return;                                   # 07：不带返回值的 return
}

# CHECK-NEXT:     Function
# CHECK-NEXT:        Proto 'empty'
# CHECK-NEXT:        Params: [x<>]
# CHECK-NEXT:        Block {
# CHECK-NEXT:        } //Block
def empty(x) {                                # 04：连续分号是空语句
    ;;;
}

# CHECK-NEXT:     Function
# CHECK-NEXT:        Proto 'main'
# CHECK-NEXT:        Params: []
# CHECK-NEXT:        Block {
def main() {                                  # 02：函数定义
    # CHECK-NEXT:        VarDecl scalar<>
    # CHECK-NEXT:            1.500000e+00
    var scalar = 1.5;                                  # 05 16：数字字面量

    # CHECK-NEXT:        VarDecl row<>
    # CHECK-NEXT:            Literal: <3>[ 1.000000e+00, 2.000000e+00, 3.000000e+00]
    var row = [1., 2., 3.];                            # 16：一维字面量

    # CHECK-NEXT:        VarDecl mat<2, 2>
    # CHECK-NEXT:            Literal: <2, 2>[ <2>[ 1.000000e+00, 2.000000e+00], <2>[ 3.000000e+00, 4.000000e+00]]
    var mat<2, 2> = [[1., 2.], [3., 4.]];              # 05：带形状的变量声明；16：二维字面量

    # CHECK-NEXT:        VarDecl cube<>
    # CHECK-NEXT:            Literal: <1, 1, 2>[ <1, 2>[ <2>[ 1.000000e+00, 2.000000e+00]]]
    var cube = [[[1., 2.]]];                           # 16：三维字面量

    # CHECK-NEXT:        VarDecl neg<>
    # CHECK-NEXT:            UnOp: -
    # CHECK-NEXT:                var: mat
    var neg = -mat;                                    # 12：一元负号

    # CHECK-NEXT:        VarDecl prec<>
    # CHECK-NEXT:            BinOp: -
    # CHECK-NEXT:                BinOp: +
    # CHECK-NEXT:                    1.000000e+00
    # CHECK-NEXT:                    BinOp: *
    # CHECK-NEXT:                        2.000000e+00
    # CHECK-NEXT:                        3.000000e+00
    # CHECK-NEXT:                BinOp: /
    # CHECK-NEXT:                    4.000000e+00
    # CHECK-NEXT:                    5.000000e+00
    var prec = 1. + 2. * 3. - 4. / 5.;                 # 10 11：乘除优先级高于加减

    # CHECK-NEXT:        VarDecl paren<>
    # CHECK-NEXT:            BinOp: *
    # CHECK-NEXT:                BinOp: +
    # CHECK-NEXT:                    1.000000e+00
    # CHECK-NEXT:                    2.000000e+00
    # CHECK-NEXT:                3.000000e+00
    var paren = (1. + 2.) * 3.;                        # 13：括号表达式

    # CHECK-NEXT:        Print [
    # CHECK-NEXT:            Call 'matmul' [
    # CHECK-NEXT:                var: mat
    # CHECK-NEXT:                var: row
    # CHECK-NEXT:            ]
    # CHECK-NEXT:        ]
    print(matmul(mat, row));                           # 06：print 语句；15：内置函数

    # CHECK-NEXT:        Print [
    # CHECK-NEXT:            Call 'reduce_sum' [
    # CHECK-NEXT:                var: cube
    # CHECK-NEXT:            ]
    # CHECK-NEXT:        ]
    print(reduce_sum(cube));                           # 15：单参数内置函数

    # CHECK-NEXT:        Call 'add' [
    # CHECK-NEXT:            var: mat
    # CHECK-NEXT:            var: mat
    # CHECK-NEXT:        ]
    add(mat, mat);                                     # 08：表达式语句；14：用户函数调用

    # CHECK-NEXT:        Call 'noShape' [
    # CHECK-NEXT:            var: scalar
    # CHECK-NEXT:            var: neg
    # CHECK-NEXT:        ]
    noShape(scalar, neg);                              # 14：带多个实参的调用

    # CHECK-NEXT:        Call 'empty' [
    # CHECK-NEXT:        ]
    empty();                                           # 14：零参数调用
}
# CHECK-NEXT:        } //Block
