cmake_minimum_required(VERSION 3.21)
project(AllGarages99 C CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "x64 only")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")

set(MINHOOK_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/minhook)
add_library(minhook STATIC
    ${MINHOOK_DIR}/src/buffer.c
    ${MINHOOK_DIR}/src/hook.c
    ${MINHOOK_DIR}/src/trampoline.c
    ${MINHOOK_DIR}/src/hde/hde64.c)
target_include_directories(minhook PUBLIC ${MINHOOK_DIR}/include)

add_library(AllGarages99 SHARED allgarages.cpp)
target_include_directories(AllGarages99 PRIVATE ${MINHOOK_DIR}/include)
target_link_libraries(AllGarages99 PRIVATE minhook)
set_target_properties(AllGarages99 PROPERTIES SUFFIX ".asi" PREFIX "")
target_compile_options(AllGarages99 PRIVATE /W3 /utf-8 /bigobj)
