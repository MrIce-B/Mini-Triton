# 测试（语义错误 8）：调用不存在的用户自定义函数。
#
# RUN: not %mini-triton %s 2>&1 | FileCheck %s --match-full-lines

# CHECK: 8:11 error: call to undefined function 'foo'
def main() {
  var a = [1., 2.];
  var y = foo(a);
  print(y);
}
