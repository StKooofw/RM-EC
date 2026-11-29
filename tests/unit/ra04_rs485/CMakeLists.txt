set(rs485 "${PROJECT_SOURCE_DIR}/components/rs485")
set(h7 "${PROJECT_SOURCE_DIR}/platform/stm32h7/firmware")
set(bsp "${PROJECT_SOURCE_DIR}/bsp/dmmc02")

add_executable(rmec_ra04_rs485_api async_test.c "${rs485}/rmec_rs485_async.c")
add_executable(rmec_ra04_rs485_h7 h7_test.c "${rs485}/rmec_rs485_async.c"
    "${h7}/stm32h7_rs485.c" "${h7}/stm32h7_rs485.async.c" "${bsp}/dmmc02_rs485.c"
    "${PROJECT_SOURCE_DIR}/tests/hardware/dmmc02_rs485_validation.c")
target_include_directories(rmec_ra04_rs485_h7 PRIVATE mock "${h7}" "${bsp}"
    "${PROJECT_SOURCE_DIR}/tests/hardware")
target_compile_definitions(rmec_ra04_rs485_h7 PRIVATE RMEC_RS485_ECHO_BENCH)
foreach(target IN ITEMS rmec_ra04_rs485_api rmec_ra04_rs485_h7)
    target_include_directories(${target} PRIVATE "${rs485}" "${PROJECT_SOURCE_DIR}/components/system")
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Werror)
    endif()
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES TIMEOUT 5)
endforeach()
add_test(NAME rmec_ra04_rs485_bench COMMAND rmec_ra04_rs485_h7 bench)
set_tests_properties(rmec_ra04_rs485_bench PROPERTIES TIMEOUT 5)
