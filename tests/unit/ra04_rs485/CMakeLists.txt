set(rs485 "${PROJECT_SOURCE_DIR}/components/rs485")
set(h7 "${PROJECT_SOURCE_DIR}/platform/stm32h7/firmware")
set(bsp "${PROJECT_SOURCE_DIR}/bsp/dmmc02")

add_executable(rmec_ra04_rs485_api async_test.c "${rs485}/rmec_rs485_async.c")
foreach(target IN ITEMS rmec_ra04_rs485_h7 rmec_ra04_rs485_h7_rx)
    add_executable(${target} h7_test.c "${rs485}/rmec_rs485_async.c"
        "${h7}/stm32h7_rs485.c" "${h7}/stm32h7_rs485.async.c" "${bsp}/dmmc02_rs485.c"
        "${PROJECT_SOURCE_DIR}/tests/hardware/dmmc02_rs485_validation.c")
    target_include_directories(${target} PRIVATE mock "${h7}" "${bsp}" "${PROJECT_SOURCE_DIR}/tests/hardware")
endforeach()
target_compile_definitions(rmec_ra04_rs485_h7 PRIVATE RMEC_RS485_ECHO_BENCH)
foreach(target IN ITEMS rmec_ra04_rs485_api rmec_ra04_rs485_h7 rmec_ra04_rs485_h7_rx)
    target_include_directories(${target} PRIVATE "${rs485}" "${PROJECT_SOURCE_DIR}/components/system")
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Werror)
    endif()
endforeach()
add_test(NAME rmec_ra04_rs485_api COMMAND rmec_ra04_rs485_api)
add_test(NAME rmec_ra04_rs485_h7 COMMAND rmec_ra04_rs485_h7)
add_test(NAME rmec_ra04_rs485_bench COMMAND rmec_ra04_rs485_h7 bench)
add_test(NAME rmec_ra04_rs485_bench_rx_only COMMAND rmec_ra04_rs485_h7_rx bench)
add_test(NAME rmec_ra04_rs485_bench_frame_timeout COMMAND rmec_ra04_rs485_h7 frame_timeout)
add_test(NAME rmec_ra04_rs485_v1_binding COMMAND rmec_ra04_rs485_h7 v1_binding)
add_test(NAME rmec_ra04_rs485_v1_frozen_tick COMMAND rmec_ra04_rs485_h7 v1_frozen_tick)
set_tests_properties(rmec_ra04_rs485_api rmec_ra04_rs485_h7 rmec_ra04_rs485_bench
    rmec_ra04_rs485_bench_rx_only rmec_ra04_rs485_bench_frame_timeout
    rmec_ra04_rs485_v1_binding rmec_ra04_rs485_v1_frozen_tick PROPERTIES TIMEOUT 5)

add_executable(rmec_ra04_rs485_starter starter_test.c "${rs485}/rmec_rs485_async.c")
target_include_directories(rmec_ra04_rs485_starter PRIVATE "${rs485}" "${bsp}"
    ../uart_board_c "${PROJECT_SOURCE_DIR}/components/system")
add_test(NAME rmec_ra04_rs485_starter COMMAND rmec_ra04_rs485_starter)
set_tests_properties(rmec_ra04_rs485_starter PROPERTIES TIMEOUT 5)
