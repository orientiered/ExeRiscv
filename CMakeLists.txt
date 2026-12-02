cmake_minimum_required(VERSION 3.26)
project(ExeRiscV
  LANGUAGES CXX
  VERSION 0.1
)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# normal variables have higher priority than options
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)

# add_subdirectory(lib_deps)
# add_subdirectory(src)

set(EXEC_NAME interp)

option(ENABLE_ASAN "Enable Address Sanitizer" OFF)

option(INCLUDE_DEBUG_SYMBOLS "Include debug symbols" OFF)

if (INCLUDE_DEBUG_SYMBOLS)
  add_compile_options("-g2")
endif()

if(ENABLE_ASAN AND NOT WIN32)
  set(SAN_FLAGS "-fsanitize=address,undefined")
  add_compile_options(${SAN_FLAGS} -fno-omit-frame-pointer)
  add_link_options(${SAN_FLAGS})
endif()


file(GLOB_RECURSE PROJ_SRC src/*.cpp)
message("Project sources: ${PROJ_SRC}")

add_executable(${EXEC_NAME} ${PROJ_SRC})

# ============ SoftFloat ============
set(SOFTFLOAT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/softfloat)
set(SOFTFLOAT_SOURCE_DIR ${SOFTFLOAT_DIR}/source)
set(SOFTFLOAT_BUILD_DIR ${CMAKE_CURRENT_BINARY_DIR}/softfloat)
set(SOFTFLOAT_LIB ${SOFTFLOAT_BUILD_DIR}/softfloat.a)

if(NOT EXISTS ${SOFTFLOAT_DIR}/build/Linux-x86_64-GCC/Makefile)
  message(FATAL_ERROR
    "SoftFloat submodule is missing. Run: git submodule update --init --recursive")
endif()

find_program(SOFTFLOAT_MAKE NAMES gmake make)
if(NOT SOFTFLOAT_MAKE)
  message(FATAL_ERROR "make is required to build SoftFloat")
endif()

file(MAKE_DIRECTORY ${SOFTFLOAT_BUILD_DIR})
configure_file(
  ${SOFTFLOAT_DIR}/build/Linux-x86_64-GCC/Makefile
  ${SOFTFLOAT_BUILD_DIR}/Makefile
  COPYONLY)
configure_file(
  ${SOFTFLOAT_DIR}/build/Linux-x86_64-GCC/platform.h
  ${SOFTFLOAT_BUILD_DIR}/platform.h
  COPYONLY)

file(GLOB_RECURSE SOFTFLOAT_SOURCES CONFIGURE_DEPENDS
  ${SOFTFLOAT_SOURCE_DIR}/*.c
  ${SOFTFLOAT_SOURCE_DIR}/*.h)

add_custom_command(
  OUTPUT ${SOFTFLOAT_LIB}
  COMMAND ${SOFTFLOAT_MAKE} -C ${SOFTFLOAT_BUILD_DIR}
          SOURCE_DIR=${SOFTFLOAT_SOURCE_DIR}
          SPECIALIZE_TYPE=RISCV
  DEPENDS
    ${SOFTFLOAT_BUILD_DIR}/Makefile
    ${SOFTFLOAT_BUILD_DIR}/platform.h
    ${SOFTFLOAT_SOURCES}
  COMMENT "Building SoftFloat (RISC-V specialization)"
  VERBATIM)

add_custom_target(softfloat_build DEPENDS ${SOFTFLOAT_LIB})
add_dependencies(${EXEC_NAME} softfloat_build)

target_include_directories(${EXEC_NAME} PRIVATE ${SOFTFLOAT_SOURCE_DIR}/include)
target_link_libraries(${EXEC_NAME} PRIVATE ${SOFTFLOAT_LIB})
