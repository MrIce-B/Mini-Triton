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
