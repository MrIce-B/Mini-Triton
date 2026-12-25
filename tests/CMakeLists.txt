# Mini-Triton 的测试：采用与 LLVM 相同的 lit + FileCheck 方式，测试文件在 tests/TestCase/ 下。
#
# 在仓库根目录下运行：
#   cmake --build build --target check-mini-triton                  # 编译并跑全部测试
#   cd build && ~/llvm-project/build/bin/llvm-lit -sv tests          # 直接用 lit 跑全部测试
#   cd build && ~/llvm-project/build/bin/llvm-lit -sv tests/TestCase/location.dsl   # 只跑一个测试文件
#
# 新增测试时只需在 tests/TestCase/ 下添加 .dsl 文件（可以放在子目录里），
# lit 会自动递归发现它们，不需要修改任何 CMake 文件。

set(LLVM_TOOLS_DIR ${LLVM_TOOLS_BINARY_DIR})

configure_lit_site_cfg(
    ${CMAKE_CURRENT_SOURCE_DIR}/lit.site.cfg.py.in
    ${CMAKE_CURRENT_BINARY_DIR}/lit.site.cfg.py
    MAIN_CONFIG
    ${CMAKE_CURRENT_SOURCE_DIR}/lit.cfg.py
)

add_lit_testsuite(check-mini-triton "Running the Mini-Triton regression tests"
    ${CMAKE_CURRENT_BINARY_DIR}
    DEPENDS mini-triton
)
