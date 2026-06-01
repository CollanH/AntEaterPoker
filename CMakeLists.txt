cmake_minimum_required(VERSION 3.20)
project(poker)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK3 REQUIRED gtk+-3.0)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

add_compile_options(
        -Wall
        -Wno-deprecated-declarations
        -Wno-parentheses
)

add_executable(poker_server
        poker_server.cpp
        network.cpp
        game.cpp
        deck.cpp
        gui_server.cpp
        bot.cpp
)

add_executable(poker_client
        poker_client.cpp
        network.cpp
        game.cpp
        gui_client.cpp
)

target_include_directories(poker_server PRIVATE ${GTK3_INCLUDE_DIRS})
target_link_libraries(poker_server PRIVATE ${GTK3_LIBRARIES})
target_compile_options(poker_server PRIVATE ${GTK3_CFLAGS_OTHER})

target_include_directories(poker_client PRIVATE ${GTK3_INCLUDE_DIRS})
target_link_libraries(poker_client PRIVATE ${GTK3_LIBRARIES})
target_compile_options(poker_client PRIVATE ${GTK3_CFLAGS_OTHER})

add_executable(test_game
        test_game.cpp
        game.cpp
        deck.cpp
)

add_executable(test_bot
        test_bot.cpp
        game.cpp
        deck.cpp
        bot.cpp
)

add_executable(poker_comm
        poker_comm.cpp
        network.cpp
)

target_link_libraries(poker_comm PRIVATE pthread)

add_executable(poker_textui
        poker_textui.cpp
        game.cpp
        deck.cpp
        bot.cpp
)