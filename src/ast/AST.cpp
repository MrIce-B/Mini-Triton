/**
 * @file AST.cpp
 * @brief Mini-Triton 语言 AST 打印（dump）功能的实现。
 * @author wwd
 * @date 2026-12-25
 */

#include "AST.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/Twine.h"
#include "llvm/ADT/TypeSwitch.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/raw_ostream.h"

#include <string>

using namespace minitriton;

namespace {

/**
 * @struct Indent
 * @brief 用于在遍历 AST 时增加和减少缩进级别的 RAII 辅助结构。
 */
struct Indent {
    Indent(int &level) : level(level) { ++level; } 
    ~Indent() { --level; }
    int &level;
};

class ASTDumper {
public:
    /**
     * @brief 打印模块及其中的所有函数。
     * @param node 模块节点
     */
    void dump(ModuleAST *node);

private:
    void dump(FunctionAST *node);
    void dump(PrototypeAST *node);
    void dump(const ParamAST &node);
    void dump(ExprASTList *exprList);
    void dump(ExprAST *expr);
    void dump(VarDeclExprAST *varDecl);
    void dump(const VarType &type);
    void dump(ReturnExprAST *node);
    void dump(BinaryExprAST *node);
    void dump(UnaryExprAST *node);
    void dump(VariableExprAST *node);
    void dump(PrintExprAST *node);
    void dump(CallExprAST *node);
    void dump(NumberExprAST *num);
    void dump(LiteralExprAST *node);   

    /**
     * @brief 按当前缩进级别打印相应数量的空格。
     */
    void indent() {
        for (int i = 0; i < curIndent; i++)
            llvm::errs() << "    ";
    }

private:
    /**
     * @brief 当前缩进级别。
     */
    int curIndent = 0;
};

} // namespace


/**
 * @brief 返回节点位置信息的格式化字符串，格式为“@文件名:行号:列号”。
 * @param node AST 节点
 * @return 格式化后的位置字符串
 */
template <typename T> 
static std::string loc(T *node) {
    const auto &loc = node->getLocation();
    return (llvm::Twine("@") + *loc.m_file + ":" + llvm::Twine(loc.m_line) + ":" +
            llvm::Twine(loc.m_col))
            .str();
}

/**
 * @brief 辅助宏：增加一级缩进，并按当前缩进打印行首空格。
 */
#define INDENT()                        \
    Indent level_(curIndent);           \
    indent();      

/**
 * @brief 把通用的表达式节点分派给对应子类的打印函数，分派时借助 RTTI 判断节点的实际类型。
 * @param expr 表达式节点
 */
void ASTDumper::dump(ExprAST *expr) {
    llvm::TypeSwitch<ExprAST *>(expr)
        .Case<BinaryExprAST, CallExprAST, LiteralExprAST, NumberExprAST,
                PrintExprAST, ReturnExprAST, UnaryExprAST, VarDeclExprAST,
                VariableExprAST>(
            [&](auto *node) { this->dump(node); })
        .Default([&](ExprAST *) {
            // 没有匹配任何子类，回退为输出通用的提示信息。
            INDENT();
            llvm::errs() << "unknown Expr, kind " << expr->getKind() << ">\n";
        });
}

/**
 * @brief 打印变量声明：依次输出变量名、类型，然后递归打印初始化表达式。
 * @param varDecl 变量声明节点
 */
void ASTDumper::dump(VarDeclExprAST *varDecl) {
    INDENT();
    llvm::errs() << "VarDecl " << varDecl->getName();
    dump(varDecl->getType());
    llvm::errs() << " " << loc(varDecl) << "\n";
    dump(varDecl->getInitVal());
}


/**
 * @brief 打印语句块，即一个表达式列表。
 * @param exprList 表达式列表
 */
void ASTDumper::dump(ExprASTList *exprList) {
    INDENT();
    llvm::errs() << "Block {\n";
    for (auto &expr : *exprList)
        dump(expr.get());
    indent();
    llvm::errs() << "} //Block\n";
}

/**
 * @brief 打印数字字面量，只输出它的值。
 * @param num 数字字面量节点
 */
void ASTDumper::dump(NumberExprAST *num) {
    INDENT();
    llvm::errs() << num->getValue() << " " << loc(num) << "\n";
}

/**
 * @brief 递归打印字面量的辅助函数，可以处理嵌套数组，例如：
 *        [ [ 1, 2 ], [ 3, 4 ] ]
 *        打印时在每一层都标出该层的维度：
 *        <2,2>[<2>[ 1, 2 ], <2>[ 3, 4 ] ]
 * @param litOrNum 字面量节点或数字节点
 */
void printLitHelper(ExprAST *litOrNum) {
    // 字面量表达式内部只能是数字或另一个字面量。
    if (auto *num = llvm::dyn_cast<NumberExprAST>(litOrNum)) {
        llvm::errs() << num->getValue();
        return;
    }
    auto *literal = llvm::cast<LiteralExprAST>(litOrNum);

    // 先打印该字面量的维度。
    llvm::errs() << "<";
    llvm::interleaveComma(literal->getDims(), llvm::errs());
    llvm::errs() << ">";

    // 然后打印内容，对列表中的每个元素递归处理。
    llvm::errs() << "[ ";
    llvm::interleaveComma(literal->getValues(), llvm::errs(),
                          [&](auto &elt) { printLitHelper(elt.get()); });
    llvm::errs() << "]";
}

/**
 * @brief 打印字面量，具体实现见上面的递归辅助函数。
 * @param node 字面量节点
 */
void ASTDumper::dump(LiteralExprAST *node) {
    INDENT();
    llvm::errs() << "Literal: ";
    printLitHelper(node);
    llvm::errs() << " " << loc(node) << "\n";
}

/**
 * @brief 打印变量引用，只输出变量名。
 * @param node 变量引用节点
 */
void ASTDumper::dump(VariableExprAST *node) {
    INDENT();
    llvm::errs() << "var: " << node->getName() << " " << loc(node) << "\n";
}

/**
 * @brief 打印 return 语句，先输出 Return，再输出它可选的返回表达式。
 * @param node return 语句节点
 */
void ASTDumper::dump(ReturnExprAST *node) {
    INDENT();
    llvm::errs() << "Return\n";
    if (auto retVal = node->getRetVal()) {
        dump(*retVal);
        return;
    }
    {
        INDENT();
        llvm::errs() << "(void)\n";
    }
}

/**
 * @brief 打印二元运算：先输出运算符，再依次递归打印左侧和右侧操作数。
 * @param node 二元运算节点
 */
void ASTDumper::dump(BinaryExprAST *node) {
    INDENT();
    llvm::errs() << "BinOp: " << node->getOp() << " " << loc(node) << "\n";
    dump(node->getLHS());
    dump(node->getRHS());
}


/**
 * @brief 打印一元运算：先输出运算符，再递归打印操作数。
 * @param node 一元运算节点
 */
void ASTDumper::dump(UnaryExprAST *node) {
    INDENT();
    llvm::errs() << "UnOp: " << node->getOp() << " " << loc(node) << "\n";
    dump(node->getOperand());
}

/**
 * @brief 打印函数调用：先输出被调用的函数名，再逐个递归打印各个实参。
 * @param node 函数调用节点
 */
void ASTDumper::dump(CallExprAST *node) {
    INDENT();
    llvm::errs() << "Call '" << node->getCallee() << "' [ " << loc(node) << "\n";
    for (auto &arg : node->getArgs())
        dump(arg.get());
    indent();
    llvm::errs() << "]\n";
}

/**
 * @brief 打印内置的 print 调用：先输出 Print，再递归打印它的参数。
 * @param node print 调用节点
 */
void ASTDumper::dump(PrintExprAST *node) {
    INDENT();
    llvm::errs() << "Print [ " << loc(node) << "\n";
    dump(node->getArg());
    indent();
    llvm::errs() << "]\n";
}

/**
 * @brief 打印类型：只把形状输出在一对尖括号之间。
 * @param type 类型
 */
void ASTDumper::dump(const VarType &type) {
    llvm::errs() << "<";
    llvm::interleaveComma(type.m_shape, llvm::errs());
    llvm::errs() << ">";
}

/**
 * @brief 打印函数参数：输出参数名和形状。
 * @param param 参数
 */
void ASTDumper::dump(const ParamAST &param) {
    llvm::errs() << param.m_name;
    dump(param.m_type);
}

/**
 * @brief 打印函数原型：先输出函数名，再输出各个参数的名字和形状。
 * @param node 函数原型节点
 */
void ASTDumper::dump(PrototypeAST *node) {
    INDENT();
    llvm::errs() << "Proto '" << node->getName() << "' " << loc(node) << "\n";
    indent();
    llvm::errs() << "Params: [";
    llvm::interleaveComma(node->getArgs(), llvm::errs(),
                          [&](const ParamAST &arg) { dump(arg); });
    llvm::errs() << "]\n";
}

/**
 * @brief 打印函数：先打印函数原型，再打印函数体。
 * @param node 函数定义节点
 */
void ASTDumper::dump(FunctionAST *node) {
    INDENT();
    llvm::errs() << "Function \n";
    dump(node->getProto());
    dump(node->getBody());
}

/**
 * @brief 打印模块：依次遍历模块中的各个函数并逐个打印。
 * @param node 模块节点
 */
void ASTDumper::dump(ModuleAST *node) {
    INDENT();
    llvm::errs() << "Module:\n";
    for (auto &f : *node)
        dump(&f);
}

namespace minitriton {

/**
 * @brief 输出模块的 AST。
 * @param module 要输出的模块
 */
void dump(ModuleAST &module) { ASTDumper().dump(&module); }

} // namespace minitriton