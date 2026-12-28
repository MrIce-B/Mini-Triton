# 测试（语义错误 4）：逐元素运算要求两侧形状相同，报错位置指向运算符。
#
# RUN: not %mini-triton %s 2>&1 | FileCheck %s --match-full-lines

# CHECK: 9:11 error: shape mismatch: 2x2 vs 2x3
def main() {
  var a = [[1., 2.], [3., 4.]];
  var b = [[1., 2., 3.], [4., 5., 6.]];
  print(a * b);
}
