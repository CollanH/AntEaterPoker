cmake_minimum_required(VERSION 3.28)
project(poker)

set(CMAKE_CXX_STANDARD 14)

add_executable(poker_client
        main.cpp
        network.hpp
        network.cpp)
add_executable(poker_server
        server_main.cpp
        network.hpp
        network.cpp
)
