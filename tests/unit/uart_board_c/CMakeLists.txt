cmake_minimum_required(VERSION 3.21)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(rmec_uart_board_c_test LANGUAGES C)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
get_filename_component(rmec_root "../../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
if(MSVC AND CMAKE_GENERATOR MATCHES "^Ninja")
    include("${rmec_root}/cmake/msvc-ninja-includes.cmake")
endif()

enable_testing()
set(firmware "${rmec_root}/platform/stm32f407/firmware")
if(NOT TARGET rmec_system_core)
    add_subdirectory("${rmec_root}/components/system" components/system)
endif()
if(NOT TARGET rmec_uart_async)
    add_subdirectory("${rmec_root}/components/uart" components/uart)
endif()
add_executable(uart_board_c_test uart_board_c_test.c
    "${rmec_root}/bsp/board_c/rmec_uart_async.c" "${firmware}/stm32f407_uart_async.c")
target_include_directories(uart_board_c_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
    "${rmec_root}/bsp/board_c" "${firmware}")
target_link_libraries(uart_board_c_test PRIVATE rmec_uart_async)
if(MSVC)
    target_compile_options(uart_board_c_test PRIVATE /W4 /WX /UNDEBUG)
else()
    target_compile_options(uart_board_c_test PRIVATE -Wall -Wextra -Werror -UNDEBUG)
endif()
foreach(case IN ITEMS lifecycle context irq fault)
    add_test(NAME uart_board_c_${case} COMMAND uart_board_c_test ${case})
endforeach()

find_package(Threads REQUIRED)
add_executable(board_c_rtos_startup_test board_c_rtos_startup_test.c uart_board_c_test.c
    ../rmec_host_error_lock.c "${firmware}/rtos/board_c_rtos.c"
    "${rmec_root}/bsp/board_c/rmec_uart_async.c" "${firmware}/stm32f407_uart_async.c")
target_include_directories(board_c_rtos_startup_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
    "${rmec_root}/bsp/board_c" "${firmware}" "${firmware}/rtos")
# Reuse the register and HAL fixture without its standalone UART test runner.
target_compile_definitions(board_c_rtos_startup_test PRIVATE RMEC_ROBOT_SERIAL_HOST)
target_link_libraries(board_c_rtos_startup_test PRIVATE rmec_system_core rmec_uart_async Threads::Threads)
if(MSVC)
    target_compile_options(board_c_rtos_startup_test PRIVATE /W4 /WX /UNDEBUG)
else()
    target_compile_options(board_c_rtos_startup_test PRIVATE -Wall -Wextra -Werror -UNDEBUG)
endif()
foreach(case IN ITEMS robot plain)
    add_test(NAME board_c_rtos_startup_${case} COMMAND board_c_rtos_startup_test ${case})
    set_tests_properties(board_c_rtos_startup_${case} PROPERTIES TIMEOUT 10)
endforeach()

option(RMEC_UART_BOARD_C_CHECK_FIRMWARE_CONFIG "Test the conflict with the ARM compiler and Board C dependencies" OFF)
if(RMEC_UART_BOARD_C_CHECK_FIRMWARE_CONFIG)
    foreach(preset IN ITEMS f407-robot-debug f407-robot-release)
        foreach(diagnostic IN ITEMS SENSOR IST8310)
            add_test(NAME uart_board_c_conflict_${preset}_${diagnostic}
                COMMAND "${CMAKE_COMMAND}" "-Dsource=${rmec_root}"
                    "-Dbuild=${CMAKE_CURRENT_BINARY_DIR}/conflict-${preset}-${diagnostic}"
                    "-Dpreset=${preset}" "-Ddiagnostic=${diagnostic}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/verify_conflict.cmake")
        endforeach()
    endforeach()
endif()
