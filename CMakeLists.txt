cmake_minimum_required(VERSION 3.20.0)
project(MiniTriton LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17 CACHE STRING "C++ standard to conform to")
# macOS 上处理动态库 install name 的选项
set(CMAKE_BUILD_WITH_INSTALL_NAME_DIR ON)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  find_package(MLIR REQUIRED CONFIG)

  message(STATUS "Using MLIRConfig.cmake in: ${MLIR_DIR}")
  message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")

  set(LLVM_RUNTIME_OUTPUT_INTDIR ${CMAKE_BINARY_DIR}/bin)
  set(LLVM_LIBRARY_OUTPUT_INTDIR ${CMAKE_BINARY_DIR}/lib)
  set(MLIR_BINARY_DIR ${CMAKE_BINARY_DIR})

  list(APPEND CMAKE_MODULE_PATH "${MLIR_CMAKE_DIR}")
  list(APPEND CMAKE_MODULE_PATH "${LLVM_CMAKE_DIR}")

  include(TableGen)
  include(AddLLVM)
  include(AddMLIR)
  include(HandleLLVMOptions)
else()
  # Build via external projects mechanism
  set(MLIR_MAIN_SRC_DIR ${LLVM_MAIN_SRC_DIR}/../mlir)
  set(MLIR_INCLUDE_DIR ${MLIR_MAIN_SRC_DIR}/include)
  set(MLIR_GENERATED_INCLUDE_DIR ${LLVM_BINARY_DIR}/tools/mlir/include)
  set(MLIR_INCLUDE_DIRS "${MLIR_INCLUDE_DIR};${MLIR_GENERATED_INCLUDE_DIR}")
endif()


include_directories(SYSTEM ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
include_directories(${PROJECT_SOURCE_DIR}/src)
link_directories(${LLVM_BUILD_LIBRARY_DIR})
add_definitions(${LLVM_DEFINITIONS})

# 可执行文件统一输出到 build/bin，与 LLVM 的目录结构保持一致（lit 配置从这里查找 mini-triton）。
# set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# 使用 add_llvm_executable 而不是 add_executable：
# 它会调用 llvm_update_compile_flags 给这个目标加上 -fno-rtti、-fno-exceptions，
# 与 LLVM 库本身的编译选项保持一致。
add_llvm_executable(mini-triton
    src/ast/AST.cpp
    src/main.cpp
)

# 之后用到哪些方言就链接哪些，按需追加
target_link_libraries(mini-triton PRIVATE MLIRIR MLIRSupport LLVMSupport)

# 测试统一放在 tests/ 目录下，由 tests/CMakeLists.txt 注册。
enable_testing()
add_subdirectory(tests)
