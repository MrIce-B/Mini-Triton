# 测试（语义错误 9）：用户自定义函数的实参个数必须和形参个数一致。
#
# RUN: not %mini-triton %s 2>&1 | FileCheck %s --match-full-lines

# CHECK: 11:11 error: function 'addv' expects 2 args, got 1
def addv(x<2>, y<2>) {
  return x + y;
}

def main() {
  var z = addv([1., 2.]);
  print(z);
}
