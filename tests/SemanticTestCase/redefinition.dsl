# 测试（语义错误 2）：同一作用域内重复声明变量，报错位置指向第二个 var。
#
# RUN: not %mini-triton %s 2>&1 | FileCheck %s --match-full-lines

# CHECK: 8:3 error: redefinition of 'a'
def main() {
  var a = [1., 2.];
  var a = [3., 4.];
  print(a);
}
