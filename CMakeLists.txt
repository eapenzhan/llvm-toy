cmake_minimum_required(VERSION 3.16)
project(llvm-toy CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 编译选项
add_compile_options(-Wall -Wextra -Wpedantic)

# 前端可执行文件（Ch.1 ~ Ch.2，不依赖 LLVM）
add_executable(llvm-toy
  main.cpp AST.cpp
)

target_include_directories(llvm-toy PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# ─── 当你进入 Ch.3（LLVM IR codegen）时，取消下面的注释 ───────────────────
list(APPEND CMAKE_PREFIX_PATH ${CMAKE_CURRENT_SOURCE_DIR}/llvm-install)
find_package(LLVM REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")

include_directories(${LLVM_INCLUDE_DIRS})
add_definitions(${LLVM_DEFINITIONS})

llvm_map_components_to_libnames(llvm_libs
  core orcjit native irreader)

target_link_libraries(llvm-toy PRIVATE ${llvm_libs})
# ─────────────────────────────────────────────────────────────────────────────