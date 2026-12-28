/**
 * @file SemanticChecker.h
 * @brief 语义检查：在 AST → MLIR 之前构建符号表并完成形状检查，
 *        拦截未定义变量、重复定义、形状不匹配、builtin 参数个数等前端错误。
 * @author wwd
 * @date 2026-12-26
 */

#ifndef MINITRITON_SEMANTICCHECKER_H
#define MINITRITON_SEMANTICCHECKER_H

#include "AST.h"

#include "llvm/ADT/Twine.h"
#include "llvm/ADT/TypeSwitch.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/raw_ostream.h"

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace minitriton {


/**
 * @class SemanticChecker
 * @brief Mini-Triton 的语义检查器。它遍历 Parser 生成的 AST，一边维护符号表，
 *        一边自底向上推断每个表达式的形状（类型），在推断的过程中报告语义错误。
 *
 * 类型用 VarType（形状）表示，每个表达式的检查结果 TypeResult 有四种情况：
 *   - nullopt            ：已经报过错，父节点不必重复报告
 *   - 形状为空            ：标量，例如 2.
 *   - 形状为 {-1}         ：形状未知（参数或变量省略了形状标注，且无法推断）
 *   - 其他形状            ：已知的形状，例如 {2, 3}
 * 未知形状参与运算的结果仍是未知，遇到未知形状时跳过形状检查。
 */    
class SemanticChecker {

public:
    bool checkModule(ModuleAST &module) {
        // 第一遍：登记所有函数原型。 这样函数无论定义顺序如何，都能被其他函数调用。
        for (auto &function : module) {
            auto *proto = function.getProto();
            if (m_functions.count(proto->getName().str())) {
                emitError(proto->getLocation(),
                            llvm::Twine("refefinition of function '") + proto->getName() + "'");
                continue;
            }
            m_functions[proto->getName().str()] = FuncInfo{proto->getArgs().size()};
        }

        // 第二遍：逐个检查函数体，并推断函数的返回类型
        for (auto &function : module) {
            auto it = m_functions.find(function.getProto()->getName().str());
            // 同名的多个函数只是检查一个
            if (it != m_functions.end())
                checkFunction(function, it->second);
        }
        return m_numErrors == 0;
    }


private:

    /**
     * @brief 单个表达式的检查结果，即它的形状。 nullopt 表示已经报错。
     */
    using TypeResult = std::optional<VarType>;

    /**
     * @brief 一个作用域：变量名到形状的映射。
     */
    using Scope = std::map<std::string, VarType>;

    struct FuncInfo
    {
        /**
         * @brief 形参个数
         */
        size_t m_numParams;

        /**
         * @brief 函数体是否已经检查过。 先调用、后定义的函数在调用点还没有算出返回类型。
         */
        bool m_bodyChecked = false;

        /**
         * @brief 推断出的返回类型； 函数体未检查、或函数没有返回值时为空。
         */
        TypeResult m_returnType = std::nullopt;
    };
    
private:
    /**
     * @brief 检查一个函数：新建作用域，登记参数，然后逐条检查函数体。
     * @param function 要检查的函数
     * @param info 这个函数在函数表中的记录，返回类型写回这里
     */
    void checkFunction(FunctionAST &function, FuncInfo &info) {
        auto *proto = function.getProto();

        // 进入函数体： 新建作用域，参数和局部变量都在这个作用域内。
        m_scopes.emplace_back();
        for (const auto &param : proto->getArgs()) {
            // 省略了形状标注的参数类型未知。
            VarType type = param.m_type.m_shape.empty() ? makeUnknown() : param.m_type;
            // 在当前作用域登记一个参数，并且判断是否登记成功
            if (!m_scopes.back().emplace(param.m_name, std::move(type)).second) 
                emitError(proto->getLocation(), llvm::Twine("redefinition of '") + param.m_name + "'");
        }

        // 返回类型取第一个带返回值的 return 的类型
        for (auto &stmt : *function.getBody()) {
            TypeResult type = check(stmt.get());
            auto *retStmt = llvm::dyn_cast<ReturnExprAST>(stmt.get());
            if (retStmt && retStmt->getRetVal() && !info.m_returnType.has_value())
                info.m_returnType = std::move(type);
        }

        // 离开函数体，弹出作用域
        m_scopes.pop_back();
        info.m_bodyChecked = true;
    }

    /**
     * @brief 把通用的表达式节点分派给对应子类的检查函数。
     * @param expr 表达式节点
     * @return 表达式的形状
     */
    TypeResult check(ExprAST *expr) {
        // 和 ASTDumper 不同，这里的每个分支都有返回值，所以要显式指定结果的类型。
        return llvm::TypeSwitch<ExprAST *, TypeResult>(expr)
            .Case<BinaryExprAST, CallExprAST, LiteralExprAST, NumberExprAST, 
                    PrintExprAST, ReturnExprAST, UnaryExprAST, VarDeclExprAST,
                    VariableExprAST>([&](auto *node) {return this->check(node); })
            .Default([](ExprAST *) {return TypeResult(std::nullopt); });
    }

    /**
     * @brief 检查变量声明：先推断初始化表达式的形状，再处理形状标注，最后登记变量。
     * @param node 变量声明节点
     * @return 变量的形状
     */
    TypeResult check(VarDeclExprAST *node) {
        // 先检查初始化表达式，再登记变量：这样 var a = a； 会报 a 未定义。
        TypeResult initType = check(node->getInitVal());

        // 省略形状标注时 m_shape 为空。
        const VarType &declared = node->getType();
        bool hasAnnotation = !declared.m_shape.empty();

        // 有标注、且初始化表达式的形状已知时，两者必须一致。
        // var a<2,3> = [[1,2],[3,4]];  初始化表达式的形状{2,2} 登记变量类型{2，3} 不匹配报错
        if (initType && hasAnnotation && !isUnknown(*initType) && 
            initType->m_shape != declared.m_shape) 
            emitError(node->getLocation(),
                      llvm::Twine("declared shape ") + shapeToString(declared) + " but got " +
                          shapeToString(*initType));            

        // 变量的形状： 没有标注时，取初始化表达式的形状，否则采用标注。
        VarType varType;
        if (!hasAnnotation)
            varType = initType ? *initType : makeUnknown();
        else 
            varType = declared;
        
        // 同一作用域内变量只能声明一次。
        if (!m_scopes.back().emplace(node->getName().str(),varType).second)
             emitError(node->getLocation(), llvm::Twine("redefinition of '") + node->getName() + "'");

        return varType;
    }

    /**
     * @brief 检查变量引用：在作用域栈中从内向外查找变量。
     * @param node 变量引用节点
     * @return 变量的形状
     */

    TypeResult check(VariableExprAST *node) {
        for (auto scope = m_scopes.rbegin(); scope != m_scopes.rend(); ++scope) {
            auto it = scope->find(node->getName());
            if (it != scope->end()) 
                return it->second;
        }
        emitError(node->getLocation(),
                  llvm::Twine("use of undeclared identifier '") + node->getName() + "'");
        return std::nullopt;        
    }

    /**
     * @brief 检查数字字面量：数字是标量。
     * @param node 数字字面量节点
     * @return 标量类型
     */
    TypeResult check(NumberExprAST *node) { return VarType{}; }

    /**
     * @brief 检查张量字面量：形状在解析阶段已经算好，直接使用。
     * @param node 张量字面量节点
     * @return 字面量的形状
     */
    TypeResult check(LiteralExprAST *node) {
        return VarType{std::vector<int64_t>(node->getDims().begin(), node->getDims().end())};
    }    

    /**
     * @brief 检查一元运算：结果的形状和操作数相同。
     * @param node 一元运算节点
     * @return 操作数的形状
     */
    TypeResult check(UnaryExprAST *node) { return check(node->getOperand()); }  
    
    /**
     * @brief 检查二元运算（+ - * /）：逐元素运算，要求两侧形状相同。
     *        标量广播暂时不支持，标量和张量运算同样报形状不匹配。
     * @param node 二元运算节点
     * @return 运算结果的形状
     */
    TypeResult check(BinaryExprAST *node) {
        TypeResult lhs = check(node->getLHS());
        TypeResult rhs = check(node->getRHS());
        if (!lhs || !rhs)
            return std::nullopt;
        
        // 任一形状未知时不做检查，结果取已知的那一侧。
        if (isUnknown(*lhs) || isUnknown(*rhs))
            return isUnknown(*lhs) ? *rhs : *lhs;

        if (lhs->m_shape != rhs->m_shape) {
            emitError(node->getLocation(),
                      llvm::Twine("shape mismatch: ") + shapeToString(*lhs) + " vs " +
                          shapeToString(*rhs));      
            return std::nullopt;      
        }
        return *lhs;
    }
    
    /**
     * @brief 检查 return 语句：返回值的形状就是语句的类型，没有返回值时为 nullopt。
     * @param node return 语句节点
     * @return 返回值的形状
     */     
    TypeResult check(ReturnExprAST *node) {
        if (auto retVal = node->getRetVal()) 
            return check(*retVal);
        return std::nullopt;
    }  

    /**
     * @brief 检查 print 语句：只检查它的参数，print 本身没有类型。
     * @param node print 语句节点
     * @return nullopt
     */
    TypeResult check(PrintExprAST *node) {
        check(node->getArg());
        return std::nullopt;
    }
    /**
     * @brief 检查函数调用：matmul、reduce_sum 是内置函数，其余按用户自定义函数处理。
     * @param node 函数调用节点
     * @return 调用结果的形状
     */
    TypeResult check(CallExprAST *node) {
        llvm::StringRef callee = node->getCallee();
        if (callee == "matmul")
            return checkMatmul(node);
        if (callee == "reduce_sum")
            return checkReduceSum(node);
        return checkUserCall(node);
    }

    /**
     * @brief 检查 matmul(a, b)：恰好两个参数，两者都是二维张量，内维相等。
     *        (m, k) * (k, n) 的结果是 (m, n)。
     * @param node matmul 调用节点
     * @return 结果的形状
     */
    TypeResult checkMatmul(CallExprAST *node) {
        if (!checkArgCount(node, 2, node->getCallee().str()))
            return std::nullopt;
        
        TypeResult lhs = check(node->getArgs()[0].get());
        TypeResult rhs = check(node->getArgs()[1].get());
        if (!lhs || !rhs) 
            return std::nullopt;
        
        for (const VarType *operand : {&*lhs, &*rhs}) {
            if (isUnknown(*operand))
                continue;
            if (operand->m_shape.size() != 2) {
                emitError(node->getLocation(),
                          llvm::Twine("matmul expects 2D tensors, got ") + rankToString(*operand));
                return std::nullopt;                
            }
        }

        // 任一侧形状未知时算不出结果形状，结果按未知处理。
        if (isUnknown(*lhs) || isUnknown(*rhs)) 
            return makeUnknown();
        
        // 判断内维是否相等
        if (lhs->m_shape[1] != rhs->m_shape[0]) {
            emitError(node->getLocation(),
                      llvm::Twine("matmul inner dim mismatch: ") + llvm::Twine(lhs->m_shape[1]) +
                          " vs " + llvm::Twine(rhs->m_shape[0]));            
            return std::nullopt;
        }
        return VarType{{lhs->m_shape[0], rhs->m_shape[1]}};
    }

    /**
     * @brief 检查 reduce_sum(x)：恰好一个参数。没有轴参数，整体归约成标量。
     * @param node reduce_sum 调用节点
     * @return 标量类型
     */
    TypeResult checkReduceSum(CallExprAST *node) {
        if (!checkArgCount(node, 1, node->getCallee().str()))
            return  std::nullopt;
        if (!check(node->getArgs()[0].get()))
            return std::nullopt;
        return VarType{};
    }    

    /**
     * @brief 检查用户自定义函数的调用：函数必须已定义，实参个数必须和形参一致。
     * @param node 函数调用节点
     * @return 函数返回值的形状
     */
    TypeResult checkUserCall(CallExprAST *node) {
        llvm::StringRef callee = node->getCallee();
        auto it =m_functions.find(callee.str());
        if (it ==m_functions.end()) {
            emitError(node->getLocation(), llvm::Twine("call to undefined function '") + callee + "'");
            return checkArgsOnly(node);            
        }

        if (!checkArgCount(node, it->second.m_numParams, "function '" + callee.str() + "'"))
            return checkArgsOnly(node);
        
        for (auto &arg : node->getArgs())
            if (!check(arg.get()))
                return std::nullopt;
        
        // 被调用的函数排在当前函数之后时，它的返回类型还没有算出，结果按未知处理。
        const FuncInfo &info = it->second;
        if (!info.m_bodyChecked || !info.m_returnType)
            return makeUnknown();
        return info.m_returnType;
    }    
    /**
     * @brief 检查调用的实参个数，个数不符时报错。
     * @param node 函数调用节点
     * @param expected 形参个数
     * @param subject 报错信息中“谁”要求这些参数，例如 "matmul" 或 "function 'foo'"
     * @return 实参个数是否正确
     */
    bool checkArgCount(CallExprAST *node, size_t expected, const std::string &subject) {
        size_t got = node->getArgs().size();
        if (got == expected)
            return true;
        emitError(node->getLocation(),
                llvm::Twine(subject) + " expects " + llvm::Twine(expected) + 
                (expected == 1 ? " arg, got " : " args, got ") + llvm::Twine(got));
        return false;
    }

    /**
     * @brief 只检查调用中的各个实参，不关心调用结果，用于实参个数不符的情况。
     * @param node 函数调用节点
     * @return nullopt
     */
    TypeResult checkArgsOnly(CallExprAST *node) {
        for (auto &arg : node->getArgs())
            check(arg.get());
        return std::nullopt;
    }    
    /**
     * @brief 报告语义错误，格式为“行:列 error: 消息”，行列号取自出错节点。
     * @param loc 出错节点的位置
     * @param msg 错误消息
     */
    void emitError(const Location &loc, const llvm::Twine &msg) {
        llvm::errs() << loc.m_line << ":" << loc.m_col << " error: " << msg << "\n";
        ++m_numErrors;
    }

    /**
     * @brief 构造未知形状，用 {-1} 表示。
     * @return 未知形状
     */
    static VarType makeUnknown() {return VarType{{-1}}; }

    /**
     * @brief 判断类型是否为未知形状。
     * @param type 类型
     * @return 是否未知
     */
    static bool isUnknown(const VarType &type) {
        return type.m_shape.size() == 1 && type.m_shape[0] == -1;
    }
    /**
     * @brief 把形状转换成错误信息中的可读形式：标量为 scalar，未知为 ?，其余如 2x3。
     * @param type 类型
     * @return 形状的字符串
     */
    static std::string shapeToString(const VarType &type) {
        if (isUnknown(type))
            return "?";
        if (type.m_shape.empty())
            return "scalar";
        std::string result;
        for (size_t i = 0; i < type.m_shape.size(); ++i) {
            if (i > 0)
                result += 'x';
            result += std::to_string(type.m_shape[i]);
        }
        return result;
    }
    /**
     * @brief 把类型的维数转换成错误信息中的可读形式，例如 1D、2D；标量为 a scalar。
     * @param type 类型
     * @return 维数的字符串
     */
    static std::string rankToString(const VarType &type) {
        if (type.m_shape.empty())
            return "a scalar";
        return std::to_string(type.m_shape.size()) + "D";
    }    

private:

    /**
     * @brief 函数表，函数名到函数信息的映射。
     */
    std::map<std::string, FuncInfo> m_functions;
    
    /**
     * @brief 作用域栈，栈顶是当前函数的作用域。
     */
    std::vector<Scope> m_scopes;

    /**
     * @brief 已经报告的错误数量。
     */
    int m_numErrors = 0;

};

/**
 * @brief 检查模块的语义。
 * @details 为什么使用内联，因为这个文件只有头文件，没有对应的`.cpp` 。非内联函数的定义如果出现在头文件里，一旦被两个`.cpp` 包含，链接时就会出现重复定义。`inline` 允许多个编译单元各保留一份定义，链接器会把它们合并，所以可以放心地放在头文件里。
 * @param module 模块的 AST
 * @return 没有语义错误时返回 true
 */
inline bool semanticCheck(ModuleAST &module) { return SemanticChecker().checkModule(module); }

} // namespace minitriton
#endif // MINITRITON_SEMANTICCHECKER_H