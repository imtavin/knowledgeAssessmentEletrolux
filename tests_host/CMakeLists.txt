cmake_minimum_required(VERSION 3.16)
project(electrolux_host_tests C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(ENABLE_SANITIZERS "Enable AddressSanitizer and UBSan" OFF)
enable_testing()

function(add_solution_test name test_source logic_source include_dir)
    add_executable(${name} ${test_source} ${logic_source})
    target_include_directories(${name} PRIVATE ${include_dir})

    if(MSVC)
        target_compile_options(${name} PRIVATE /W4)
    else()
        target_compile_options(${name} PRIVATE
            -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wstrict-prototypes)
        if(ENABLE_SANITIZERS AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(${name} PRIVATE
                -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_options(${name} PRIVATE -fsanitize=address,undefined)
        endif()
    endif()

    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_solution_test(
    test_questao_1
    ../questao_1_c/test/test_array_analysis.c
    ../questao_1_c/src/array_analysis.c
    ../questao_1_c/src)
if(NOT MSVC)
    target_link_libraries(test_questao_1 PRIVATE m)
endif()

add_solution_test(
    test_questao_2
    ../questao_2_esp32_freertos/test/test_button_fsm.c
    ../questao_2_esp32_freertos/main/button_fsm.c
    ../questao_2_esp32_freertos/main)

add_solution_test(
    test_questao_3
    ../questao_3_esp32_freertos/test/test_power_ramp.c
    ../questao_3_esp32_freertos/main/power_ramp.c
    ../questao_3_esp32_freertos/main)

add_solution_test(
    test_questao_5
    ../questao_5_esp32_freertos/test/test_uart_protocol.c
    ../questao_5_esp32_freertos/main/uart_protocol.c
    ../questao_5_esp32_freertos/main)
