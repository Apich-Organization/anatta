cmake_minimum_required(VERSION 3.28...4.0)
project(anatta_algebraic_pass VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(LLVM 22.1 REQUIRED CONFIG)

message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")

list(APPEND CMAKE_MODULE_PATH "${LLVM_DIR}")
include(AddLLVM)

add_definitions(${LLVM_DEFINITIONS})
include_directories(SYSTEM ${LLVM_INCLUDE_DIRS})
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

set(LLVM_LINK_COMPONENTS
  Core
  Support
  Passes
  Analysis
  TransformUtils
  ScalarOpts
  Target
)

add_library(AnattaAlgebraicPass SHARED
  src/AlgebraicAnalysis.cpp
  src/AlgebraicPass.cpp
  src/AtomicWormhole.cpp
  src/FixedPointLoop.cpp
  src/PassRegistration.cpp
)

target_compile_options(AnattaAlgebraicPass PRIVATE
  -Wall -Wextra -fno-rtti -fno-exceptions
)

# LLVM 22 uses plugin mechanism
set_target_properties(AnattaAlgebraicPass PROPERTIES
  PREFIX ""
  OUTPUT_NAME "AnattaAlgebraicPass"
)
