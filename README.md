# MiniTriton

> 一个教学用途的迷你张量 DSL：**15 条产生式**的语言前端 + **MLIR 分层降级**编译到 GPU（Tensor → Affine → GPU → NVVM/LLVM → PTX）+ CUDA Driver API JIT 运行。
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

期望输出（W5 端到端对拍的黄金值）：

```
[[19., 22.], [43., 50.]]      # matmul
70.                           # reduce_sum(a*b) = 5 + 12 + 21 + 32
```

## 语言范围（立死，不再扩）

**函数 / 二维张量 / 逐元素运算 / reduce / matmul / print**，其他一律 W9 之后再说。

纪律：**语法 ≤ 15 个产生式，减法再做减法。** 语法越小，越快进入编译核心——前端只有 10h 预算，把时间花在 MLIR 上，而不是花在写第 16 条产生式上。

## 文法（15 条，详见 [docs/grammar.md](docs/grammar.md)）

```
// 01 program    → funcDef*
// 02 funcDef    → 'def' ID '(' [ param {',' param} ] ')' '{' stmt* '}'
// 03 param      → ID [ '<' shape '>' ]
// 04 stmt       → varDecl | printStmt | returnStmt | exprStmt
// 05 varDecl    → 'var' ID [ '<' shape '>' ] '=' expr
// 06 printStmt  → 'print' '(' expr ')'
// 07 returnStmt → 'return' [ expr ]
// 08 exprStmt   → expr
// 09 expr       → addExpr
// 10 addExpr    → mulExpr { ('+'|'-') mulExpr }
// 11 mulExpr    → unary { ('*'|'/') unary }
// 12 unary      → '-' unary | primary
// 13 primary    → literal | ID | builtin | '(' expr ')'
// 14 builtin    → 'matmul' '(' expr ',' expr ')' | 'reduce_sum' '(' expr ')'
// 15 literal    → NUMBER | '[' [ literal {',' literal} ] ']'
```

`# 行注释`在词法层直接跳过，不占产生式额度。

## 架构

```mermaid
flowchart LR
    A[".dsl 源码"] --> B["Lexer"] --> C["Parser → AST"] --> D["Sema<br/>符号表+类型检查"]
    D --> E["Tensor Dialect<br/>(W5 自定义)"] --> F["Affine 循环层<br/>(Ch5 同款)"] --> G["GPU Dialect<br/>(W6)"]
    G --> H["NVVM → LLVM → PTX<br/>(W6)"] --> I["Driver API JIT 运行时<br/>(W7)"] --> J["benchmark / NCU<br/>(W8)"]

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

## 路线图（逐段点亮）

| 周次  | 交付                                                    | 点亮的架构段           |
| --- | ----------------------------------------------------- | ---------------- |
| W5  | lexer / parser / sema / mlir-gen + 自定义 Tensor Dialect | 蓝 + 绿（Tensor）    |
| W6  | Affine 循环层 → GPU Dialect → NVVM/LLVM → PTX            | 绿（Affine/GPU）+ 橙 |
| W7  | CUDA Driver API JIT 运行时                               | 紫（运行时）           |
| W8  | benchmark + NCU 性能剖析                                  | 紫（评测）            |
| W9+ | 语言扩展（控制流 / 更多算子 / 高维张量）                               | —                |

## 仓库骨架

```
MiniTriton/
├── README.md                 # 本文件：一分钟示例 + 架构图 + 复现命令
├── docs/grammar.md           # 15 条产生式 + 合法/非法样例
├── src/                      # W5 才开始填：lexer / parser / sema / mlir-gen
└── tests/                    # .dsl 样例 + 期望输出（W5 端到端对拍用）
```

## 复现命令（W5 起逐步可用）

```bash
mkdir build && cd build
cmake .. && make -j$(nproc)

./minitriton ../tests/matmul.dsl -emit=ast      # W5：AST
./minitriton ../tests/matmul.dsl -emit=mlir -opt  # W5：Tensor Dialect（经优化）
./minitriton ../tests/matmul.dsl -emit=affine   # W5：Affine 循环层
./minitriton ../tests/matmul.dsl -emit=ptx      # W6：PTX 汇编
./minitriton ../tests/matmul.dsl -jit           # W7：Driver API 加载并运行
```

> 对拍口径：所有 `tests/*.dsl` 都配有期望输出，任何一层 IR 都可单独 dump 与 round-trip——结构合法性交给 MLIR verifier，语义正确性靠数值对齐兜底。

## Non-goals（W9 之前明确不做）

- 控制流（if/for）、函数调用、闭包
- 三维及以上张量、动态形状
- 布尔 / 字符串 / 除 f64 外的类型
