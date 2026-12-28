/**
 * @file main.cpp
 * @brief Mini-Triton 编译器的入口：读取源文件并完成语法分析，然后根据 -emit 选项执行相应动作
 *        （目前支持输出 AST）。
 * @author wwd
 * @date 2026-12-25
 */

#include "ast/AST.h"
#include "ast/Lexer.h"
#include "ast/Parser.h"
#include "ast/SemanticChecker.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/ErrorOr.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/raw_ostream.h"
#include <memory>
#include <string>
#include <system_error>

using namespace minitriton;
namespace cl = llvm::cl;

/**
 * @brief 命令行选项：指定输入的 Mini-Triton 源文件。
 * @detail 默认值为 "-"，表示从标准输入读取。
 */
static cl::opt<std::string> inputFilename(cl::Positional,
                                          cl::desc("<input dsl file>"),
                                          cl::init("-"),
                                          cl::value_desc("filename"));
namespace {
enum Action { None, DumpAST };
} // namespace

/**
 * @brief 命令行选项：指定输出的 AST 类型。
 * @detail 默认值为 None，不输出 AST。
 */
static cl::opt<enum Action>
    emitAction("emit", cl::desc("Select the kind of output desired"),
               cl::values(clEnumValN(DumpAST, "ast", "output the AST dump")));

/**
 * @brief 解析输入文件并生成 Mini-Triton 的模块 AST。
 * @param filename 输入文件名
 * @return 模块的 AST，打开文件失败或解析出错时返回 nullptr
 */
std::unique_ptr<minitriton::ModuleAST> parseInputFile(llvm::StringRef filename) {
	llvm::ErrorOr<std::unique_ptr<llvm::MemoryBuffer>> fileOrErr =
    	llvm::MemoryBuffer::getFileOrSTDIN(filename);
	if (std::error_code ec = fileOrErr.getError()) {
		llvm::errs() << "Could not open input file: " << ec.message() << "\n";
		return nullptr;
  	}
	auto buffer = fileOrErr.get()->getBuffer();
	LexerBuffer lexer(buffer.begin(), buffer.end(), std::string(filename));
	Parser parser(lexer);
	return parser.parseModule();
}

int main(int argc, char **argv) {
	cl::ParseCommandLineOptions(argc, argv, "Mini-Triton compiler\n");

	auto moduleAST = parseInputFile(inputFilename);
	if (!moduleAST)
		return 1;

	switch (emitAction) {
	case Action::DumpAST:
		dump(*moduleAST);
		return 0;
	default:
        // 不指定 -emit 时只做语法分析和语义检查，不进入后续的 MLIR 生成。
        if (!semanticCheck(*moduleAST))
            return 1;
        llvm::errs() << "No action specified (parsing only?), use -emit=<action>\n";
	}

  	return 0;
}
