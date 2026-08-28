cmake_minimum_required(VERSION 3.16)
project(questao_1 C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(array_analysis src/array_analysis.c)
target_include_directories(array_analysis PUBLIC src)

if(MSVC)
    target_compile_options(array_analysis PRIVATE /W4)
else()
    target_compile_options(array_analysis PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

add_executable(questao_1 src/main.c)
target_link_libraries(questao_1 PRIVATE array_analysis)

include(CTest)
if(BUILD_TESTING)
    add_executable(test_array_analysis test/test_array_analysis.c)
    target_link_libraries(test_array_analysis PRIVATE array_analysis)
    if(NOT MSVC)
        target_link_libraries(test_array_analysis PRIVATE m)
    endif()
    add_test(NAME questao_1_array_analysis COMMAND test_array_analysis)
endif()
