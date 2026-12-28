# 测试（语义错误 6）：matmul 恰好接受 2 个参数，报错位置指向函数名。
#
# RUN: not %mini-triton %s 2>&1 | FileCheck %s --match-full-lines

# CHECK: 9:9 error: matmul expects 2 args, got 3
def main() {
  var a = [[1., 2.], [3., 4.]];
  var b = [[5., 6.], [7., 8.]];
  print(matmul(a, b, a));
}
