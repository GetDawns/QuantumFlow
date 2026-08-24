cmake_minimum_required(VERSION 3.20)
project(QuantumFlow)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Nice to have: shows compiler warnings
add_compile_options(-Wall -Wextra -Wpedantic)

add_executable(quantumflow
    main.cpp
    quantum/QuantumRegister.cpp
    quantum/Gate.cpp
    algorithms/Grover.cpp
)

target_include_directories(quantumflow PRIVATE ${CMAKE_SOURCE_DIR})
