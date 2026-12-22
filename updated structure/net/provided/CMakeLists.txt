# Надані вузли ДЗ 10: сервер-генератор сценаріїв (TCP), проксі нестабільного
# каналу (UDP) і наземний клієнт (UDP). Збираються окремо від проєкту.
#
#   cmake -S provided -B build-nodes && cmake --build build-nodes

cmake_minimum_required(VERSION 3.16)
project(hw10_provided_nodes CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_compile_options(-Wall -Wextra)

add_executable(server server/main.cpp)
add_executable(proxy  proxy/main.cpp)
add_executable(client client/main.cpp)
