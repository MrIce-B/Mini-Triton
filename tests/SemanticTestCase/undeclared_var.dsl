# 测试（语义错误 1）：引用未声明的变量，报错位置指向该标识符。
#
# RUN: not %mini-triton %s 2>&1 | FileCheck %s --match-full-lines

# CHECK: 8:13 error: use of undeclared identifier 'c'
def main() {
  var a = [[1., 2.], [3., 4.]];
  print(a * c);
}
