/**
 * @file Parser.h
 * @brief 解析器头文件
 * @author wwd 
 * @date 2026-12-24
 */

#ifndef MINITRITON_PARSER_H
#define MINITRITON_PARSER_H

#include "Lexer.h"
#include "AST.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/Format.h"
#include "llvm/Support/raw_ostream.h"

#include <cctype>
#include <map>
#include <utility>
#include <vector>
#include <optional>

namespace minitriton {


/**
 * @class Parser
 * @brief Mini-Triton 语言的简单递归下降语法分析器。它把词法分析器提供的 Token 流转换成格式正确的 AST。
 *        这里不执行任何语义检查或符号解析：例如变量通过字符串引用，代码中引用未声明的变量也能解析成功。
 */    
class Parser {

public:
    /**
     * @brief 构造函数
     * @param lexer 词法分析器引用
     */
    Parser(Lexer &lexer) : m_lexer(lexer) {}

    /**
     * @brief 解析完整的模块。模块是一个函数定义的列表。
     *        文法：Module ::= funcDef*
     * @return 模块的 AST，解析失败时返回 nullptr
     */
    std::unique_ptr<ModuleAST> parseModule() {
        // 预读第一个 Token，初始化词法分析器。
        m_lexer.getNextToken(); 

        // 逐个解析函数定义，并保存到这个列表中。
        std::vector<FunctionAST> functions;
        while (m_lexer.getCurToken() != tok_eof) {
            // 模块顶层只能出现函数定义；parseDefinition 失败时已经报过错，这里不再重复报告。
            if (m_lexer.getCurToken() != tok_def)
                return parseError<ModuleAST>("def", "at beginning of module");
            auto f = parseDefinition();
            if (!f)
                return nullptr;
            functions.push_back(std::move(*f));
        }
        return std::make_unique<ModuleAST>(std::move(functions));
    }

private:
    /**
     * @brief 解析函数定义：先解析函数原型（def、函数名、参数列表），再解析包含语句列表的语句块。
     *        文法：funcDef ::= 'def' ID '(' [ param {',' param} ] ')' '{' stmt* '}'
     *        其中前半部分由 parsePrototype 解析，后半部分 '{' stmt* '}' 由 parseBlock 解析。
     * @return 函数定义节点，解析失败时返回 nullptr
     */
    std::unique_ptr<FunctionAST> parseDefinition() {
        // 解析函数原型
        auto proto = parsePrototype();                                                                       
        if (!proto) {
            return nullptr;
        }
        // 解析函数体
        if (auto block = parseBlock())
            return std::make_unique<FunctionAST>(std::move(proto), std::move(block));

        return nullptr;
    }

    /**
     * @brief 解析函数原型，即 funcDef 的前半部分：关键字 def、函数名和带可选形状的参数列表。
     *        文法：'def' ID '(' [ param {',' param} ] ')'
     *              param ::= ID [ '<' shape '>' ]
     *        其中 param 只对应循环体内解析单个参数的那几行。
     * @return 函数原型节点，解析失败时返回 nullptr
     */
    std::unique_ptr<PrototypeAST> parsePrototype() {
        auto loc = m_lexer.getLastLocation();
        // 解析'def'
        if (m_lexer.getCurToken() != tok_def) {
            return parseError<PrototypeAST>("def", "in prototype");
        }
        m_lexer.consume(tok_def);

        // 解析 ID
        if (m_lexer.getCurToken() != tok_identifier) {
            return parseError<PrototypeAST>("function name", "in prototype");
        }
        std::string funcName(m_lexer.getId());
        m_lexer.consume(tok_identifier);

        // 解析 '('
        if (m_lexer.getCurToken() != '(') {
            return parseError<PrototypeAST>("(", "in prototype");
        }
        m_lexer.consume(Token('('));

        // 解析  [ param {',' param} ]
        std::vector<ParamAST> args;
        if (m_lexer.getCurToken() != ')') {
            // 循环解析 param
            do {
                auto param = parseParam();
                if (!param) 
                    return nullptr;
                // 构造 ID<shape> 
                args.push_back(std::move(*param));

                if (m_lexer.getCurToken() != ',') 
                    break;
                m_lexer.consume(Token(','));

            } while (true);
        }
        if (m_lexer.getCurToken() != ')') 
            return parseError<PrototypeAST>(")", "to end function prototype");
        
        // 解析成功
        m_lexer.consume(Token(')'));
        return std::make_unique<PrototypeAST>(funcName, std::move(args), std::move(loc));
    }

    /**
     * @brief 解析单个参数：参数名和可选的形状。
     *        文法：param ::= ID [ '<' shape '>' ]
     * @return 参数，解析失败时返回 nullptr
     */
    std::unique_ptr<ParamAST> parseParam() {
        if (m_lexer.getCurToken() != tok_identifier) 
            return parseError<ParamAST>("identifier", "in function parameter list");
        // 解析 ID
        std::string name(m_lexer.getId());
        m_lexer.consume(tok_identifier);
        // 解析 ['<' shape '>']
        // 形状是可选的： 省略类型时形状为空，留待后续推断。
        VarType type;
        if (m_lexer.getCurToken() == '<') {
            // 解析 shape
            auto parsedType = parseType();
            if (!parsedType) 
                return nullptr;
            type = std::move(*parsedType);
        }
        return std::make_unique<ParamAST>(ParamAST{std::move(name), std::move(type)});
    }


    /**
     * @brief 解析语句块：一个由花括号包裹的语句列表。
     *        文法：block ::= '{' stmt* '}'
     *        其中每条语句由 parseStmt 解析，语句之间用分号分隔。
     * @return 表达式列表，解析失败时返回 nullptr
     */
    std::unique_ptr<ExprASTList> parseBlock() {
        if (m_lexer.getCurToken() != '{') 
            return parseError<ExprASTList>("{", "to begin block");
        m_lexer.consume(Token('{'));

        auto exprList = std::make_unique<ExprASTList>();
        // 忽略掉空语句，跳过连续的分号
        while (m_lexer.getCurToken() == ';')
            m_lexer.consume(Token(';'));

        while (m_lexer.getCurToken() != '}' && m_lexer.getCurToken() != tok_eof) {
            auto stmt = parseStmt();
            if (!stmt)
                return nullptr;
            exprList->push_back(std::move(stmt));
            // 各个语句之间必须用分号分隔。
            if (m_lexer.getCurToken() != ';') 
                return parseError<ExprASTList>(";", "after expression");
            // 忽略空语句：跳过连续的分号。
            while (m_lexer.getCurToken() == ';')
                m_lexer.consume(Token(';'));
        }

        if (m_lexer.getCurToken() != '}') 
            return parseError<ExprASTList>("}", "to close block");
        
        m_lexer.consume(Token('}'));
        return exprList;
    }

    /**
     * @brief 解析单条语句，根据当前 Token 选择对应的语句类型。
     *        文法：stmt ::= varDecl | printStmt | returnStmt | exprStmt
     *        其中 print 语句没有单独的分支：print(...) 作为表达式，走表达式语句分支解析。
     * @return 语句节点，解析失败时返回 nullptr
     */
    std::unique_ptr<ExprAST> parseStmt() {
        if (m_lexer.getCurToken() == tok_var) 
            return parseDeclaration();
        if (m_lexer.getCurToken() == tok_return)
            return parseReturn();
        return parseExpression();
    }

    /**
     * @brief 解析变量声明。它以关键字 var 开始，后面依次是标识符、可选的形状和初始化表达式。
     *        文法：varDecl ::= 'var' ID [ '<' shape '>' ] '=' expr
     * @return 变量声明节点，解析失败时返回 nullptr
     */
    std::unique_ptr<VarDeclExprAST> parseDeclaration() {
        if (m_lexer.getCurToken() != tok_var)
            return parseError<VarDeclExprAST>("var", "to begin declaration");
        auto loc = m_lexer.getLastLocation();
        // 消耗 var
        m_lexer.consume(tok_var);

        if (m_lexer.getCurToken() != tok_identifier)
            return parseError<VarDeclExprAST>("identifier", "after 'var' declaration");

        std::string id(m_lexer.getId());
        // 消耗 identifier
        m_lexer.consume(tok_identifier);

        // 形状是可选的，可以由初始化表达式推断。
        std::unique_ptr<VarType> type; 
        if (m_lexer.getCurToken() == '<') {
            type = parseType();
            if (!type)
                return nullptr;
        }

        if (!type)
            type = std::make_unique<VarType>();

        if (m_lexer.getCurToken() != '=')
            return parseError<VarDeclExprAST>("=", "in variable declaration");
        m_lexer.consume(Token('='));
        auto expr = parseExpression();
        if (!expr)
            return nullptr;
        return std::make_unique<VarDeclExprAST>(std::move(id), std::move(*type), std::move(expr), std::move(loc));
    }

    /**
     * @brief 解析形状说明。
     *        文法：'<' shape '>'，其中 shape ::= num {',' num}
     * @return 类型，解析失败时返回 nullptr
     */    
    std::unique_ptr<VarType> parseType() {
        if (m_lexer.getCurToken() != '<') 
            return parseError<VarType>("<", "to begin type");
        m_lexer.consume(Token('<'));

        auto type = std::make_unique<VarType>();

        while (true) {
            if (m_lexer.getCurToken() != tok_number)
                return parseError<VarType>("<number>", "in type shape");
            type->m_shape.push_back(static_cast<int64_t>(m_lexer.getValue()));
            m_lexer.consume(tok_number);
            if (m_lexer.getCurToken()!= ',')
                break;
            m_lexer.consume(Token(','));
        }

        if (m_lexer.getCurToken() != '>')
            return parseError<VarType>(">", "to end type");
        m_lexer.consume(Token('>'));
        return type;
    }

    /**
     * @brief 解析 return 语句。
     *        文法：return ::= return ; | return expr ;
     * @return return 语句节点，解析失败时返回 nullptr
     */
    std::unique_ptr<ReturnExprAST> parseReturn() {
        auto loc = m_lexer.getLastLocation();
        m_lexer.consume(tok_return);

        // return 的参数是可选的
        std::optional<std::unique_ptr<ExprAST>> expr;
        if (m_lexer.getCurToken() != ';') {
            // 注意：不能直接把 parseExpression() 的结果赋给 optional，
            // 否则空的 unique_ptr 也会让 optional 变成有值状态。
            auto retExpr = parseExpression();
            if (!retExpr)
                return nullptr;
            expr = std::move(retExpr);
        }
        return std::make_unique<ReturnExprAST>(std::move(expr),std::move(loc));
    }

    /**
     * @brief 解析完整的表达式。
     *        文法：expr ::= addExpr
     * @return 表达式节点，解析失败时返回 nullptr
     */    
    std::unique_ptr<ExprAST> parseExpression() {
        auto lhs = parseUnary();
        if (!lhs) 
            return nullptr;
        
        return parseBinOpRHS(0, std::move(lhs));
    }

    /**
     * @brief 解析加减和乘除两级二元运算。加减、乘除没有各自写成一条产生式，
     *        而是合并到这里，通过运算符优先级来区分两级（见 getTokPrecedence）。
     *        文法：addExpr ::= mulExpr { ('+'|'-') mulExpr }
     *              mulExpr ::= unary { ('*'|'/') unary }
     * @param exprPrec 当前二元运算符的优先级
     * @param lhs 已经解析出的左侧表达式
     * @return 合并后的表达式节点，解析失败时返回 nullptr
     */
    std::unique_ptr<ExprAST> parseBinOpRHS(int exprPrec, std::unique_ptr<ExprAST> lhs) {
        // 如果这是一个二元运算符，查找它的优先级
        while (true) {
            int tokPrec = getTokPrecedence();

            // 如果这个二元运算符的结合优先级不低于当前运算符，就消耗它； 否则说明解析结束。
            if (tokPrec < exprPrec) 
                return lhs;
            // 确定这是一个二元运算符
            int binOp = m_lexer.getCurToken();
            auto loc = m_lexer.getLastLocation();
            m_lexer.consume(Token(binOp));

            // 解析二元运算符后面的操作数。
            auto rhs = parseUnary();
            if (!rhs)
                return nullptr;
            
            // 如果 rhs 后面的运算符与 rhs 的结合优先级高于当前运算符，
            // 则让后面这个运算符先把 rhs 作为它的左侧表达式处理。
            int nextPrec = getTokPrecedence();
            if (tokPrec < nextPrec) {
                rhs = parseBinOpRHS(tokPrec + 1, std::move(rhs));
                if (!rhs)
                    return nullptr;
            }

            // 合并左侧和右侧表达式
            lhs = std::make_unique<BinaryExprAST>(binOp, std::move(lhs), std::move(rhs), std::move(loc));
        }
    }

    /**
     * @brief 解析一元表达式。
     *        文法：unary ::= '-' unary | primary
     * @return 一元运算或基础表达式节点，解析失败时返回 nullptr
     */
    std::unique_ptr<ExprAST> parseUnary() {
        if (m_lexer.getCurToken() != '-')
            return parsePrimary();
        
        auto loc = m_lexer.getLastLocation();
        m_lexer.consume(Token('-'));

        if (auto operand = parseUnary())
            return std::make_unique<UnaryExprAST>('-', std::move(operand), std::move(loc));

        return nullptr;
    }

        /**
     * @brief 解析优先级最高的基础表达式。
     *        文法：primary ::= literal | ID | builtin | '(' expr ')'
     * @return 基础表达式节点，解析失败时返回 nullptr
     */
    std::unique_ptr<ExprAST> parsePrimary() {
        switch (m_lexer.getCurToken())
        {
        case tok_identifier:
            return parseIdentifierExpr();
        case tok_number:
            return parseNumberExpr();
        case '(':
            return parseParenExpr();
        case '[':
            return parseTensorLiteralExpr();

        // 其余情况（包括 ';'、'}'、非法字符）都是本该出现表达式的地方遇到了别的 Token。
        default:
            return parseError<ExprAST>("expression");
        }
    }

    /**
     * @brief 解析标识符：不带括号时是变量引用，带括号时是调用。
     *        其中只有 print 生成专门的内置 print 节点，其余调用（包括 matmul、reduce_sum）
     *        都生成通用调用节点，由后续阶段按函数名区分。
     *        文法：ID | builtin
     *              builtin ::= 'print' '(' expr ')'
     * @return 变量引用或调用表达式节点，解析失败时返回 nullptr
     */
    std::unique_ptr<ExprAST> parseIdentifierExpr() {
        auto loc = m_lexer.getLastLocation();

        std::string name(m_lexer.getId());
        m_lexer.consume(tok_identifier);

        // 简单的变量引用
        if (m_lexer.getCurToken() != '(') 
            return std::make_unique<VariableExprAST>(name, std::move(loc));
        
        // 函数调用
        m_lexer.consume(Token('('));
        std::vector<std::unique_ptr<ExprAST>> args;
        if (m_lexer.getCurToken() != ')') {
            while (true) {
                if (auto arg = parseExpression())
                    args.push_back(std::move(arg));
                else 
                    return nullptr;

                // 遇到 ',' 说明后面还有参数，否则参数列表结束。
                if (m_lexer.getCurToken() != ',')
                    break;
                m_lexer.getNextToken();
            }
        }
        if (m_lexer.getCurToken() != ')')
            return parseError<ExprAST>(")", "to close argument list");
        m_lexer.consume(Token(')'));

        // 可能是对内置函数 print 的调用
        if (name == "print") {
            if (args.size() != 1)
                return parseError<ExprAST>("<single arg>", "as argument to print()");
            return std::make_unique<PrintExprAST>(std::move(args[0]), std::move(loc));
        }
        // 对用户自定义函数的调用
        return std::make_unique<CallExprAST>(name, std::move(args), loc);
    }

    /**
     * @brief 解析带括号的表达式。
     *        文法：'(' expr ')'
     * @return 括号内的表达式，解析失败时返回 nullptr
     */
    std::unique_ptr<ExprAST> parseParenExpr() {
        if (m_lexer.getCurToken() != '(')
            return parseError<ExprAST>("(", "to begin expression with parentheses");
        m_lexer.consume(Token('('));

        auto expr = parseExpression();
        if (m_lexer.getCurToken() != ')')
            return parseError<ExprAST>(")", "to close expression with parentheses");
        m_lexer.consume(Token(')'));
        return expr;
    }

    /**
     * @brief 解析数字字面量。
     *        文法：NUMBER
     * @return 数字字面量节点，解析失败时返回 nullptr
     */
    std::unique_ptr<ExprAST> parseNumberExpr() {
        auto loc = m_lexer.getLastLocation();
        auto result = std::make_unique<NumberExprAST>(m_lexer.getValue(), std::move(loc));
        m_lexer.consume(tok_number);
        return std::move(result);
    }

    /**
     * @brief 解析列表字面量表达式。
     *        文法：literal ::= NUMBER | '[' [ literal {',' literal} ] ']'
     * @return 列表字面量节点，解析失败时返回 nullptr
     */
    std::unique_ptr<ExprAST> parseTensorLiteralExpr() {
        auto loc = m_lexer.getLastLocation();
        m_lexer.consume(Token('['));

        // 保存当前嵌套层级的各个值。
        std::vector<std::unique_ptr<ExprAST>> values;
        // 保存该层级内部的所有嵌套的维度
        std::vector<int64_t> dims;
        do {
            // 这里可以是另一个嵌套列表， 也可以是数字字面量。
            if (m_lexer.getCurToken() == '[') {
                values.push_back(parseTensorLiteralExpr());
                // 嵌套列表解析出错
                if (!values.back())
                    return nullptr;
            } else {
                if (m_lexer.getCurToken() != tok_number)
                    return parseError<ExprAST>("<num> or [" ,"in literal expression");
                values.push_back(parseNumberExpr());
            }

            // 遇到 ']' 表示该列表结束。
            if (m_lexer.getCurToken() == ']') 
                break;
            
            // 各个元素之间用逗号隔开
            if (m_lexer.getCurToken() != ',')
                return parseError<ExprAST>("] or ,", "in literal expression");

            // 消耗 ','
            m_lexer.getNextToken();
        } while (true);

        if (values.empty())
            return parseError<ExprAST>("<something>", "to fill literal expression");
        m_lexer.consume(Token(']'));

        // 现在填充维度。 首先是当前嵌套层级的维度。
        dims.push_back(values.size());

        // 如果存在嵌套列表，则处理所有嵌套列表，并确保各维度一致。
        if (llvm::any_of(values,[](std::unique_ptr<ExprAST> &expr) {
            return llvm::isa<LiteralExprAST>(expr.get());
        })) {
            auto *firstLiteral = llvm::dyn_cast<LiteralExprAST>(values.front().get());
            if (!firstLiteral)
                return parseError<ExprAST>("uniform well-nested dimensions",
                                           "inside literal expression");
            // 把嵌套的维度追加到当前层级
            auto firstDims = firstLiteral->getDims();
            dims.insert(dims.end(), firstDims.begin(), firstDims.end());

            // 检查列表中所有元素的形状是否一致。
            for (auto &expr : values) {
                auto *exprLiteral = llvm::dyn_cast<LiteralExprAST>(expr.get());
                if (!exprLiteral)
                    return parseError<ExprAST>("uniform well-nested dimensions",
                                               "inside literal expression");    
                if (exprLiteral->getDims() != firstDims)
                    return parseError<ExprAST>("uniform well-nested dimensions",
                                               "inside literal expression");                
            }
        }
        return std::make_unique<LiteralExprAST>(std::move(values), std::move(dims), std::move(loc));
    }

    /**
     * @brief 获取下一个待处理 Token 对应的二元运算符优先级。
     *        目前只定义了 '+'、'-'（20）和 '*'、'/'（40），
     * @return 优先级，不是二元运算符时返回 -1
     */
    int getTokPrecedence() {
        if (!isascii(m_lexer.getCurToken()))
            return -1;
        // 1 是最低优先级
        switch (static_cast<char>(m_lexer.getCurToken())) 
        {
        case '-':
            return 20;
        case '+':
            return 20;
        case '*':
            return 40;
        case '/':
            return 40;
        default:
            return -1;
        }
    }
    /**
     * @brief 返回当前 Token 在错误信息中的可读形式：字符、标识符、关键字和数字给出其字面内容，
     *        文件末尾给出 end of file，不可打印的字节给出十六进制转义。
     * @return 当前 Token 的描述
     */
    std::string describeCurToken() {
        Token curToken = m_lexer.getCurToken();
        switch (curToken) {
        case tok_eof:
            return "end of file";
        case tok_def:
            return "'def'";
        case tok_var:
            return "'var'";
        case tok_return:
            return "'return'";
        case tok_identifier:
            return "'" + std::string(m_lexer.getId()) + "'";
        case tok_number:
            return "'" + std::string(m_lexer.getNumStr()) + "'";
        default:
            break;
        }
        std::string desc = "'";
        llvm::raw_string_ostream os(desc);
        if (isascii(curToken) && isprint(curToken))
            os << (char)curToken;
        else
            os << "\\x" << llvm::format("%02X", curToken & 0xFF);
        os << "'";
        return desc;
    }

    /**
     * @brief 报告解析错误的辅助函数，格式为“行:列 expected '期望的 Token' 上下文 but got 实际的 Token”。
     *        行列号取自词法分析器，指向当前（出错的）Token。
     * @param expected 期望的 Token
     * @param context 错误上下文
     * @return 空指针
     */

    template <typename R, typename T, typename U = const char *>
    std::unique_ptr<R> parseError(T &&expected, U &&context = "") {
        const auto &loc = m_lexer.getLastLocation();
        llvm::errs() << loc.m_line << ":" << loc.m_col << " expected '" << expected << "'";
        if (context[0] != '\0')
            llvm::errs() << " " << context;
        llvm::errs() << " but got " << describeCurToken() << "\n";
        return nullptr;
    }

private:

    /**
     * @brief 词法分析器引用
     */
    Lexer  &m_lexer;
};


} // namespace minitriton
#endif // MINITRITON_PARSER_H