# 测试（语义错误 11）：一次运行收集全部错误，而不是在第一个错误处停下。
# 第一行报错后 a 仍然以推断出的形状登记，所以第二次用到 a 时不会再报错。
#
# RUN: not %mini-triton %s 2>&1 | FileCheck %s --match-full-lines
# RUN: not %mini-triton %s 2>&1 | count 2

# CHECK: 12:13 error: use of undeclared identifier 'b'
# CHECK: 13:9 error: use of undeclared identifier 'c'
def main() {
  var a = [1., 2.];
  var d = a * a;
  print(d * b);
  print(c);
}
