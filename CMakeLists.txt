cmake_minimum_required(VERSION 3.28)
project(poker)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(poker
        main.cpp)

if (WIN32)
    target_link_libraries(poker ws2_32)
endif ()
