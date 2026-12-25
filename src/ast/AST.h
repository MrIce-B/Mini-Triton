/**
 * @file AST.h
 * @brief Mini-Triton 项目的抽象语法树（AST）相关定义
 * @author wwd
 * @date 2026-12-24
 */

#ifndef MINITRITON_AST_H
#define MINITRITON_AST_H

#include "Lexer.h"

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/Casting.h"

#include <utility>
#include <vector>
#include <optional>

namespace minitriton {

/**
 * @struct VarType
 * @brief 带有形状信息的变量类型。
 */
struct VarType {
    /** 
     * @brief 变量的形状 
    */
    std::vector<int64_t> m_shape;
};

/**
 * @class ExprAST
 * @brief 所有表达式节点的基类。AST 构成一棵树，每个节点通过 std::unique_ptr<> 引用其子节点。
 */
class ExprAST {
public:

    /**
     * @brief 表达式节点的类型枚举。
     */
    enum ExprASTKind {
        Expr_Num,               ///< 数字字面量
        Expr_Literal,           ///< 多维字面量
        Expr_Var,               ///< 变量引用
        Expr_VarDecl,           ///< 变量定义
        Expr_Return,            ///< 返回语句
        Expr_BinOp,             ///< 二元运算符
        Expr_Unary,             ///< 一元运算符
        Expr_Call,              ///< 函数调用
        Expr_Print,             ///< 打印语句
    };

public:

    /**
     * @brief 构造函数，初始化表达式节点的类型和位置信息。
     * @param kind 表达式节点的类型
     * @param location 节点的位置信息
     */
    ExprAST(ExprASTKind kind, Location location) 
        : m_kind(kind), m_location(std::move(location)) {}
    /**
     * @brief 虚析构函数
     */
    virtual ~ExprAST() = default;

    /**
     * @brief 获取表达式节点的类型。
     * @return 表达式节点的类型
     */
    ExprASTKind getKind() const { return m_kind; }

    /**
     * @brief 获取表达式节点的位置信息。
     * @return 表达式节点的位置信息
     */
    const Location &getLocation() { return m_location; }


private:

    /**
     * @brief 表达式节点类型。
     */
    const ExprASTKind m_kind;

    /**
     * @brief 节点的位置信息。
     */
    Location m_location;
};

/**
 * @brief 表达式列表（语句块）。
 */
using ExprASTList = std::vector<std::unique_ptr<ExprAST>>;

/**
 * @class NumberExprAST
 * @brief 数字字面量表达式节点。如 "1.0"
 */
class NumberExprAST : public ExprAST {
public:

    /**
     * @brief 构造函数，初始化数字字面量表达式节点的值和位置信息。
     * @param val 数字字面量的值
     * @param location 节点的位置信息
     */
    NumberExprAST(double val, Location location) 
        : ExprAST(Expr_Num, std::move(location)), m_val(val) {}

    /**
     * @brief 获取数字字面量的值。
     * @return 数字字面量的值
     */
    double getValue() const { return m_val; }

    /**
     * @brief LLVM 风格的 RTTI。
     * @param c 待判断的表达式节点
     * @return 该节点是否为本类型
     */    
    static bool classof(const ExprAST *e) { return e->getKind() == Expr_Num; }

public:

    /**
     * @brief 数字字面量的值
     */
    double m_val;
};

/**
 * @class LiteralExprAST
 * @brief 张量字面量表达式节点。如 `[[1,2],[3,4]]` 这种多维字面量。
 */
class LiteralExprAST : public ExprAST {
public:

    /**
     * @brief 构造函数，初始化字面量表达式节点的值和位置信息。
     * @param location 节点的位置信息
     * @param values 字面量的值
     * @param dims 字面量的维度
     */
    LiteralExprAST(std::vector<std::unique_ptr<ExprAST>> values,
                    std::vector<int64_t> dims, Location location )
        : ExprAST(Expr_Literal, std::move(location)), m_values(std::move(values)), m_dims(std::move(dims)) {}

        /**
         * @brief 获取字面量的值。
         * @return 字面量的值
         */
        llvm::ArrayRef<std::unique_ptr<ExprAST>> getValues() const { return m_values; }

        /**
         * @brief 获取字面量的维度。
         * @return 字面量的维度
         */
        llvm::ArrayRef<int64_t> getDims() const { return m_dims; }

        /**
         * @brief LLVM 风格的 RTTI。
         * @param e 待判断的表达式节点
         * @return 该节点是否为本类型
         */
        static bool classof(const ExprAST *e) { return e->getKind() == Expr_Literal; }


public:

    /**
     * @brief 字面量的值
     */
    std::vector<std::unique_ptr<ExprAST>> m_values;

    /**
     * @brief 字面量的维度
     */
    std::vector<int64_t> m_dims;
};


/**
 * @class VariableExprAST
 * @brief 变量表达式节点。如 `x`、`y`、`z
 */
class VariableExprAST : public ExprAST {
public:
    
    /**
     * @brief 构造函数，初始化变量表达式节点的名称和位置信息。
     * @param name 变量的名称
     * @param location 节点的位置信息
     */
    VariableExprAST(std::string name, Location location) 
        : ExprAST(Expr_Var, std::move(location)), m_name(std::move(name)) {}

    /**
     * @brief 获取变量的名称。
     * @return 变量的名称
     */
    const std::string &getName() const { return m_name; }

    /**
     * @brief LLVM 风格的 RTTI。
     * @param e 待判断的表达式节点
     * @return 该节点是否为本类型
     */
    static bool classof(const ExprAST *e) { return e->getKind() == Expr_Var; }

public:

    /**
     * @brief 变量名
     */
    std::string m_name;
};

/**
 * @class VarDeclExprAST
 * @brief 变量定义表达式节点。如 `var x = [[1,2],[3,4]]` 。
 */
class VarDeclExprAST : public ExprAST {
public:

    /**
     * @brief 构造函数，初始化变量定义表达式节点的名称、类型、初始化值和位置信息。
     * @param name 变量的名称
     * @param type 变量的类型
     * @param initVal 变量的初始化值
     * @param location 节点的位置信息
     */
    VarDeclExprAST(std::string name, VarType type, std::unique_ptr<ExprAST> initVal, Location location)
        : ExprAST(Expr_VarDecl, std::move(location)), m_name(name), m_type(std::move(type)), m_initVal(std::move(initVal)) {}

    /**
     * @brief 获取变量的名称。
     * @return 变量的名称
     */
    llvm::StringRef getName() const { return m_name; }

    /**
     * @brief 获取变量的初始化表达式。
     * @return 变量的初始化表达式
     */
    ExprAST *getInitVal() const { return m_initVal.get(); }

    /**
     * @brief 获取变量的类型。
     * @return 变量的类型
     */
    const VarType &getType() const { return m_type; }

    /**
     * @brief LLVM 风格的 RTTI。
     * @param e 待判断的表达式节点
     * @return 该节点是否为本类型
     */
    static bool classof(const ExprAST *e) { return e->getKind() == Expr_VarDecl; }

public:

    /**
     * @brief 变量名
     */
    std::string m_name;

    /**
     * @brief 变量类型
     */
    VarType m_type;

    /**
     * @brief 变量初始化表达式
     */
    std::unique_ptr<ExprAST> m_initVal;
};

/**
 * @class ReturnExprAST
 * @brief 返回表达式节点。如 `return x` 。
 */
class ReturnExprAST : public ExprAST {
public:
    
    /**
     * @brief 构造函数，初始化返回表达式节点的返回值和位置信息。
     * @param retVal 返回值表达式，没有返回值时为 std::nullopt
     * @param location 节点的位置信息
     */
    ReturnExprAST(std::optional<std::unique_ptr<ExprAST>> retVal, Location location)
        : ExprAST(Expr_Return, std::move(location)), m_retExpr(std::move(retVal)) {}

    /**
     * @brief 获取返回值表达式。
     * @return 返回值表达式，如果没有返回值则返回 std::nullopt
     */
    std::optional<ExprAST *> getRetVal() const { 
        if (m_retExpr.has_value()) {
            return m_retExpr.value().get();
        }
        return std::nullopt;
    }

    /**
     * @brief LLVM 风格的 RTTI。
     * @param e 待判断的表达式节点
     * @return 该节点是否为本类型
     */
    static bool classof(const ExprAST *e) { return e->getKind() == Expr_Return; }

public:

    /**
     * @brief 返回表达式的值, 可以为空。
     */
    std::optional<std::unique_ptr<ExprAST>> m_retExpr;
};

/**
 * @class BinaryExprAST
 * @brief 二元运算符表达式节点。如 `x + y` 。
 */
class BinaryExprAST : public ExprAST {
public:
    /**
     * @brief 构造函数。
     * @param loc 位置信息
     * @param op 运算符
     * @param lhs 左操作数
     * @param rhs 右操作数
     */
    BinaryExprAST(char op, std::unique_ptr<ExprAST> lhs, std::unique_ptr<ExprAST> rhs, Location location)
        : ExprAST(Expr_BinOp, std::move(location)), m_op(op), m_lhs(std::move(lhs)), m_rhs(std::move(rhs)) {}

    /**
     * @brief 返回左操作数。
     * @return 左操作数
     */
    ExprAST *getLHS() const { return m_lhs.get(); }

    /**
     * @brief 返回右操作数。
     * @return 右操作数
     */
    ExprAST *getRHS() const { return m_rhs.get(); }

    /**
     * @brief 返回运算符。
     * @return 运算符
     */
    char getOp() const { return m_op; }

    /**
     * @brief LLVM 风格的 RTTI。
     * @param c 待判断的表达式节点
     * @return 该节点是否为本类型
     */
    static bool classof(const ExprAST *e) { return e->getKind() == Expr_BinOp; }

public:
    
    /**
     * 运算符
     */
    char m_op;

    /**
     * @brief 左右子表达式
     */
    std::unique_ptr<ExprAST> m_lhs, m_rhs;
};

/**
 * @class UnaryExprAST
 * @brief 一元运算符表达式节点。如 `-x` 。
 */
class UnaryExprAST : public ExprAST {
public:

    /**
     * @brief 构造函数。
     * @param loc 位置信息
     * @param op 运算符
     * @param operand 操作数
     */
    UnaryExprAST(char op, std::unique_ptr<ExprAST> operand, Location location)
        : ExprAST(Expr_Unary, std::move(location)), m_op(op), m_operand(std::move(operand)) {}

    /**
     * @brief 返回操作数。
     * @return 操作数
     */
    ExprAST *getOperand() const { return m_operand.get(); }

    /**
     * @brief 返回运算符。
     * @return 运算符
     */
    char getOp() const { return m_op; }

    /**
     * @brief LLVM 风格的 RTTI。
     * @param c 待判断的表达式节点
     * @return 该节点是否为本类型
     */
    static bool classof(const ExprAST *e) { return e->getKind() == Expr_Unary; }

public:

    /**
     * 运算符
     */
    char m_op;

    /**
     * @brief 操作数
     */
    std::unique_ptr<ExprAST> m_operand;
};


/**
 * @class CallExprAST
 * @brief 函数调用表达式节点。如 `foo(x, y)` 。
 */
class CallExprAST : public ExprAST {
public:
    /**
     * @brief 构造函数。
     * @param location 位置信息
     * @param callee 调用的函数名
     * @param args 实参列表
     */
    CallExprAST(std::string callee, std::vector<std::unique_ptr<ExprAST>> args, Location location)
        : ExprAST(Expr_Call, std::move(location)), m_callee(callee), m_args(std::move(args)) {}

    /**
     * @brief 返回被调用的函数名。
     * @return 函数名
     */
    llvm::StringRef getCallee() const { return m_callee; }

    /**
     * @brief 返回实参列表。
     * @return 实参列表
     */
    llvm::ArrayRef<std::unique_ptr<ExprAST>> getArgs() const { return m_args; }

    /**
     * @brief LLVM 风格的 RTTI。
     * @param c 待判断的表达式节点
     * @return 该节点是否为本类型
     */
    static bool classof(const ExprAST *e) { return e->getKind() == Expr_Call; }

public:

    /**
     * @brief 被调用的函数名。
     */
    std::string m_callee;

    /**
     * @brief 实参列表
     */
    std::vector<std::unique_ptr<ExprAST>> m_args;
};

/**
 * @class PrintExprAST
 * @brief 打印表达式节点。如 `print(x)` 。
 */
class PrintExprAST : public ExprAST {
public:
    /**
     * @brief 构造函数。
     * @param location 位置信息
     * @param arg 要打印的参数
     */
    PrintExprAST(std::unique_ptr<ExprAST> arg, Location location)
        : ExprAST(Expr_Print, std::move(location)), m_arg(std::move(arg)) {}

    ExprAST *getArg() const { return m_arg.get(); }
    /**
     * @brief LLVM 风格的 RTTI。
     * @param e 待判断的表达式节点
     * @return 该节点是否为本类型
     */
    static bool classof(const ExprAST *e) { return e->getKind() == Expr_Print; }
public:

    /**
     * @brief 要打印的参数。
     */
    std::unique_ptr<ExprAST> m_arg;
};



/**
 * @struct ParamAST
 * @brief 函数参数节点。
 */
struct ParamAST {
    /**
     * @brief 参数名
     */
    std::string m_name;
    /**
     * @brief 参数类型，未指定形状时 shape 为空。
     */
    VarType m_type;
};

/**
 * @class PrototypeAST
 * @brief 函数原型节点。记录函数名及其参数（参数名和可选的形状，参数个数由参数列表隐含确定）。
 */
class PrototypeAST {

public:
    /**
     * @brief 构造函数。
     * @param name 函数名
     * @param args 参数列表
     * @param location 位置信息
     */
    PrototypeAST(std::string name, std::vector<ParamAST> args, Location location)
        : m_name(name), m_args(std::move(args)), m_location(std::move(location)) {}

    /**
     * @brief 返回位置信息。
     * @return 位置信息
     */
    const Location getLocation() const { return m_location; }

    /**
     * @brief 返回函数名。
     * @return 函数名
     */
    llvm::StringRef getName() const { return m_name; }

    /**
     * @brief 返回参数列表。
     * @return 参数列表
     */
    llvm::ArrayRef<ParamAST> getArgs() const { return m_args; }

public:    
    /**
     * @brief 位置信息
     */
    Location m_location;

    /**
     * @brief 函数名
     */
    std::string m_name;

    /**
     * @brief 参数列表
     */
    std::vector<ParamAST> m_args;
};

/**
 * @class FunctionAST
 * @brief 函数定义。
 */
class FunctionAST {
public:
    /**
     * @brief 构造函数。
     * @param proto 函数原型
     * @param body 函数体
     */
    FunctionAST(std::unique_ptr<PrototypeAST> proto,
                std::unique_ptr<ExprASTList> body)
            : m_proto(std::move(proto)), m_body(std::move(body)) {}

    /**
     * @brief 返回函数原型。
     * @return 函数原型
     */
    PrototypeAST *getProto() { return m_proto.get(); }

    /**
     * @brief 返回函数体。
     * @return 函数体
     */
    ExprASTList *getBody() { return m_body.get(); }

public:
    /**
     * @brief 函数原型。
     */
    std::unique_ptr<PrototypeAST> m_proto;
    /**
     * @brief 函数体。
     */
    std::unique_ptr<ExprASTList> m_body;
};

/**
 * @class ModuleAST
 * @brief 需要一起处理的一组函数（模块）。
 */
class ModuleAST {
public:
    /**
     * @brief 构造函数。
     * @param functions 模块中的函数列表
     */
    ModuleAST(std::vector<FunctionAST> functions)
        : m_functions(std::move(functions)) {}
    /**
     * @brief 返回函数列表的起始迭代器。
     * @return 起始迭代器
     */
    auto begin() { return m_functions.begin(); }

    /**
     * @brief 返回函数列表的结束迭代器。
     * @return 结束迭代器
     */
    auto end() { return m_functions.end(); }


public:

    /**
     * @brief 模块中的函数列表。
     */
    std::vector<FunctionAST> m_functions;
};

/**
 * @brief 输出模块的 AST。
 * @param module 要输出的模块
 */
void dump(ModuleAST &);


} // namespace minitriton
#endif // MINITRITON_AST_H