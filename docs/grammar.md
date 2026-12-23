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
