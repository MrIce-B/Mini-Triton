/**
 * @file Lexer.h
 * @brief Mini-Triton 语言的词法分析器头文件
 * @author wwd
 * @date 2026-12-24
 */

#ifndef MINITRITON_LEXER_H
#define MINITRITON_LEXER_H

#include "llvm/ADT/StringRef.h"

#include <cassert>
#include <cctype>
#include <cstdlib>
#include <memory>
#include <string>

/**
 * @namespace minitriton
 * @brief Mini-Triton 项目的命名空间
 */
namespace minitriton {

/**
 * @struct Location
 * @brief 表示代码中一个位置的结构体
 */
struct Location {

    /**
     * @brief 文件名的共享指针
     */
    std::shared_ptr<std::string> m_file; 
    
    /**
     * @brief 行号
     */
    int m_line;     

    /**
     * @brief 列号
     */
    int m_col;                           
};

/**
 * @enum Token
 * @brief 词法分析器返回的 Token 类型枚举。 
 *        这里特殊字符直接以 ASCII 码作为枚举值。所以后续 '{' 等可以直接使用。
 */
enum Token : int {
    tok_semicolon = ';',
    tok_parenthese_open = '(',
    tok_parenthese_close = ')',
    tok_bracket_open = '{',
    tok_bracket_close = '}',
    tok_sbracket_open = '[',
    tok_sbracket_close = ']',

    tok_eof = -1,

    // commands
    tok_return = -2,
    tok_var = -3,
    tok_def = -4,

    // primary
    tok_identifier = -5,
    tok_number = -6,
};

/**
 * @class Lexer
 * @brief 词法分析器抽象基类，提供解析器所需的全部功能。它每次从流中读取一个 Token，
 *        并记录在文件中的位置以便调试。
 *        它依赖派生类实现 `readNextLine()` 方法，派生类可以从标准输入或内存映射文件中读取下一行。
 */
class Lexer {
public:
    /**
     * @brief 构造函数
     * @param filename 文件名
     */
    Lexer(std::string filename) : 
        m_lastLocation({std::make_shared<std::string>(std::move(filename)), 0, 0}) {}

    /**
     * @brief 虚析构函数。只要这个类 设计成可以被继承、并且允许通过基类指针 delete 子类实例，就需要虚析构。
     */
    virtual ~Lexer() = default;

    /**
     * @brief 查看当前流中的 Token
     * @return 当前 Token
     */
    Token getCurToken() { return m_curTok; }


    /**
     * @brief 获取下一个 Token
     * @return 下一个 Token
     */
    Token getNextToken() { return m_curTok = getTok(); }

    /**
     * @brief 消费当前 Token
     * @param tok 要消费的 Token
     */
    void consume(Token tok) {
        assert(tok == m_curTok && "consume Token mismatch expectation");
        getNextToken();
    }

    /**
     * @brief 获取当前标识符（前提：getCurToken() == tok_identifier）
     * @return 当前标识符
     */
    llvm::StringRef getId() {
        assert(m_curTok == tok_identifier);
        return m_identifierStr;
    }

    /**
     * @brief 获取当前数字（前提：getCurToken() == tok_number）
     * @return 当前数字
     */
    double getValue() {
        assert(m_curTok == tok_number);
        return m_numVal;
    }

    /**
     * @brief 获取当前数字的原始文本（前提：getCurToken() == tok_number），用于错误信息
     * @return 当前数字的原始文本
     */
    llvm::StringRef getNumStr() {
        assert(m_curTok == tok_number);
        return m_numStr;
    }

    /**
     * @brief 获取当前 Token 的位置
     * @return 当前 Token 的位置
     */
    Location getLastLocation() { return m_lastLocation; }

    /**
     * @brief 获取当前行号
     * @return 当前行号
     */
    int getLine() { return m_curLineNum; }

    /**
     * @brief 获取当前列号
     * @return 当前列号
     */
    int getCol() { return m_curCol; }

private: 

    /**
     * @brief 委托派生类获取下一行。返回空字符串表示文件结束（EOF）。每行都应以 "\n" 结尾。
     * @return 输入流中的下一行，文件结束时返回空字符串
     */ 
    virtual llvm::StringRef readNextLine() = 0;

    /**
     * @brief 从流中返回下一个字符。它管理当前行的缓冲区，并在需要时向派生类请求下一行缓冲区。
     * @return 下一个字符，文件结束时返回 EOF
     */
    int getNextChar() {
        // 当前行缓冲区不应为空，除非已经到达文件末尾。
        if (m_curLineBuffer.empty()) {
            // 文件结束：列号停在行首时按第 1 列计，避免报告出不存在的第 0 列。
            if (m_curCol < 1)
                m_curCol = 1;
            return EOF;
        }
        ++m_curCol;
        auto nextchar = m_curLineBuffer.front();
        m_curLineBuffer = m_curLineBuffer.drop_front();
        if (m_curLineBuffer.empty())
            m_curLineBuffer = readNextLine();
        if (nextchar == '\n') {
            ++m_curLineNum;
            m_curCol = 0;
        }
        return nextchar;
    }

    /**
     * @brief 从标准输入中返回下一个 Token。
     * @return 下一个 Token
     */
    Token getTok() {
        // 跳过所有空白字符
        while (isspace(m_lastChar))
            m_lastChar = Token(getNextChar());

        // 在读取 Token 的字符之前保存当前位置。
        m_lastLocation.m_line = m_curLineNum;
        m_lastLocation.m_col = m_curCol;

        // 标识符：[a-z A-Z][a-zA-Z0-9_]*
        if (isalpha(m_lastChar)) {
            // 初始化标识符字符串：存入已经预读到的首字符
            m_identifierStr = (char)m_lastChar;
            // 持续读取后续字符：
            // 如果是字母、数字或者下划线，属于标识符的合法组成部分，追加到标识符
            // 一旦读到其他字符，退出循环，该字符保留，供后续 token 解析使用
            while (isalnum(m_lastChar = Token(getNextChar())) || m_lastChar == '_')
                m_identifierStr += (char)m_lastChar;

            if (m_identifierStr == "return")
                return tok_return;
            
            if (m_identifierStr == "def") 
                return tok_def;
            
            if (m_identifierStr == "var")
                return tok_var;

            return tok_identifier;
        }

        // 数字： [0-9.] +  
        if (isdigit(m_lastChar) || m_lastChar == '.') {
            std::string numStr;
            bool hasDot = false;
            do {
                if (m_lastChar == '.') {
                    if (hasDot) {
                        // 如果已经有一个小数点，再次遇到小数点，说明数字格式错误
                        // 这里可以选择抛出异常或者返回错误 Token，这里简单处理为忽略后续的小数点
                        break;
                    }
                    hasDot = true;
                }
                numStr += (char)m_lastChar;
                m_lastChar = Token(getNextChar());
            } while (isdigit(m_lastChar) || m_lastChar == '.');

            m_numVal = strtod(numStr.c_str(), nullptr);
            m_numStr = std::move(numStr);
            return tok_number;
        }

        // 注释：# 开头的行，忽略整行
        if (m_lastChar == '#') {
            // 注释直到行尾。
            do {
                m_lastChar = Token(getNextChar());
            } while (m_lastChar != EOF && m_lastChar != '\n');

            // 递归调用 getTok() 获取下一个 Token
            if (m_lastChar != EOF)
                return getTok();
        }

        // 检查是否到达文件末尾
        if (m_lastChar == EOF)
            return tok_eof;

        // 否则，直接将该字符的 ASCII 值作为 Token 返回, 并预读下一个字符。
        Token thisChar = m_lastChar;
        m_lastChar = Token(getNextChar());
        return thisChar;
    }


private:

    Token m_curTok = tok_eof;
    /**
     * @brief 当前读取的 Token
     */
    Location m_lastLocation; 

    /**
     * @brief 如果当前 Token 是标识符，则该字符串包含其值
     */
    std::string m_identifierStr;

    /**
     * @brief 如果当前 Token 是数字，则该值包含其值
     */
    double m_numVal = 0;

    /**
     * @brief 如果当前 Token 是数字，则保存它在源码中的原始文本
     */
    std::string m_numStr;

    /**
     * @brief getNextChar() 返回的最后一个值。需要保留它，因为总是要向前多读一个字符才能判断
     *        Token 何时结束，而读取之后无法把它放回流中。
     */
    Token m_lastChar = Token(' ');

    /**
     * @brief 当前输入流中的行号
     */
    int m_curLineNum = 0;

    /**
     * @brief 当前输入流中的列号
     */
    int m_curCol = 0;

    /**
     * @brief 派生类在调用 `readNextLine()` 时提供的缓冲区
     */
    llvm::StringRef m_curLineBuffer = "\n";
};

class LexerBuffer final : public Lexer {

public:
    /**
     * @brief 构造函数
     * @param begin 缓冲区的起始指针
     * @param end 缓冲区的结束指针
     * @param filename 文件名
     */
    LexerBuffer(const char *begin, const char *end, std::string filename)
        : Lexer(std::move(filename)), m_current(begin), m_end(end) {}

private:

    /**
     * @brief 每次向词法分析器提供一行，到达缓冲区末尾时返回空字符串。
     * @return 缓冲区中的下一行，到达末尾时返回空字符串
     */
    llvm::StringRef readNextLine() override {
        auto *begin = m_current;
        while (m_current != m_end && *m_current != '\n') 
            ++m_current;
        if (m_current != m_end && *m_current) 
            ++m_current; 
        
        llvm::StringRef result(begin, m_current - begin);
        return result;  
    }

private:
    /**
     * @brief 指向当前字符的指针
     */
    const char *m_current;

    /**
     * @brief 指向缓冲区末尾的指针
     */
    const char *m_end;
};
} // namespace minitriton

#endif // MINITRITON_LEXER_H