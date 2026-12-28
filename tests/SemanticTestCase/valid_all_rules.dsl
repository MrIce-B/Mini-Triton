# 测试（合法样例）：覆盖全部语义规则的合法程序，应当不报任何错误并正常退出。
#
# RUN: %mini-triton %s 2>&1 | FileCheck %s
# RUN: %mini-triton %s 2>&1 | count 1

# CHECK: No action specified (parsing only?), use -emit=<action>
# CHECK-NOT: error

def scale(x) {                 # 参数省略了形状：类型未知，直接透传
  return x;
}

def addv(x<2>, y<2>) {         # 用户自定义函数，返回类型由 return 推断为 2
  return x + y;
}

def main() {
  var a<2, 3> = [[1., 2., 3.], [4., 5., 6.]];   # 形状标注和初值一致
  var b = [[1., 2.], [3., 4.], [5., 6.]];        # 推断为 3x2
  var c = matmul(a, b);                          # 2x3 * 3x2 -> 2x2
  print(c);
  print(reduce_sum(c));                          # 整体归约成标量
  var d = addv([1., 2.], [3., 4.]);              # 实参个数和形参一致，结果为 2
  print(d + d);
  var e = scale(a);                              # 未知形状参与运算不报错
  print(e * b);
  var f = later();                               # 先调用、后定义的函数：结果按未知处理
  print(f);
  return;
}

def later() {                   # 没有返回值的函数
  print(1.);
}
