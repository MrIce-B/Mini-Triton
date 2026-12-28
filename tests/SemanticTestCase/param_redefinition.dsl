# 测试（语义错误 3）：参数和局部变量在同一个作用域里，局部变量和参数重名属于重复定义。
#
# RUN: not %mini-triton %s 2>&1 | FileCheck %s --match-full-lines

# CHECK: 7:3 error: redefinition of 'x'
def f(x<2>) {
  var x = [1., 2.];
  print(x);
}
