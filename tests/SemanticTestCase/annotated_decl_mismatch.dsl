# 测试（语义错误 10）：变量声明带形状标注时，标注必须和初始化表达式的形状一致。
#
# RUN: not %mini-triton %s 2>&1 | FileCheck %s --match-full-lines

# CHECK: 7:3 error: declared shape 2x3 but got 2x2
def main() {
  var c<2, 3> = [[1., 2.], [3., 4.]];
  print(c);
}
