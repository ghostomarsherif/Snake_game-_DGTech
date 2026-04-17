cmake_minimum_required(VERSION 3.16)
project(SnakeSFML LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SFML 2.5 COMPONENTS graphics window system REQUIRED)

add_executable(SnakeSFML
    src/main.cpp
)

target_include_directories(SnakeSFML PRIVATE include)

target_link_libraries(SnakeSFML PRIVATE sfml-graphics sfml-window sfml-system)

if (MSVC)
    target_compile_options(SnakeSFML PRIVATE /W4)
else()
    target_compile_options(SnakeSFML PRIVATE -Wall -Wextra -Wpedantic)
endif()
