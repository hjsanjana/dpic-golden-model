cmake_minimum_required(VERSION 3.16)
project(rvgm LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_options(-Wall -Wextra -Werror)

# Core model library (no simulator dependency)
add_library(rvgm STATIC src/rv32i_model.cc src/disasm.cc src/elf_loader.cc)
target_include_directories(rvgm PUBLIC include)
set_target_properties(rvgm PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Shared object for simulators that load DPI libraries at runtime
# (VCS: -sv_lib, Questa: -sv_lib, Xcelium: -sv_lib). Verilator links the
# sources directly instead, see the riscv-pipeline-uvm Makefile.
add_library(rvgm_dpi SHARED dpi/rvgm_dpi.cc)
target_link_libraries(rvgm_dpi PRIVATE rvgm)

add_executable(rvgm-run tools/rvgm_run.cc)
target_link_libraries(rvgm-run PRIVATE rvgm)

option(RVGM_BUILD_TESTS "Build unit tests" ON)
if(RVGM_BUILD_TESTS)
  enable_testing()
  find_package(GTest REQUIRED)
  add_executable(rvgm_tests tests/test_model.cc)
  target_link_libraries(rvgm_tests PRIVATE rvgm GTest::gtest_main)
  include(GoogleTest)
  gtest_discover_tests(rvgm_tests)
endif()
