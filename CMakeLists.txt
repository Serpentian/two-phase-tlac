cmake_minimum_required(VERSION 3.16)
project(twophase_c C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_compile_options(-Wall -Wextra -Wpedantic)
add_subdirectory(third-party/tlac)

add_library(core
    src/common.c
    src/message.c
    src/message_box.c
    src/message_bucket.c
    src/network_manager.c
    src/transaction_manager.c
    src/resource_manager.c
    src/tracing.c
)

target_include_directories(core
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/third-party/tlac/src
)

find_package(Threads REQUIRED)
target_link_libraries(core
  PUBLIC
    Threads::Threads
    tlatrace
)

add_executable(server src/server.c)
target_link_libraries(server PRIVATE core)

add_executable(client src/client.c)
target_link_libraries(client PRIVATE core)
