cmake_minimum_required(VERSION 4.4)
project(slipstream)

set(CMAKE_CXX_STANDARD 20)

add_executable(slipstream main.cpp)
add_executable(md_client md_client.cpp)
add_executable(oe_client oe_client.cpp)
