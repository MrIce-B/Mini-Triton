# 测试（语义错误 7）：reduce_sum 恰好接受 1 个参数。
#
# RUN: not %mini-triton %s 2>&1 | FileCheck %s --match-full-lines

# CHECK: 9:9 error: reduce_sum expects 1 arg, got 2
def main() {
  var a = [[1., 2.], [3., 4.]];
  var b = [[5., 6.], [7., 8.]];
  print(reduce_sum(a, b));
}
