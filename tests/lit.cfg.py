# -*- Python -*-
# Mini-Triton 的 lit 配置，负责发现 tests/ 下的 .dsl 文件并解析 RUN 行里的 % 替换。

import os

import lit.formats

from lit.llvm import llvm_config

config.name = "MINI-TRITON"

# RUN 行使用 LLVM 风格的 shell 语法（支持管道和重定向）。
config.test_format = lit.formats.ShTest(not llvm_config.use_lit_shell)

# 只有这些后缀的文件才会被当作测试，其余文件会被忽略。
config.suffixes = [".dsl"]

config.test_source_root = os.path.dirname(__file__)
config.test_exec_root = os.path.join(config.mini_triton_obj_root, "tests")

# 名为 Inputs 的目录存放测试的辅助输入文件，本身不包含测试。
config.excludes = ["Inputs", "CMakeLists.txt"]

llvm_config.with_system_environment(["HOME", "INCLUDE", "LIB", "TMP", "TEMP"])
llvm_config.use_default_substitutions()
llvm_config.with_environment("PATH", config.llvm_tools_dir, append_path=True)

# 这些工具可以直接在 RUN 行里用 %工具名 引用，例如 %FileCheck、%not。
tool_dirs = [config.mini_triton_tools_dir, config.llvm_tools_dir]
tools = ["FileCheck", "not", "count"]
llvm_config.add_tool_substitutions(tools, tool_dirs)

# mini-triton 固定在自己的构建输出目录里，直接写成路径即可。
config.substitutions.append(
    ("%mini-triton", os.path.join(config.mini_triton_tools_dir, "mini-triton"))
)
