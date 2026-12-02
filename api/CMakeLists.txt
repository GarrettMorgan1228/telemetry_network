cmake_minimum_required(VERSION 3.20)
project(api C CXX)
set(CMAKE_CXX_STANDARD 17)

add_executable(api main.cpp sqlite3.c httplib.h json.hpp)

if (WIN32)
    target_compile_definitions(api PRIVATE _WIN32_WINNT=0x0A00)
    target_link_libraries(api PRIVATE ws2_32)
endif()