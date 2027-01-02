add_executable(rmec_build_smoke rmec_build_smoke.c)
add_test(NAME rmec_build_smoke COMMAND rmec_build_smoke)

find_package(Threads REQUIRED)
add_executable(rmec_system_core_test rmec_system_core_test.c rmec_host_error_lock.c)
target_link_libraries(rmec_system_core_test PRIVATE rmec_system_core Threads::Threads)
foreach(suite IN ITEMS status error lifecycle lifecycle_failure timebase board)
    add_test(NAME rmec_system_core_${suite} COMMAND rmec_system_core_test ${suite})
endforeach()

foreach(sensor IN ITEMS bmi088 ist8310)
    add_subdirectory("${PROJECT_SOURCE_DIR}/components/${sensor}"
        "${PROJECT_BINARY_DIR}/components/${sensor}")
    add_executable(rmec_${sensor}_test rmec_${sensor}_test.c)
    target_link_libraries(rmec_${sensor}_test PRIVATE rmec_${sensor})
    if(MSVC)
        target_compile_options(rmec_${sensor}_test PRIVATE /W4 /WX)
    else()
        target_compile_options(rmec_${sensor}_test PRIVATE -Wall -Wextra -Werror)
    endif()
    foreach(suite IN ITEMS lifecycle errors sample)
        add_test(NAME rmec_${sensor}_${suite} COMMAND rmec_${sensor}_test ${suite})
        set_tests_properties(rmec_${sensor}_${suite} PROPERTIES TIMEOUT 5)
    endforeach()
endforeach()

target_include_directories(rmec_bmi088_test PRIVATE uart_board_c)
add_test(NAME rmec_bmi088_task_retry COMMAND rmec_bmi088_test task-retry)
add_test(NAME rmec_bmi088_task_unsupported COMMAND rmec_bmi088_test task-unsupported)
add_test(NAME rmec_bmi088_task_runtime COMMAND rmec_bmi088_test task-runtime)
add_test(NAME rmec_bmi088_task_runtime_busy COMMAND rmec_bmi088_test task-runtime-busy)
add_test(NAME rmec_bmi088_task_runtime_deadline_error COMMAND rmec_bmi088_test task-runtime-deadline-error)
add_test(NAME rmec_bmi088_task_data_pending COMMAND rmec_bmi088_test task-data-pending)
set_tests_properties(rmec_bmi088_task_retry rmec_bmi088_task_unsupported
    rmec_bmi088_task_runtime rmec_bmi088_task_runtime_busy rmec_bmi088_task_runtime_deadline_error
    rmec_bmi088_task_data_pending PROPERTIES TIMEOUT 5)

add_executable(rmec_error_concurrency_test rmec_error_concurrency_test.c rmec_host_error_lock.c)
target_link_libraries(rmec_error_concurrency_test PRIVATE rmec_system_core Threads::Threads)
add_test(NAME rmec_error_concurrency COMMAND rmec_error_concurrency_test)
set_tests_properties(rmec_error_concurrency PROPERTIES TIMEOUT 30)

set(dmmc02_firmware "${PROJECT_SOURCE_DIR}/platform/stm32h7/firmware")
foreach(mode IN ITEMS bare rtos)
    set(test_target rmec_dmmc02_${mode}_context_test)
    add_executable(${test_target} dmmc02_context_test.c "${dmmc02_firmware}/dmmc02_context.c")
    target_include_directories(${test_target} PRIVATE dmmc02_mock "${dmmc02_firmware}")
    target_link_libraries(${test_target} PRIVATE rmec_system_core)
    if(mode STREQUAL "rtos")
        target_compile_definitions(${test_target} PRIVATE RMEC_DMMC02_RTOS)
        target_sources(${test_target} PRIVATE "${dmmc02_firmware}/rtos/dmmc02_hal_timebase_tim23.c")
    endif()
    add_test(NAME rmec_dmmc02_${mode}_context COMMAND ${test_target})
endforeach()

foreach(test_target IN ITEMS rmec_system_core_test rmec_error_concurrency_test
        rmec_dmmc02_bare_context_test rmec_dmmc02_rtos_context_test)
    if(MSVC)
        target_compile_options(${test_target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${test_target} PRIVATE -Wall -Wextra -Werror)
    endif()
endforeach()

add_subdirectory("${PROJECT_SOURCE_DIR}/components/uart" "${PROJECT_BINARY_DIR}/components/uart")
add_executable(rmec_uart_test rmec_uart_test.c)
target_link_libraries(rmec_uart_test PRIVATE rmec_uart)
if(MSVC)
    target_compile_options(rmec_uart_test PRIVATE /W4 /WX)
else()
    target_compile_options(rmec_uart_test PRIVATE -Wall -Wextra -Werror)
endif()
foreach(suite IN ITEMS configuration state tx rx deadline context ownership transfer_limit)
    add_test(NAME rmec_uart_${suite} COMMAND rmec_uart_test ${suite})
    set_tests_properties(rmec_uart_${suite} PROPERTIES TIMEOUT 5)
endforeach()

foreach(mode IN ITEMS bare rtos)
    set(test_target rmec_uart_${mode}_adapter_test)
    add_executable(${test_target} stm32h7_uart_test.c "${dmmc02_firmware}/stm32h7_uart.c")
    target_include_directories(${test_target} PRIVATE
        dmmc02_uart_mock dmmc02_mock "${dmmc02_firmware}")
    target_link_libraries(${test_target} PRIVATE rmec_uart)
    if(mode STREQUAL "rtos")
        target_compile_definitions(${test_target} PRIVATE RMEC_DMMC02_RTOS)
    endif()
    if(MSVC)
        target_compile_options(${test_target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${test_target} PRIVATE -Wall -Wextra -Werror)
    endif()
    add_test(NAME rmec_uart_${mode}_adapter COMMAND ${test_target})
    set_tests_properties(rmec_uart_${mode}_adapter PROPERTIES TIMEOUT 5)
endforeach()

add_executable(rmec_uart_async_test rmec_uart_async_test.c)
target_link_libraries(rmec_uart_async_test PRIVATE rmec_uart_async)
if(MSVC)
    target_compile_options(rmec_uart_async_test PRIVATE /W4 /WX)
else()
    target_compile_options(rmec_uart_async_test PRIVATE -Wall -Wextra -Werror)
endif()
foreach(suite IN ITEMS lifecycle claims stream overflow interleave recovery)
    add_test(NAME rmec_uart_async_${suite} COMMAND rmec_uart_async_test ${suite})
    set_tests_properties(rmec_uart_async_${suite} PROPERTIES TIMEOUT 5)
endforeach()

add_subdirectory("${PROJECT_SOURCE_DIR}/components/gpio" "${PROJECT_BINARY_DIR}/components/gpio")
set(dmmc02_bsp "${PROJECT_SOURCE_DIR}/bsp/dmmc02")
add_executable(rmec_gpio_test stm32h7_gpio_test.c
    "${dmmc02_firmware}/stm32h7_gpio.c"
    "${dmmc02_bsp}/dmmc02_gpio.c" "${dmmc02_bsp}/dmmc02_uart.c")
target_compile_definitions(rmec_gpio_test PRIVATE RMEC_DMMC02_GPIO_V1)
target_include_directories(rmec_gpio_test PRIVATE dmmc02_gpio_mock "${dmmc02_firmware}" "${dmmc02_bsp}")
target_link_libraries(rmec_gpio_test PRIVATE rmec_gpio rmec_uart)
if(MSVC)
    target_compile_options(rmec_gpio_test PRIVATE /W4 /WX)
else()
    target_compile_options(rmec_gpio_test PRIVATE -Wall -Wextra -Werror)
endif()
foreach(suite IN ITEMS lifecycle output validation restore context ownership)
    add_test(NAME rmec_gpio_${suite} COMMAND rmec_gpio_test ${suite})
    set_tests_properties(rmec_gpio_${suite} PROPERTIES TIMEOUT 5)
endforeach()

add_subdirectory("${PROJECT_SOURCE_DIR}/components/spi" "${PROJECT_BINARY_DIR}/components/spi")
add_executable(rmec_dmmc02_bmi088_claim_test rmec_dmmc02_bmi088_claim_test.c
    "${PROJECT_SOURCE_DIR}/bsp/dmmc02/dmmc02_bmi088.c")
target_include_directories(rmec_dmmc02_bmi088_claim_test PRIVATE "${PROJECT_SOURCE_DIR}/bsp/dmmc02")
target_link_libraries(rmec_dmmc02_bmi088_claim_test PRIVATE rmec_bmi088 rmec_spi)
if(MSVC AND CMAKE_C_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(rmec_dmmc02_bmi088_claim_test PRIVATE /experimental:c11atomics)
endif()
add_test(NAME rmec_dmmc02_bmi088_claim COMMAND rmec_dmmc02_bmi088_claim_test)
set_tests_properties(rmec_dmmc02_bmi088_claim PROPERTIES TIMEOUT 5)
set(f407_firmware "${PROJECT_SOURCE_DIR}/platform/stm32f407/firmware")
set(board_c_bsp "${PROJECT_SOURCE_DIR}/bsp/board_c")
add_executable(rmec_board_c_spi_test stm32f407_spi_test.c
    "${f407_firmware}/stm32f407_spi.c" "${board_c_bsp}/board_c_spi.c")
target_include_directories(rmec_board_c_spi_test PRIVATE board_c_spi_mock "${f407_firmware}" "${board_c_bsp}")
target_link_libraries(rmec_board_c_spi_test PRIVATE rmec_spi)
if(MSVC)
    target_compile_options(rmec_board_c_spi_test PRIVATE /W4 /WX)
else()
    target_compile_options(rmec_board_c_spi_test PRIVATE -Wall -Wextra -Werror)
endif()
add_test(NAME rmec_board_c_spi_resources COMMAND rmec_board_c_spi_test)
set_tests_properties(rmec_board_c_spi_resources PROPERTIES TIMEOUT 5)
add_executable(rmec_spi_test rmec_spi_test.c)
target_link_libraries(rmec_spi_test PRIVATE rmec_spi)
if(MSVC)
    target_compile_options(rmec_spi_test PRIVATE /W4 /WX)
else()
    target_compile_options(rmec_spi_test PRIVATE -Wall -Wextra -Werror)
endif()
foreach(suite IN ITEMS lifecycle validation transfer deadline recovery ownership)
    add_test(NAME rmec_spi_${suite} COMMAND rmec_spi_test ${suite})
    set_tests_properties(rmec_spi_${suite} PROPERTIES TIMEOUT 5)
endforeach()
add_subdirectory("${PROJECT_SOURCE_DIR}/components/pwm" "${PROJECT_BINARY_DIR}/components/pwm")
add_executable(rmec_pwm_test rmec_pwm_test.c)
target_include_directories(rmec_pwm_test PRIVATE "${PROJECT_SOURCE_DIR}/platform/stm32h7/firmware")
target_link_libraries(rmec_pwm_test PRIVATE rmec_pwm)
if(MSVC)
    target_compile_options(rmec_pwm_test PRIVATE /W4 /WX)
else()
    target_compile_options(rmec_pwm_test PRIVATE -Wall -Wextra -Werror)
endif()
foreach(suite lifecycle limits timing recovery)
    add_test(NAME rmec_pwm_${suite} COMMAND rmec_pwm_test ${suite})
endforeach()

add_executable(rmec_board_c_rgb_pwm_test stm32f407_rgb_pwm_test.c
    "${f407_firmware}/stm32f407_board_io.c" "${board_c_bsp}/board_c_io.c"
    "${board_c_bsp}/board_c_diagnostics.c"
    "${PROJECT_SOURCE_DIR}/tests/hardware/board_c_rgb_observe.c")
target_include_directories(rmec_board_c_rgb_pwm_test PRIVATE board_c_io_mock
    "${f407_firmware}" "${board_c_bsp}" "${PROJECT_SOURCE_DIR}/tests/hardware")
target_link_libraries(rmec_board_c_rgb_pwm_test PRIVATE rmec_pwm rmec_uart rmec_gpio rmec_system_core)
add_test(NAME rmec_board_c_rgb_pwm_ownership COMMAND rmec_board_c_rgb_pwm_test)
set_tests_properties(rmec_board_c_rgb_pwm_ownership PROPERTIES TIMEOUT 5)

add_subdirectory("${PROJECT_SOURCE_DIR}/components/i2c" "${PROJECT_BINARY_DIR}/components/i2c")
add_executable(rmec_i2c_test rmec_i2c_test.c)
target_link_libraries(rmec_i2c_test PRIVATE rmec_i2c)
if(MSVC)
    target_compile_options(rmec_i2c_test PRIVATE /W4 /WX)
else()
    target_compile_options(rmec_i2c_test PRIVATE -Wall -Wextra -Werror)
endif()
foreach(suite IN ITEMS lifecycle validation transaction limits deadline recovery ownership)
    add_test(NAME rmec_i2c_${suite} COMMAND rmec_i2c_test ${suite})
    set_tests_properties(rmec_i2c_${suite} PROPERTIES TIMEOUT 5)
endforeach()

add_executable(rmec_board_c_i2c_test stm32f407_i2c_test.c
    "${f407_firmware}/stm32f407_i2c.c")
target_include_directories(rmec_board_c_i2c_test PRIVATE board_c_i2c_mock "${f407_firmware}")
target_link_libraries(rmec_board_c_i2c_test PRIVATE rmec_i2c)
add_test(NAME rmec_board_c_i2c_pending_stop COMMAND rmec_board_c_i2c_test)
set_tests_properties(rmec_board_c_i2c_pending_stop PROPERTIES TIMEOUT 5)

add_subdirectory("${PROJECT_SOURCE_DIR}/components/vl53l0x" "${PROJECT_BINARY_DIR}/components/vl53l0x")
add_executable(rmec_vl53l0x_test rmec_vl53l0x_test.c)
target_link_libraries(rmec_vl53l0x_test PRIVATE rmec_vl53l0x)
if(MSVC)
    target_compile_options(rmec_vl53l0x_test PRIVATE /W4 /WX)
else()
    target_compile_options(rmec_vl53l0x_test PRIVATE -Wall -Wextra -Werror)
endif()
foreach(suite IN ITEMS init errors measurement recovery)
    add_test(NAME rmec_vl53l0x_${suite} COMMAND rmec_vl53l0x_test ${suite})
    set_tests_properties(rmec_vl53l0x_${suite} PROPERTIES TIMEOUT 5)
endforeach()

foreach(mode IN ITEMS bare rtos)
    set(test_target rmec_h723_i2c_${mode}_test)
    add_executable(${test_target} stm32h7_i2c_test.c
        "${dmmc02_firmware}/stm32h7_i2c.c" "${dmmc02_bsp}/dmmc02_i2c.c")
    target_include_directories(${test_target} PRIVATE "${dmmc02_firmware}" "${dmmc02_bsp}"
        dmmc02_i2c_mock dmmc02_mock)
    target_link_libraries(${test_target} PRIVATE rmec_i2c)
    if(mode STREQUAL "rtos")
        target_compile_definitions(${test_target} PRIVATE RMEC_DMMC02_RTOS)
    endif()
    if(MSVC)
        target_compile_options(${test_target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${test_target} PRIVATE -Wall -Wextra -Werror)
    endif()
    foreach(suite IN ITEMS lifecycle transactions errors deadline context combined_recovery)
        add_test(NAME rmec_h723_i2c_${mode}_${suite} COMMAND ${test_target} ${suite})
        set_tests_properties(rmec_h723_i2c_${mode}_${suite} PROPERTIES TIMEOUT 5)
    endforeach()
endforeach()

add_executable(rmec_can_bench_test rmec_can_bench_test.c
    "${PROJECT_SOURCE_DIR}/application/can_bench/bench_control.c"
    "${PROJECT_SOURCE_DIR}/components/dji_motor/rmec_dji_motor.c")
target_include_directories(rmec_can_bench_test PRIVATE
    "${PROJECT_SOURCE_DIR}/application/can_bench" "${PROJECT_SOURCE_DIR}/components/dji_motor"
    "${PROJECT_SOURCE_DIR}/components/can" "${PROJECT_SOURCE_DIR}/components/system")
add_test(NAME rmec_can_bench_feedback_pid_timeout COMMAND rmec_can_bench_test)
set_tests_properties(rmec_can_bench_feedback_pid_timeout PROPERTIES TIMEOUT 5)

add_executable(rmec_chassis_test rmec_chassis_test.c
    "${PROJECT_SOURCE_DIR}/application/can_bench/bench_control.c"
    "${PROJECT_SOURCE_DIR}/components/dji_motor/rmec_dji_motor.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/rmec_chassis.c")
target_include_directories(rmec_chassis_test PRIVATE "${PROJECT_SOURCE_DIR}/application/chassis"
    "${PROJECT_SOURCE_DIR}/application/can_bench" "${PROJECT_SOURCE_DIR}/components/dji_motor"
    "${PROJECT_SOURCE_DIR}/components/can" "${PROJECT_SOURCE_DIR}/components/system"
    "${PROJECT_SOURCE_DIR}/middleware/message_center")
target_link_libraries(rmec_chassis_test PRIVATE rmec_algorithms rmec_dbus)
add_test(NAME rmec_robot_command_chassis COMMAND rmec_chassis_test)
set_tests_properties(rmec_robot_command_chassis PROPERTIES TIMEOUT 5)

add_executable(rmec_referee_test rmec_referee_test.c "${PROJECT_SOURCE_DIR}/robots/wheeled/referee.c")
target_include_directories(rmec_referee_test PRIVATE "${PROJECT_SOURCE_DIR}/robots/wheeled")
add_test(NAME rmec_referee_crc_power COMMAND rmec_referee_test)

foreach(component IN ITEMS algorithms dbus referee dji_motor motor)
    add_subdirectory("${PROJECT_SOURCE_DIR}/components/${component}"
        "${PROJECT_BINARY_DIR}/components/${component}")
endforeach()
target_link_libraries(rmec_referee_test PRIVATE rmec_algorithms rmec_referee)

add_executable(rmec_mecanum_test rmec_mecanum_test.c)
target_link_libraries(rmec_mecanum_test PRIVATE rmec_algorithms)
add_test(NAME rmec_mecanum_inverse COMMAND rmec_mecanum_test)

add_executable(rmec_protocol_components_test rmec_protocol_components_test.c)
target_link_libraries(rmec_protocol_components_test PRIVATE rmec_dbus rmec_referee rmec_dji_motor)
add_test(NAME rmec_protocol_components COMMAND rmec_protocol_components_test)

add_subdirectory("${PROJECT_SOURCE_DIR}/middleware" "${PROJECT_BINARY_DIR}/middleware")
add_subdirectory("${PROJECT_SOURCE_DIR}/middleware/dji_compat" "${PROJECT_BINARY_DIR}/middleware/dji_compat")
add_executable(rmec_middleware_test rmec_middleware_test.c)
target_link_libraries(rmec_middleware_test PRIVATE rmec_middleware_dji)
add_test(NAME rmec_middleware_services COMMAND rmec_middleware_test)
set_tests_properties(rmec_middleware_services PROPERTIES TIMEOUT 5)
add_executable(rmec_common_services_test rmec_common_services_test.c)
target_link_libraries(rmec_common_services_test PRIVATE rmec_middleware)
add_test(NAME rmec_middleware_common_services COMMAND rmec_common_services_test)

add_executable(rmec_starter_periodic_test rmec_starter_periodic_test.c
    "${PROJECT_SOURCE_DIR}/robots/starter/application.c")
target_include_directories(rmec_starter_periodic_test PRIVATE uart_board_c "${PROJECT_SOURCE_DIR}/robots/framework")
target_link_libraries(rmec_starter_periodic_test PRIVATE rmec_middleware rmec_system_core)
add_test(NAME rmec_starter_periodic COMMAND rmec_starter_periodic_test)
set_tests_properties(rmec_starter_periodic PROPERTIES TIMEOUT 5)

add_executable(rmec_starter_topic_lifecycle_test rmec_starter_topic_lifecycle_test.c rmec_host_error_lock.c
    "${PROJECT_SOURCE_DIR}/robots/starter/topic_daemon.c")
target_include_directories(rmec_starter_topic_lifecycle_test PRIVATE uart_board_c)
target_link_libraries(rmec_starter_topic_lifecycle_test PRIVATE rmec_middleware
    rmec_application_runtime rmec_system_core Threads::Threads)
add_test(NAME rmec_starter_topic_lifecycle COMMAND rmec_starter_topic_lifecycle_test)
foreach(failure IN ITEMS conflict subscriber publisher)
    add_test(NAME rmec_starter_topic_failure_${failure}
        COMMAND rmec_starter_topic_lifecycle_test ${failure})
endforeach()
set_tests_properties(rmec_starter_topic_lifecycle PROPERTIES TIMEOUT 5)

add_executable(rmec_starter_adc_test rmec_starter_adc_test.c)
target_include_directories(rmec_starter_adc_test PRIVATE uart_board_c "${PROJECT_SOURCE_DIR}/robots/framework" "${PROJECT_SOURCE_DIR}/components/adc")
target_link_libraries(rmec_starter_adc_test PRIVATE rmec_middleware rmec_algorithms rmec_system_core)
add_test(NAME rmec_starter_adc COMMAND rmec_starter_adc_test)
set_tests_properties(rmec_starter_adc PROPERTIES TIMEOUT 5)

add_executable(rmec_starter_sensor_guard_test rmec_starter_sensor_guard_test.c)
target_compile_definitions(rmec_starter_sensor_guard_test PRIVATE STM32H723xx)
target_include_directories(rmec_starter_sensor_guard_test PRIVATE uart_board_c
    "${PROJECT_SOURCE_DIR}/bsp/dmmc02" "${PROJECT_SOURCE_DIR}/components/adc"
    "${PROJECT_SOURCE_DIR}/components/pwm")
target_link_libraries(rmec_starter_sensor_guard_test PRIVATE rmec_middleware
    rmec_application_runtime)
add_test(NAME rmec_starter_sensor_guard COMMAND rmec_starter_sensor_guard_test)
add_test(NAME rmec_application_task_group COMMAND rmec_starter_sensor_guard_test group)
add_test(NAME rmec_starter_sensor_guard_partial COMMAND rmec_starter_sensor_guard_test partial)
add_test(NAME rmec_starter_sensor_guard_delayed COMMAND rmec_starter_sensor_guard_test delayed)
add_test(NAME rmec_starter_sensor_guard_start_fault COMMAND rmec_starter_sensor_guard_test start_fault)
add_test(NAME rmec_starter_sensor_guard_release_fault COMMAND rmec_starter_sensor_guard_test start_fault release_fault)
add_test(NAME rmec_starter_sensor_guard_pwm_busy COMMAND rmec_starter_sensor_guard_test busy)
add_test(NAME rmec_starter_sensor_guard_pwm_fault COMMAND rmec_starter_sensor_guard_test hardware)
add_test(NAME rmec_starter_sensor_guard_inflight COMMAND rmec_starter_sensor_guard_test inflight)
set_tests_properties(rmec_starter_sensor_guard_inflight rmec_starter_sensor_guard_pwm_busy rmec_starter_sensor_guard_pwm_fault
    rmec_starter_sensor_guard rmec_starter_sensor_guard_delayed rmec_starter_sensor_guard_start_fault
    rmec_starter_sensor_guard_release_fault PROPERTIES TIMEOUT 5)

add_executable(rmec_starter_uart_diag_test rmec_starter_uart_diag_test.c)
target_compile_definitions(rmec_starter_uart_diag_test PRIVATE STM32H723xx)
target_include_directories(rmec_starter_uart_diag_test PRIVATE uart_board_c "${PROJECT_SOURCE_DIR}/robots/framework"
    "${PROJECT_SOURCE_DIR}/bsp/dmmc02")
target_link_libraries(rmec_starter_uart_diag_test PRIVATE rmec_uart rmec_middleware rmec_system_core)
add_test(NAME rmec_starter_uart_diag COMMAND rmec_starter_uart_diag_test)
set_tests_properties(rmec_starter_uart_diag PROPERTIES TIMEOUT 5)

add_executable(rmec_starter_spi_claim_test rmec_starter_spi_claim_test.c)
target_compile_definitions(rmec_starter_spi_claim_test PRIVATE STM32H723xx)
target_include_directories(rmec_starter_spi_claim_test PRIVATE uart_board_c "${PROJECT_SOURCE_DIR}/robots/framework" "${PROJECT_SOURCE_DIR}/bsp/dmmc02")
target_link_libraries(rmec_starter_spi_claim_test PRIVATE rmec_middleware rmec_spi rmec_system_core)
if(MSVC AND CMAKE_C_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(rmec_starter_spi_claim_test PRIVATE /experimental:c11atomics)
endif()
add_test(NAME rmec_starter_spi_claim COMMAND rmec_starter_spi_claim_test)
set_tests_properties(rmec_starter_spi_claim PROPERTIES TIMEOUT 5)

foreach(target IN ITEMS rmec_starter_uart_rx_test rmec_starter_uart_peer_test)
    add_executable(${target} rmec_starter_uart_rx_test.c)
    target_compile_definitions(${target} PRIVATE STM32H723xx)
    target_include_directories(${target} PRIVATE uart_board_c "${PROJECT_SOURCE_DIR}/bsp"
        "${PROJECT_SOURCE_DIR}/robots/framework")
    target_link_libraries(${target} PRIVATE rmec_uart_async rmec_middleware)
endforeach()
target_compile_definitions(rmec_starter_uart_peer_test PRIVATE RMEC_UART_PEER_CAPTURE)
add_test(NAME rmec_starter_uart_rx_release COMMAND rmec_starter_uart_rx_test)
add_test(NAME rmec_starter_uart_peer COMMAND rmec_starter_uart_peer_test)
set_tests_properties(rmec_starter_uart_rx_release rmec_starter_uart_peer PROPERTIES TIMEOUT 5)

add_executable(rmec_starter_can_motor_test rmec_starter_can_motor_test.c
    "${PROJECT_SOURCE_DIR}/components/can/rmec_can_instance.c")
target_include_directories(rmec_starter_can_motor_test PRIVATE uart_board_c "${PROJECT_SOURCE_DIR}/bsp/board_c"
    "${PROJECT_SOURCE_DIR}/robots/framework")
target_compile_definitions(rmec_starter_can_motor_test PRIVATE STM32F407xx)
target_link_libraries(rmec_starter_can_motor_test PRIVATE rmec_motor rmec_dji_motor rmec_middleware)
if(MSVC AND CMAKE_C_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(rmec_starter_can_motor_test PRIVATE /experimental:c11atomics)
endif()
add_test(NAME rmec_starter_can_motor COMMAND rmec_starter_can_motor_test)
add_test(NAME rmec_starter_can_motor_pending COMMAND rmec_starter_can_motor_test pending)
add_test(NAME rmec_starter_can_motor_delayed COMMAND rmec_starter_can_motor_test delayed)
add_test(NAME rmec_starter_can_motor_isolation COMMAND rmec_starter_can_motor_test pending failed)
set_tests_properties(rmec_starter_can_motor rmec_starter_can_motor_pending rmec_starter_can_motor_isolation
    rmec_starter_can_motor_delayed
    PROPERTIES TIMEOUT 5)

add_executable(rmec_starter_supervision_test rmec_starter_supervision_test.c)
target_include_directories(rmec_starter_supervision_test PRIVATE uart_board_c "${PROJECT_SOURCE_DIR}/robots/framework")
target_link_libraries(rmec_starter_supervision_test PRIVATE rmec_middleware rmec_motor_supervision rmec_system_core)
add_test(NAME rmec_starter_supervision COMMAND rmec_starter_supervision_test)
set_tests_properties(rmec_starter_supervision PROPERTIES TIMEOUT 5)

add_executable(rmec_starter_input_components_test rmec_starter_input_components_test.c)
target_include_directories(rmec_starter_input_components_test PRIVATE uart_board_c "${PROJECT_SOURCE_DIR}/robots/framework")
target_link_libraries(rmec_starter_input_components_test PRIVATE rmec_middleware rmec_dbus rmec_referee
    rmec_algorithms rmec_system_core)
add_test(NAME rmec_starter_input_components COMMAND rmec_starter_input_components_test)
set_tests_properties(rmec_starter_input_components PROPERTIES TIMEOUT 5)
set_tests_properties(rmec_middleware_common_services PROPERTIES TIMEOUT 5)

add_executable(rmec_robot_control_test rmec_robot_control_test.c
    "${PROJECT_SOURCE_DIR}/robots/wheeled/assembly.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_command.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_control.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/rmec_chassis.c")
target_include_directories(rmec_robot_control_test PRIVATE "${PROJECT_SOURCE_DIR}/application/chassis"
    "${PROJECT_SOURCE_DIR}/middleware/message_center")
target_compile_definitions(rmec_robot_control_test PRIVATE RMEC_ASSEMBLY_HOST)
target_link_libraries(rmec_robot_control_test PRIVATE rmec_middleware rmec_dji_motor rmec_dbus rmec_referee rmec_motor)
add_test(NAME rmec_robot_control_chain COMMAND rmec_robot_control_test)

add_executable(rmec_robot_supervision_integration_test rmec_robot_supervision_integration_test.c
    "${PROJECT_SOURCE_DIR}/robots/wheeled/assembly.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/rmec_chassis.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_command.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_control.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_supervision.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_task.c"
    "${PROJECT_SOURCE_DIR}/components/can/rmec_can_instance.c")
target_include_directories(rmec_robot_supervision_integration_test PRIVATE uart_board_c
    "${PROJECT_SOURCE_DIR}/application/chassis" "${PROJECT_SOURCE_DIR}/middleware/message_center"
    "${PROJECT_SOURCE_DIR}/components/uart")
target_compile_definitions(rmec_robot_supervision_integration_test PRIVATE RMEC_ASSEMBLY_HOST)
target_link_libraries(rmec_robot_supervision_integration_test PRIVATE rmec_motor_supervision
    rmec_middleware rmec_dji_motor rmec_dbus rmec_referee rmec_motor rmec_system_core)
if(MSVC AND CMAKE_C_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(rmec_robot_supervision_integration_test PRIVATE /experimental:c11atomics)
endif()
foreach(scenario IN ITEMS standard fresh deadline wrap-fresh wrap rx-fault silent observation-only
    output-overrun active-overrun early-overrun wrap-overrun finish-overrun stack-probe-overrun
    start-retry start-fatal start-busy start-isolation-failure runtime-recovery runtime-silent runtime-tx-fault
    runtime-restart-timeout runtime-unconfirmed-zero late-ack late-remote-timeout late-remote-timeout-rx-overrun
    late-referee-state-timeout late-referee-power-timeout can-service-rx-overrun create-retry)
    add_test(NAME rmec_robot_supervision_cycle_${scenario}
        COMMAND rmec_robot_supervision_integration_test ${scenario})
    set_tests_properties(rmec_robot_supervision_cycle_${scenario} PROPERTIES TIMEOUT 5)
endforeach()

add_test(NAME rmec_robot_supervision_cycle_kinematics-overflow
    COMMAND rmec_robot_supervision_integration_test kinematics-overflow)
set_tests_properties(rmec_robot_supervision_cycle_kinematics-overflow PROPERTIES TIMEOUT 5)

add_executable(rmec_diagnostics_test rmec_diagnostics_test.c)
target_link_libraries(rmec_diagnostics_test PRIVATE rmec_middleware)
add_test(NAME rmec_diagnostics_fault_budget COMMAND rmec_diagnostics_test)

add_executable(rmec_task_services_test rmec_task_services_test.c)
target_include_directories(rmec_task_services_test PRIVATE topic_rtos_mock)
target_link_libraries(rmec_task_services_test PRIVATE rmec_middleware)
if(MSVC)
    target_compile_options(rmec_task_services_test PRIVATE /UNDEBUG)
else()
    target_compile_options(rmec_task_services_test PRIVATE -UNDEBUG)
endif()
add_test(NAME rmec_task_registry_notifications_events COMMAND rmec_task_services_test)

add_executable(rmec_peripheral_test rmec_peripheral_test.c
    "${PROJECT_SOURCE_DIR}/middleware/rmec_rs485_rx.c"
    "${PROJECT_SOURCE_DIR}/components/adc/rmec_adc.c"
    "${PROJECT_SOURCE_DIR}/platform/stm32h7/firmware/stm32h7_rs485.c")
target_include_directories(rmec_peripheral_test PRIVATE rs485_mock "${PROJECT_SOURCE_DIR}/components/adc"
    "${PROJECT_SOURCE_DIR}/components/rs485" "${PROJECT_SOURCE_DIR}/middleware"
    "${PROJECT_SOURCE_DIR}/components/system" "${PROJECT_SOURCE_DIR}/bsp/dmmc02")
add_test(NAME rmec_peripheral_adc_rs485 COMMAND rmec_peripheral_test)

add_executable(rmec_f407_adc_test stm32f407_adc_test.c
    "${f407_firmware}/stm32f407_adc.c")
target_include_directories(rmec_f407_adc_test PRIVATE board_c_adc_mock
    "${PROJECT_SOURCE_DIR}/components/adc" "${PROJECT_SOURCE_DIR}/components/system")
add_test(NAME rmec_board_c_adc_timeout_isolation COMMAND rmec_f407_adc_test)

add_executable(rmec_h723_adc_test stm32h7_adc_test.c
    "${dmmc02_firmware}/stm32h7_adc.c"
    "${PROJECT_SOURCE_DIR}/bsp/dmmc02/dmmc02_adc.c"
    "${PROJECT_SOURCE_DIR}/components/adc/rmec_adc.c"
    "${PROJECT_SOURCE_DIR}/tests/hardware/adc_observe.c")
target_compile_definitions(rmec_h723_adc_test PRIVATE STM32H723xx)
target_include_directories(rmec_h723_adc_test PRIVATE dmmc02_adc_mock
    "${PROJECT_SOURCE_DIR}/components/adc" "${PROJECT_SOURCE_DIR}/components/system")
foreach(suite IN ITEMS success calibration_timeout ready_timeout external_owner repeated_failures
    observe_retry observe_timeout observe_busy conversion_stop conversion_stop_timeout)
    add_test(NAME rmec_h723_adc_${suite} COMMAND rmec_h723_adc_test ${suite})
    set_tests_properties(rmec_h723_adc_${suite} PROPERTIES TIMEOUT 5)
endforeach()

add_executable(rmec_rs485_echo_test rmec_rs485_echo_test.c
    "${PROJECT_SOURCE_DIR}/tests/hardware/dmmc02_rs485_observe.c"
    "${PROJECT_SOURCE_DIR}/middleware/rmec_rs485_rx.c")
target_compile_definitions(rmec_rs485_echo_test PRIVATE RMEC_RS485_ECHO_BENCH)
target_include_directories(rmec_rs485_echo_test PRIVATE "${PROJECT_SOURCE_DIR}/components/rs485"
    "${PROJECT_SOURCE_DIR}/components/system" "${PROJECT_SOURCE_DIR}/bsp/dmmc02" "${PROJECT_SOURCE_DIR}/middleware")
add_test(NAME rmec_rs485_echo_fixture COMMAND rmec_rs485_echo_test)

add_executable(rmec_motor_test rmec_motor_test.c)
target_link_libraries(rmec_motor_test PRIVATE rmec_motor rmec_dji_motor)
add_test(NAME rmec_motor_abstraction COMMAND rmec_motor_test)

set(custom_motor_example_dir "${PROJECT_SOURCE_DIR}/application/custom_motor_example")
add_executable(rmec_custom_motor_test rmec_custom_motor_test.c "${custom_motor_example_dir}/custom_motor.c")
target_include_directories(rmec_custom_motor_test PRIVATE "${custom_motor_example_dir}")
target_link_libraries(rmec_custom_motor_test PRIVATE rmec_motor)
add_test(NAME rmec_custom_motor_backend COMMAND rmec_custom_motor_test)

add_executable(rmec_imu_test rmec_imu_test.c)
target_link_libraries(rmec_imu_test PRIVATE rmec_bmi088)
add_executable(rmec_wheeled_imu_test rmec_wheeled_imu_test.c)
target_include_directories(rmec_wheeled_imu_test PRIVATE topic_rtos_mock)
target_link_libraries(rmec_wheeled_imu_test PRIVATE rmec_bmi088 rmec_algorithms rmec_middleware)
add_test(NAME rmec_wheeled_imu_observer COMMAND rmec_wheeled_imu_test)
set_tests_properties(rmec_wheeled_imu_observer PROPERTIES TIMEOUT 5)
add_test(NAME rmec_imu_mount_freshness COMMAND rmec_imu_test)

add_executable(rmec_motor_supervision_test rmec_motor_supervision_test.c
    "${custom_motor_example_dir}/custom_motor.c")
target_include_directories(rmec_motor_supervision_test PRIVATE "${custom_motor_example_dir}")
target_link_libraries(rmec_motor_supervision_test PRIVATE rmec_motor_supervision rmec_motor rmec_dm_motor)
foreach(suite IN ITEMS states time_boundaries damiao encoder_pwm)
    add_test(NAME rmec_motor_supervision_${suite} COMMAND rmec_motor_supervision_test ${suite})
    set_tests_properties(rmec_motor_supervision_${suite} PROPERTIES TIMEOUT 5)
endforeach()

add_executable(rmec_m3508_bench_test rmec_m3508_bench_test.c)
target_include_directories(rmec_m3508_bench_test PRIVATE "${PROJECT_SOURCE_DIR}/tests/hardware")
target_link_libraries(rmec_m3508_bench_test PRIVATE rmec_motor rmec_dji_motor)
add_test(NAME rmec_m3508_one_shot COMMAND rmec_m3508_bench_test)

add_executable(rmec_m3508_12rpm_test rmec_m3508_bench_test.c)
target_include_directories(rmec_m3508_12rpm_test PRIVATE "${PROJECT_SOURCE_DIR}/tests/hardware")
target_compile_definitions(rmec_m3508_12rpm_test PRIVATE RMEC_M3508_12RPM)
target_link_libraries(rmec_m3508_12rpm_test PRIVATE rmec_motor rmec_dji_motor)
add_test(NAME rmec_m3508_12rpm_one_shot COMMAND rmec_m3508_12rpm_test)

add_executable(rmec_m3508_position_test rmec_m3508_position_test.c)
target_include_directories(rmec_m3508_position_test PRIVATE "${PROJECT_SOURCE_DIR}/tests/hardware")
target_compile_definitions(rmec_m3508_position_test PRIVATE RMEC_M3508_POSITION)
target_link_libraries(rmec_m3508_position_test PRIVATE rmec_motor rmec_dji_motor)
add_test(NAME rmec_m3508_position_one_shot COMMAND rmec_m3508_position_test)

add_executable(rmec_robot_tx_test rmec_robot_tx_test.c
    "${PROJECT_SOURCE_DIR}/components/can/rmec_can_instance.c")
target_include_directories(rmec_robot_tx_test PRIVATE "${PROJECT_SOURCE_DIR}/application/chassis"
    "${PROJECT_SOURCE_DIR}/components/can" "${PROJECT_SOURCE_DIR}/components/system")
if(MSVC AND CMAKE_C_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(rmec_robot_tx_test PRIVATE /experimental:c11atomics)
endif()
add_test(NAME rmec_robot_tx_freshness COMMAND rmec_robot_tx_test)

add_executable(rmec_dm_motor_test rmec_dm_motor_test.c)
target_link_libraries(rmec_dm_motor_test PRIVATE rmec_dm_motor)
add_test(NAME rmec_dm_motor_yuelu_profile COMMAND rmec_dm_motor_test)

function(add_robot_serial_test profile board platform)
    set(target rmec_robot_serial_${profile}_test)
    add_executable(${target} rmec_robot_serial_test.c
        "${PROJECT_SOURCE_DIR}/bsp/${board}/robot_inputs.c"
        "${PROJECT_SOURCE_DIR}/bsp/${board}/rmec_uart_async.c"
        "${PROJECT_SOURCE_DIR}/platform/${platform}/firmware/${platform}_uart_async.c"
        "${PROJECT_SOURCE_DIR}/application/chassis/robot_input.c"
        "${PROJECT_SOURCE_DIR}/application/chassis/robot_command.c"
        "${PROJECT_SOURCE_DIR}/application/chassis/robot_control.c"
        "${PROJECT_SOURCE_DIR}/application/chassis/rmec_chassis.c"
        "${PROJECT_SOURCE_DIR}/robots/wheeled/assembly.c"
        "${PROJECT_SOURCE_DIR}/robots/wheeled/assembly_${board}.c")
    if(board STREQUAL "board_c")
        target_sources(${target} PRIVATE uart_board_c/uart_board_c_test.c)
        target_include_directories(${target} PRIVATE uart_board_c)
        target_compile_definitions(${target} PRIVATE STM32F407xx)
    else()
        target_sources(${target} PRIVATE uart_dmmc02/adapter_backend_mock.c)
        target_include_directories(${target} PRIVATE uart_dmmc02/mock uart_board_c)
        target_compile_definitions(${target} PRIVATE RMEC_DMMC02_RTOS)
    endif()
    target_include_directories(${target} PRIVATE
        "${PROJECT_SOURCE_DIR}/platform/${platform}/firmware" "${PROJECT_SOURCE_DIR}/application/chassis"
        "${PROJECT_SOURCE_DIR}/middleware/message_center")
    target_link_libraries(${target} PRIVATE rmec_middleware rmec_dji_motor rmec_referee rmec_motor rmec_dbus rmec_uart_async)
    target_compile_definitions(${target} PRIVATE RMEC_ROBOT_SERIAL_HOST ${ARGN})
    add_test(NAME rmec_robot_serial_${profile} COMMAND ${target})
endfunction()
add_robot_serial_test(board_c board_c stm32f407)
add_robot_serial_test(dmmc02_default dmmc02 stm32h7
    EXPECTED_REFEREE_BAUD=115200U EXPECTED_REFEREE_BRR=556)
add_robot_serial_test(dmmc02_921600 dmmc02 stm32h7 RMEC_DMMC02_REFEREE_921600 RMEC_ROBOT_REFEREE_HIGH_RATE
    EXPECTED_REFEREE_BAUD=921600U EXPECTED_REFEREE_BRR=69)
add_subdirectory(uart_board_c)
add_subdirectory(uart_dmmc02)
add_subdirectory(topic_startup)

function(add_can_filter_test board platform profile)
    set(target rmec_can_filter_${board}_${profile})
    add_executable(${target} rmec_can_filter_test.c
        "${PROJECT_SOURCE_DIR}/application/can_bench/dm_listen.c"
        "${PROJECT_SOURCE_DIR}/bsp/${board}/${board}_can.c"
        "${PROJECT_SOURCE_DIR}/platform/${platform}/firmware/${platform}_can.c")
    target_include_directories(${target} PRIVATE can_filter_mock "${PROJECT_SOURCE_DIR}/application/can_bench")
    target_link_libraries(${target} PRIVATE rmec_dm_motor rmec_motor_supervision)
    target_compile_definitions(${target} PRIVATE ${ARGN})
    add_test(NAME ${target} COMMAND ${target})
endfunction()
add_can_filter_test(board_c stm32f407 dji RMEC_CAN_BENCH_BOARD_C)
add_can_filter_test(board_c stm32f407 loopback RMEC_CAN_BENCH_BOARD_C RMEC_CAN_INTERNAL_TEST)
add_can_filter_test(board_c stm32f407 dm RMEC_CAN_BENCH_BOARD_C RMEC_DM_LISTEN)
add_can_filter_test(dmmc02 stm32h7 dji)
add_can_filter_test(dmmc02 stm32h7 dm RMEC_DM_LISTEN)

add_executable(rmec_dm_listen_task_start_test
    ra04_can/dm_listen_task_start_test.c
    "${PROJECT_SOURCE_DIR}/application/can_bench/assembly.c"
    "${PROJECT_SOURCE_DIR}/application/can_bench/dm_listen.c"
    "${PROJECT_SOURCE_DIR}/application/can_bench/dm_listen_task.c")
target_include_directories(rmec_dm_listen_task_start_test PRIVATE
    ra04_can/task_mock "${PROJECT_SOURCE_DIR}/application/can_bench")
target_compile_definitions(rmec_dm_listen_task_start_test PRIVATE
    RMEC_CAN_BENCH_BOARD_C RMEC_DM_COMMAND_ID=49 RMEC_DM_FEEDBACK_ID=25
    RMEC_DM_POSITION_MAX=12.5 RMEC_DM_VELOCITY_MAX=45 RMEC_DM_TORQUE_MAX=18
    RMEC_DM_TIMEOUT_MS=20)
target_link_libraries(rmec_dm_listen_task_start_test PRIVATE rmec_dm_motor rmec_motor_supervision)
if(MSVC)
    target_compile_options(rmec_dm_listen_task_start_test PRIVATE /W4 /WX)
else()
    target_compile_options(rmec_dm_listen_task_start_test PRIVATE -Wall -Wextra -Werror)
endif()
add_test(NAME rmec_dm_listen_task_start COMMAND rmec_dm_listen_task_start_test)
set_tests_properties(rmec_dm_listen_task_start rmec_can_filter_dmmc02_dm PROPERTIES TIMEOUT 5)

foreach(ra04_suite IN ITEMS ra04_can ra04_rs485)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${ra04_suite}/CMakeLists.txt")
        add_subdirectory(${ra04_suite})
    endif()
endforeach()

add_executable(rmec_application_runtime_test rmec_application_runtime_test.c)
target_link_libraries(rmec_application_runtime_test PRIVATE rmec_application_runtime)
add_test(NAME rmec_application_runtime_safety COMMAND rmec_application_runtime_test)
set_tests_properties(rmec_application_runtime_safety PROPERTIES TIMEOUT 5)
