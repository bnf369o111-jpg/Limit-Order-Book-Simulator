cmake_minimum_required(VERSION 3.16)
project(lob-simulator CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Fast build unless you ask for something else.
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(-Wall -Wextra)

# The book itself is only headers. Anything that links to "lob" can include "lob/...".
add_library(lob INTERFACE)
target_include_directories(lob INTERFACE include)

add_executable(replay src/main.cpp)
target_link_libraries(replay PRIVATE lob)

add_executable(make_data tools/make_data.cpp)
target_link_libraries(make_data PRIVATE lob)

option(SANITIZE "Build the tests with sanitizers" ON)
enable_testing()
foreach(name test_pool_and_ids test_book test_engine)
    add_executable(${name} tests/${name}.cpp)
    target_link_libraries(${name} PRIVATE lob)
    if(SANITIZE)
        target_compile_options(${name} PRIVATE -g -fsanitize=address,undefined)
        target_link_options(${name} PRIVATE -fsanitize=address,undefined)
    endif()
    add_test(NAME ${name} COMMAND ${name})
endforeach()
