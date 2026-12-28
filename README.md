# MiniTriton

> 一个教学用途的迷你张量 DSL：**18 条产生式**的语言前端 + **MLIR 分层降级**编译到 GPU（Tensor → Affine → GPU → NVVM/LLVM → PTX）+ CUDA Driver API JIT 运行。
> 目标不是功能，而是把 MLIR「每层干自己最擅长的事」的完整链路亲手走一遍。

## 一分钟示例

```python
def main() {
  var a = [[1., 2.], [3., 4.]];
  var b = [[5., 6.], [7., 8.]];
  print(matmul(a, b));
  print(reduce_sum(a * b));   # 逐元素乘 + 归约，验证前端两级表达式都通了
}
```

端到端跑通后的期望输出（对拍用的黄金值）：

```
[[19., 22.], [43., 50.]]      # matmul
70.                           # reduce_sum(a*b) = 5 + 12 + 21 + 32
```

## AST dump

前端目前能做的就是把源码解析成 AST 并打印出来。把上面的示例存成文件后运行：

```bash
./bin/mini-triton ../tests/ASTTestCase/readme_example.dsl -emit=ast
```

输出如下（每个节点末尾的 `@文件:行:列` 位置信息已省略）：

```
Module:
    Function
        Proto 'main'
        Params: []
        Block {
            VarDecl a<>
                Literal: <2, 2>[ <2>[ 1.000000e+00, 2.000000e+00], <2>[ 3.000000e+00, 4.000000e+00]]
            VarDecl b<>
                Literal: <2, 2>[ <2>[ 5.000000e+00, 6.000000e+00], <2>[ 7.000000e+00, 8.000000e+00]]
            Print [
                Call 'matmul' [
                    var: a
                    var: b
                ]
            ]
            Print [
                Call 'reduce_sum' [
                    BinOp: *
                        var: a
                        var: b
                ]
            ]
        } //Block
```

缩进表示父子关系：`VarDecl` 下面是它的初始化表达式，`Print` 和 `Call` 下面是它们的参数，`BinOp` 下面依次是左、右操作数。`<>` 里是形状，声明时没写形状就为空。

AST 输出到标准错误（与 toyc 的做法一致）。

语法出错时，解析器输出一行 `行:列 expected '期望的内容' but got 实际内容`，并以非零状态退出：

```
2:21 expected ')' to close argument list but got ';'
```

## 语言范围

**函数 / 二维张量 / 逐元素运算 / reduce / matmul / print**，其他一律之后再扩展。

纪律：**语法 ≤ 18 个产生式，减法再做减法。** 语法越小，越快进入编译核心——前端只有 10h 预算，把时间花在 MLIR 上，而不是花在写第 19 条产生式上。

## 文法（18 条，详见 [docs/grammar.md](docs/grammar.md)）

```
// 01 module    → funcDef*
// 02 funcDef    → 'def' ID '(' [ param {',' param} ] ')' '{' stmt* '}'
// 03 param      → ID [ '<' shape '>' ]
// 04 stmt       → ( varDecl | printStmt | returnStmt | exprStmt ) ';'
// 05 varDecl    → 'var' ID [ '<' shape '>' ] '=' expr
// 06 printStmt  → 'print' '(' expr ')'
// 07 returnStmt → 'return' [ expr ]
// 08 exprStmt   → expr
// 09 expr       → addExpr
// 10 addExpr    → mulExpr { ('+'|'-') mulExpr }
// 11 mulExpr    → unary { ('*'|'/') unary }
// 12 unary      → '-' unary | primary
// 13 primary    → literal | call | ID | '(' expr ')'
// 14 call       → ID '(' [ expr {',' expr} ] ')'
// 15 builtin    → 'matmul' '(' expr ',' expr ')' | 'reduce_sum' '(' expr ')' | 'print' '(' expr ')'
// 16 literal    → NUMBER | '[' literal {',' literal} ']'
// 17 shape      → NUMBER {',' NUMBER}
// 18 NUMBER     → 数字字面量，可含小数点
```

`# 行注释`在词法层直接跳过，不占产生式额度。

解析时的几条规则：

- 每条语句必须以 `;` 结尾；连续的分号是空语句，会被忽略。
- `*`、`/` 的优先级高于 `+`、`-`，同一优先级从左到右结合，可以用括号改变顺序。
- 变量和参数的形状可以省略，留给后续阶段推断。
- `print` 只接受一个参数。

## 架构

整体规划如下，目前实现了前两阶段（Lexer → Parser → AST → Sema）：

```mermaid
flowchart LR
    A[".dsl 源码"] --> B["Lexer"] --> C["Parser → AST"] --> D["Sema<br/>符号表+类型检查"]
    D --> E["Tensor Dialect"] --> F["Affine 循环层<br/>(Ch5 同款)"] --> G["GPU Dialect"]
    G --> H["NVVM → LLVM → PTX"] --> I["Driver API JIT 运行时"] --> J["benchmark / NCU"]

    classDef front fill:#E8F0FE,stroke:#5B7FC7,color:#1a1a1a
    classDef dialect fill:#E6F4EA,stroke:#5BAD6D,color:#1a1a1a
    classDef backend fill:#FEF3E0,stroke:#D8A657,color:#1a1a1a
    classDef runtime fill:#F1E8FE,stroke:#9575CD,color:#1a1a1a
    class A,B,C,D front
    class E,F,G dialect
    class H backend
    class I,J runtime
```

配色即叙事：**蓝**=前端（Lexer/Parser/Sema）、**绿**=MLIR 方言层（Tensor/Affine/GPU）、**橙**=后端（NVVM→LLVM→PTX）、**紫**=运行时与评测。分层不是学术洁癖，是信息保真度的工程决策：张量形状、循环结构、并行性在高层方言里是一等公民，每一步降级都把变换留给信息还完整的那一层。

## 仓库骨架

```
MiniTriton/
├── README.md                 # 本文件：一分钟示例 + 架构图 + 复现命令
├── CMakeLists.txt            # 顶层构建脚本
├── CMakePresets.json         # CMake 预设：WSL 下的 Debug 配置
├── docs/grammar.md           # 18 条产生式
├── src/
│   ├── main.cpp              # 入口：读取源文件，按 -emit 选项执行动作
│   └── ast/                 # Lexer.h / Parser.h / AST.h + AST.cpp（AST 定义与 dump）/ SemanticChecker.h（符号表 + 形状检查）
└── tests/                    # lit + FileCheck 测试，测例在 tests/ASTTestCase/、tests/SemanticTestCase/ 下
```

## 复现命令

```bash
mkdir build && cd build
cmake -G Ninja .. -DMLIR_DIR=$HOME/llvm-project/build/lib/cmake/mlir
ninja mini-triton

./bin/mini-triton ../tests/ASTTestCase/readme_example.dsl -emit=ast   # AST，输出到标准错误
./bin/mini-triton ../tests/SemanticTestCase/valid_all_rules.dsl       # 语义检查，有错时输出到标准错误并以 1 退出
```

语义检查在不指定 `-emit` 时运行，在 AST → MLIR 之前拦截前端错误。错误格式为 `行:列 error: 消息`，例如：

```bash
./bin/mini-triton ../tests/SemanticTestCase/matmul_inner_dim.dsl
# 9:9 error: matmul inner dim mismatch: 3 vs 2
```

检查项包括：未定义变量、重复定义（参数和局部变量在同一作用域）、逐元素运算形状一致（标量广播暂不支持）、`matmul` 内维相等且两侧为二维、`matmul` 恰 2 个参数、`reduce_sum` 恰 1 个参数并归约成标量、用户自定义函数的实参个数，以及 `var` 的形状标注与初值一致。省略形状标注的参数和无法推断形状的变量按未知处理，跳过形状检查。

下面这些是规划中的选项，目前还没有实现：

```bash
./bin/mini-triton <file> -emit=mlir -opt   # Tensor Dialect（经优化）
./bin/mini-triton <file> -emit=affine       # Affine 循环层
./bin/mini-triton <file> -emit=ptx          # PTX 汇编
./bin/mini-triton <file> -jit              # Driver API 加载并运行
```

## 测试

```bash
cd build
ninja check-mini-triton                                          # 编译并跑全部测试
~/llvm-project/build/bin/llvm-lit -sv tests                      # 直接用 lit 跑全部测试
~/llvm-project/build/bin/llvm-lit -sv tests/SemanticTestCase/matmul_inner_dim.dsl   # 只跑一个测例
```

测例是 `tests/ASTTestCase/` 下的 `.dsl` 文件：合法样例用 FileCheck 检查 dump 出的 AST，非法样例（在 `invalid/` 下）检查报错的行列号和内容。`tests/SemanticTestCase/` 下是语义检查的测例：反例用 `not` 反转退出码，并检查报错的行列号和内容。新增测试只需在这两个目录下添加 `.dsl` 文件，lit 会自动发现。

## Non-goals（明确不做）

- 控制流（if/for）、函数调用、闭包
- 三维及以上张量、动态形状
- 布尔 / 字符串 / 除 f64 外的类型
