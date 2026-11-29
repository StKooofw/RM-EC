cmake_minimum_required(VERSION 3.21)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(rmec_dmmc02_uart_async_adapter_test LANGUAGES C)
endif()

if(NOT DEFINED RMEC_SOURCE_DIR)
    get_filename_component(RMEC_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
endif()

if(NOT TARGET rmec_system_core)
    add_subdirectory("${RMEC_SOURCE_DIR}/components/system" "${CMAKE_CURRENT_BINARY_DIR}/system")
endif()
if(NOT TARGET rmec_uart_async)
    add_subdirectory("${RMEC_SOURCE_DIR}/components/uart" "${CMAKE_CURRENT_BINARY_DIR}/uart")
endif()

add_executable(rmec_dmmc02_uart_async_adapter_test
    adapter_test.c
    adapter_backend_mock.c
    "${RMEC_SOURCE_DIR}/bsp/dmmc02/rmec_uart_async.c"
    "${RMEC_SOURCE_DIR}/platform/stm32h7/firmware/stm32h7_uart_async.c")
target_include_directories(rmec_dmmc02_uart_async_adapter_test PRIVATE
    "${RMEC_SOURCE_DIR}/components/uart"
    "${RMEC_SOURCE_DIR}/bsp/dmmc02"
    "${RMEC_SOURCE_DIR}/platform/stm32h7/firmware"
    "${CMAKE_CURRENT_LIST_DIR}/mock")
target_link_libraries(rmec_dmmc02_uart_async_adapter_test PRIVATE rmec_uart_async)
if(MSVC)
    target_compile_options(rmec_dmmc02_uart_async_adapter_test PRIVATE /W4 /WX)
else()
    target_compile_options(rmec_dmmc02_uart_async_adapter_test PRIVATE -Wall -Wextra -Werror)
endif()

enable_testing()
add_test(NAME rmec_dmmc02_uart_async_adapter COMMAND rmec_dmmc02_uart_async_adapter_test)
