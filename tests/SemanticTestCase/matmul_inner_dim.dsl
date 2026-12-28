# 测试（语义错误 5）：matmul 要求左侧的列数等于右侧的行数，(2x3)*(2x2) 内维不相等。
#
# RUN: not %mini-triton %s 2>&1 | FileCheck %s --match-full-lines

# CHECK: 9:9 error: matmul inner dim mismatch: 3 vs 2
def main() {
  var a = [[1., 2., 3.], [4., 5., 6.]];
  var b = [[1., 2.], [3., 4.]];
  print(matmul(a, b));
}
