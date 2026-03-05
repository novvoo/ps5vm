cmake_minimum_required(VERSION 3.20)
project(ps5vm LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(ps5vm STATIC
  src/ps5vm/pal/vfs.cpp
  src/ps5vm/mem/address_space.cpp
  src/ps5vm/loader/format_a.cpp
  src/ps5vm/cpu/interpreter.cpp
  src/ps5vm/kernel/kernel.cpp
  src/ps5vm/vm/vm.cpp
  src/ps5vm/vm/runner.cpp
  src/ps5vm/tools/assembler.cpp
)
target_include_directories(ps5vm PUBLIC src)
target_compile_definitions(ps5vm PRIVATE NOMINMAX)

add_executable(ps5vm-cli
  src/ps5vm-cli/main.cpp
)
target_link_libraries(ps5vm-cli PRIVATE ps5vm)

add_executable(ps5vm-asm
  src/ps5vm-asm/main.cpp
)
target_link_libraries(ps5vm-asm PRIVATE ps5vm)
