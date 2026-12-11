set(board_c_reference "${PROJECT_SOURCE_DIR}/reference/board_c/11.ist8310")
set(board_c_cmsis "${board_c_reference}/Drivers/CMSIS")
set(board_c_hal "${board_c_reference}/Drivers/STM32F4xx_HAL_Driver")
if(NOT EXISTS "${board_c_cmsis}/Device/ST/STM32F4xx/Include/stm32f407xx.h")
    message(FATAL_ERROR "Board C dependencies missing. Run cmake -P tools/setup/board-c-deps.cmake")
endif()

add_subdirectory("${PROJECT_SOURCE_DIR}/components/system" "${PROJECT_BINARY_DIR}/components/system")
add_subdirectory("${PROJECT_SOURCE_DIR}/components/i2c" "${PROJECT_BINARY_DIR}/components/i2c")

set(f407_cpu_flags -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
set(board_c_bsp "${PROJECT_SOURCE_DIR}/bsp/board_c")
add_library(rmec_board_c_i2c STATIC stm32f407_i2c.c "${board_c_bsp}/board_c_i2c.c")
target_include_directories(rmec_board_c_i2c PUBLIC "${board_c_bsp}" PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(rmec_board_c_i2c SYSTEM PRIVATE
    "${board_c_cmsis}/Include" "${board_c_cmsis}/Device/ST/STM32F4xx/Include")
target_compile_definitions(rmec_board_c_i2c PRIVATE STM32F407xx)
target_link_libraries(rmec_board_c_i2c PUBLIC rmec_i2c)
foreach(target IN ITEMS rmec_system_core rmec_i2c rmec_board_c_i2c)
    target_compile_options(${target} PRIVATE ${f407_cpu_flags}
        -ffunction-sections -fdata-sections -fstack-usage -Wall -Wextra -Werror)
endforeach()

option(RMEC_BOARD_C_IST8310_DIAGNOSTIC "Enable the separate IST8310 diagnostic image" OFF)
option(RMEC_BOARD_C_RTOS "Build the separate Board C static FreeRTOS image" OFF)
option(RMEC_BOARD_C_SENSOR_DIAGNOSTIC "Enable the separate RTOS sensor diagnostic" OFF)
option(RMEC_BOARD_C_RGB_DIAGNOSTIC "Build the dedicated bare-metal RGB PWM diagnostic" OFF)
option(RMEC_BMI088_EXAMPLE "Build the shared BMI088 sampling example" OFF)
if(RMEC_BOARD_C_RGB_DIAGNOSTIC AND (RMEC_BOARD_C_RTOS OR RMEC_BOARD_C_IST8310_DIAGNOSTIC OR RMEC_ADC_BENCH))
    message(FATAL_ERROR "Use a dedicated bare-metal Board C RGB diagnostic")
endif()
if(RMEC_WHEELED_ROBOT AND (RMEC_BOARD_C_SENSOR_DIAGNOSTIC OR RMEC_BOARD_C_IST8310_DIAGNOSTIC))
    message(FATAL_ERROR "The wheeled robot referee input and Board C diagnostic console both own USART6")
endif()
if(RMEC_BMI088_EXAMPLE AND (NOT RMEC_BOARD_C_RTOS OR RMEC_BOARD_C_SENSOR_DIAGNOSTIC))
    message(FATAL_ERROR "The BMI088 example requires RTOS and exclusive ownership of SPI1")
endif()
if(RMEC_BOARD_C_SENSOR_DIAGNOSTIC AND NOT RMEC_BOARD_C_RTOS)
    message(FATAL_ERROR "Board C sensor diagnostic requires FreeRTOS")
endif()
set(board_c_target rmec_board_c_readiness)
if(RMEC_BOARD_C_RTOS AND RMEC_BOARD_C_IST8310_DIAGNOSTIC)
    message(FATAL_ERROR "The legacy IST8310 image requires bare metal")
elseif(RMEC_BOARD_C_RTOS)
    set(board_c_target rmec_board_c_rtos)
    if(RMEC_BOARD_C_SENSOR_DIAGNOSTIC)
        string(APPEND board_c_target "_sensors")
    elseif(RMEC_BMI088_EXAMPLE)
        string(APPEND board_c_target "_bmi088_example")
    endif()
elseif(RMEC_BOARD_C_IST8310_DIAGNOSTIC)
    set(board_c_uart_hal "${PROJECT_SOURCE_DIR}/reference/board_c/8.USART_receive_and_send/Drivers/STM32F4xx_HAL_Driver")
    set(board_c_target rmec_board_c_ist8310)
elseif(RMEC_BOARD_C_RGB_DIAGNOSTIC)
    set(board_c_target rmec_board_c_rgb)
endif()
if(RMEC_WHEELED_ROBOT)
    string(APPEND board_c_target "_robot")
elseif(RMEC_CAN_BENCH)
    string(APPEND board_c_target "_can_bench")
endif()
if(RMEC_CUSTOM_APPLICATION)
    string(APPEND board_c_target "_application")
endif()
set(board_c_linker "${CMAKE_CURRENT_SOURCE_DIR}/stm32f407ig.ld")
add_executable(${board_c_target} main.c startup_stm32f407xx.s
    "${board_c_reference}/Src/system_stm32f4xx.c"
    "${board_c_hal}/Src/stm32f4xx_hal.c"
    "${board_c_hal}/Src/stm32f4xx_hal_cortex.c"
    "${board_c_hal}/Src/stm32f4xx_hal_rcc.c")
set_target_properties(${board_c_target} PROPERTIES SUFFIX ".elf" LINK_DEPENDS "${board_c_linker}")
target_include_directories(${board_c_target} SYSTEM PRIVATE
    "${board_c_cmsis}/Include" "${board_c_cmsis}/Device/ST/STM32F4xx/Include"
    "${board_c_hal}/Inc" "${board_c_reference}/Inc")
target_compile_definitions(${board_c_target} PRIVATE STM32F407xx USE_HAL_DRIVER HSE_VALUE=12000000U)
target_compile_options(${board_c_target} PRIVATE ${f407_cpu_flags}
    -ffunction-sections -fdata-sections -Wall -Wextra -Werror)
target_link_libraries(${board_c_target} PRIVATE rmec_board_c_i2c)
if(RMEC_BOARD_C_RTOS)
    include(rtos/integration.cmake)
endif()
if(RMEC_WHEELED_ROBOT OR "uart_async" IN_LIST RMEC_APPLICATION_COMPONENTS)
    if(NOT TARGET rmec_uart_async)
        add_subdirectory("${PROJECT_SOURCE_DIR}/components/uart" "${PROJECT_BINARY_DIR}/components/uart")
    endif()
    target_compile_options(rmec_uart_async PRIVATE ${f407_cpu_flags} -ffunction-sections -fdata-sections)
    target_include_directories(${board_c_target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_sources(${board_c_target} PRIVATE stm32f407_uart_async.c "${board_c_bsp}/rmec_uart_async.c")
    target_link_libraries(${board_c_target} PRIVATE rmec_uart_async)
    if("uart_async" IN_LIST RMEC_APPLICATION_COMPONENTS)
        target_sources(${board_c_target} PRIVATE "${board_c_bsp}/robot_inputs.c")
        target_include_directories(${board_c_target} PRIVATE "${PROJECT_SOURCE_DIR}/bsp")
    endif()
endif()
if(RMEC_BOARD_C_IST8310_DIAGNOSTIC)
    add_subdirectory("${PROJECT_SOURCE_DIR}/components/ist8310" "${PROJECT_BINARY_DIR}/components/ist8310")
    target_compile_options(rmec_ist8310 PRIVATE ${f407_cpu_flags} -ffunction-sections -fdata-sections)
    target_link_libraries(${board_c_target} PRIVATE rmec_ist8310)
    target_compile_definitions(${board_c_target} PRIVATE RMEC_BOARD_C_IST8310_DIAGNOSTIC HAL_UART_MODULE_ENABLED)
    target_include_directories(${board_c_target} SYSTEM PRIVATE "${board_c_uart_hal}/Inc")
    target_sources(${board_c_target} PRIVATE ist8310_diagnostic.c
        "${board_c_hal}/Src/stm32f4xx_hal_gpio.c"
        "${board_c_uart_hal}/Src/stm32f4xx_hal_uart.c")
endif()
target_link_options(${board_c_target} PRIVATE ${f407_cpu_flags} -nostartfiles
    "-T${board_c_linker}" -Wl,--gc-sections,--no-undefined
    "-Wl,-Map=$<TARGET_FILE_DIR:${board_c_target}>/${board_c_target}.map"
    -Wl,--cref
    # Keep the I2C API and binding in the ELF for inspection while boot leaves I2C disabled.
    -Wl,--undefined=board_c_i2c3,--undefined=rmec_i2c_init,--undefined=rmec_i2c_deinit,--undefined=rmec_i2c_transfer)
if(RMEC_CAN_BENCH OR RMEC_WHEELED_ROBOT OR RMEC_CAN_INTERNAL_TEST OR RMEC_CAN_CAPTURE OR RMEC_M3508_ONCE OR
   "can" IN_LIST RMEC_APPLICATION_COMPONENTS)
    if(NOT RMEC_BOARD_C_RTOS)
        message(FATAL_ERROR "The CAN application requires Board C FreeRTOS")
    endif()
    set(can_hal "${PROJECT_SOURCE_DIR}/reference/board_c/14.CAN/Drivers/STM32F4xx_HAL_Driver")
    target_include_directories(${board_c_target} SYSTEM PRIVATE "${can_hal}/Inc")
    target_compile_definitions(${board_c_target} PRIVATE HAL_CAN_MODULE_ENABLED)
    if(NOT RMEC_CUSTOM_APPLICATION)
        target_compile_definitions(${board_c_target} PRIVATE RMEC_CAN_BENCH_BOARD_C)
    endif()
    target_sources(${board_c_target} PRIVATE stm32f407_can.c "${board_c_bsp}/board_c_can.c"
        "${board_c_hal}/Src/stm32f4xx_hal_gpio.c" "${can_hal}/Src/stm32f4xx_hal_can.c")
    include("${PROJECT_SOURCE_DIR}/components/can/firmware.cmake" OPTIONAL)
    if(RMEC_M3508_ONCE)
        if(RMEC_CAN_CAPTURE OR RMEC_CAN_INTERNAL_TEST OR RMEC_CAN_BENCH OR RMEC_WHEELED_ROBOT OR RMEC_BMI088_EXAMPLE OR RMEC_TOPIC_BOARD_BENCH OR RMEC_INFRA_BENCH OR RMEC_BOARD_C_SENSOR_DIAGNOSTIC)
            message(FATAL_ERROR "Use a dedicated single-motor candidate")
        endif()
        target_compile_definitions(${board_c_target} PRIVATE RMEC_M3508_ONCE)
        if(RMEC_M3508_DROP)
            if(NOT RMEC_M3508_12RPM OR RMEC_M3508_POSITION)
                message(FATAL_ERROR "Feedback dropout requires the dedicated 12 RPM speed candidate")
            endif()
            target_compile_definitions(${board_c_target} PRIVATE RMEC_M3508_DROP)
        endif()
        if(RMEC_M3508_POSITION)
            target_compile_definitions(${board_c_target} PRIVATE RMEC_M3508_POSITION)
        elseif(RMEC_M3508_12RPM)
            target_compile_definitions(${board_c_target} PRIVATE RMEC_M3508_12RPM)
        endif()
        target_include_directories(${board_c_target} PRIVATE "${PROJECT_SOURCE_DIR}/components/can"
            "${PROJECT_SOURCE_DIR}/components/dji_motor" "${PROJECT_SOURCE_DIR}/components/motor"
            "${PROJECT_SOURCE_DIR}/components/algorithms")
        target_sources(${board_c_target} PRIVATE "${PROJECT_SOURCE_DIR}/tests/hardware/board_c_m3508_once.c"
            "${PROJECT_SOURCE_DIR}/components/dji_motor/rmec_dji_motor.c"
            "${PROJECT_SOURCE_DIR}/components/motor/rmec_motor.c")
    elseif(RMEC_CAN_CAPTURE)
        if(RMEC_CAN_INTERNAL_TEST OR RMEC_CAN_BENCH OR RMEC_WHEELED_ROBOT OR RMEC_BMI088_EXAMPLE OR RMEC_TOPIC_BOARD_BENCH OR RMEC_INFRA_BENCH OR RMEC_BOARD_C_SENSOR_DIAGNOSTIC)
            message(FATAL_ERROR "Use a dedicated CAN receive candidate")
        endif()
        target_compile_definitions(${board_c_target} PRIVATE RMEC_CAN_CAPTURE)
        target_include_directories(${board_c_target} PRIVATE "${PROJECT_SOURCE_DIR}/components/can"
            "${PROJECT_SOURCE_DIR}/components/dji_motor")
        target_sources(${board_c_target} PRIVATE "${PROJECT_SOURCE_DIR}/tests/hardware/board_c_can_capture.c"
            "${PROJECT_SOURCE_DIR}/components/dji_motor/rmec_dji_motor.c")
        if(RMEC_CAN_MOTOR_DROP)
            target_compile_definitions(${board_c_target} PRIVATE RMEC_CAN_MOTOR_DROP)
            foreach(module IN ITEMS gpio uart pwm motor algorithms)
                target_include_directories(${board_c_target} PRIVATE "${PROJECT_SOURCE_DIR}/components/${module}")
            endforeach()
            target_include_directories(${board_c_target} PRIVATE "${PROJECT_SOURCE_DIR}/middleware" "${CMAKE_CURRENT_SOURCE_DIR}")
            target_sources(${board_c_target} PRIVATE stm32f407_board_io.c "${board_c_bsp}/board_c_io.c"
                "${PROJECT_SOURCE_DIR}/components/gpio/rmec_gpio.c"
                "${PROJECT_SOURCE_DIR}/components/uart/rmec_uart.c"
                "${PROJECT_SOURCE_DIR}/components/pwm/rmec_pwm.c"
                "${PROJECT_SOURCE_DIR}/components/motor/rmec_motor.c"
                "${PROJECT_SOURCE_DIR}/middleware/rmec_common_services.c"
                "${PROJECT_SOURCE_DIR}/middleware/rmec_services.c")
        endif()
    elseif(RMEC_CAN_INTERNAL_TEST)
        if(RMEC_CAN_BENCH OR RMEC_WHEELED_ROBOT OR RMEC_BMI088_EXAMPLE OR RMEC_TOPIC_BOARD_BENCH OR RMEC_INFRA_BENCH OR RMEC_BOARD_C_SENSOR_DIAGNOSTIC)
            message(FATAL_ERROR "Use a dedicated internal CAN test image")
        endif()
        target_compile_definitions(${board_c_target} PRIVATE RMEC_CAN_INTERNAL_TEST)
        target_include_directories(${board_c_target} PRIVATE "${PROJECT_SOURCE_DIR}/components/can")
        if(RMEC_CAN_MOTOR_CHAIN)
            target_compile_definitions(${board_c_target} PRIVATE RMEC_ASSEMBLY_HOST)
            target_include_directories(${board_c_target} PRIVATE
                "${PROJECT_SOURCE_DIR}/application/chassis" "${PROJECT_SOURCE_DIR}/middleware/message_center")
            foreach(module IN ITEMS components/algorithms components/dbus components/referee components/dji_motor components/motor middleware)
                add_subdirectory("${PROJECT_SOURCE_DIR}/${module}" "${PROJECT_BINARY_DIR}/${module}")
            endforeach()
            foreach(module IN ITEMS rmec_dbus rmec_referee rmec_dji_motor rmec_motor rmec_middleware)
                target_compile_options(${module} PRIVATE ${f407_cpu_flags} -Os -ffunction-sections -fdata-sections)
            endforeach()
            target_link_libraries(${board_c_target} PRIVATE rmec_middleware rmec_dji_motor rmec_dbus rmec_referee rmec_motor)
            target_sources(${board_c_target} PRIVATE
                "${PROJECT_SOURCE_DIR}/tests/hardware/board_c_can_motor_chain.c"
                "${PROJECT_SOURCE_DIR}/robots/wheeled/assembly.c"
                "${PROJECT_SOURCE_DIR}/application/chassis/robot_command.c"
                "${PROJECT_SOURCE_DIR}/application/chassis/robot_control.c"
                "${PROJECT_SOURCE_DIR}/application/chassis/rmec_chassis.c"
                "${PROJECT_SOURCE_DIR}/application/chassis/robot_diagnostics.c")
        else()
            target_sources(${board_c_target} PRIVATE "${PROJECT_SOURCE_DIR}/tests/hardware/board_c_can_internal.c")
        endif()
    elseif(RMEC_WHEELED_ROBOT)
        set(robot_target ${board_c_target})
        include("${PROJECT_SOURCE_DIR}/robots/wheeled/firmware.cmake")
    elseif(RMEC_CAN_BENCH)
        set(bench_target ${board_c_target})
        include("${PROJECT_SOURCE_DIR}/application/can_bench/firmware.cmake")
    endif()
endif()

if(RMEC_ADC_BENCH)
    if(RMEC_BOARD_C_RTOS OR RMEC_BOARD_C_IST8310_DIAGNOSTIC)
        message(FATAL_ERROR "Use a dedicated bare-metal ADC candidate")
    endif()
    target_compile_definitions(${board_c_target} PRIVATE RMEC_ADC_BENCH)
    target_include_directories(${board_c_target} PRIVATE "${PROJECT_SOURCE_DIR}/components/adc")
    target_sources(${board_c_target} PRIVATE stm32f407_adc.c "${board_c_bsp}/board_c_adc.c"
        "${PROJECT_SOURCE_DIR}/components/adc/rmec_adc.c" "${PROJECT_SOURCE_DIR}/tests/hardware/adc_observe.c")
endif()
if(RMEC_BOARD_C_RGB_DIAGNOSTIC)
    add_subdirectory("${PROJECT_SOURCE_DIR}/components/pwm" "${PROJECT_BINARY_DIR}/components/pwm")
    target_compile_options(rmec_pwm PRIVATE ${f407_cpu_flags} -ffunction-sections -fdata-sections)
    target_compile_definitions(${board_c_target} PRIVATE RMEC_BOARD_C_RGB_DIAGNOSTIC)
    target_include_directories(${board_c_target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
        "${PROJECT_SOURCE_DIR}/components/gpio" "${PROJECT_SOURCE_DIR}/components/uart"
        "${PROJECT_SOURCE_DIR}/tests/hardware")
    target_sources(${board_c_target} PRIVATE stm32f407_board_io.c "${board_c_bsp}/board_c_io.c"
        "${board_c_hal}/Src/stm32f4xx_hal_gpio.c"
        "${PROJECT_SOURCE_DIR}/tests/hardware/board_c_rgb_observe.c")
    target_link_libraries(${board_c_target} PRIVATE rmec_pwm)
endif()
include("${PROJECT_SOURCE_DIR}/cmake/system-core-profile.cmake")
rmec_core_resolve_profile(${board_c_target} ${RMEC_TARGET})
if(RMEC_CUSTOM_APPLICATION)
    rmec_attach_custom_application(${board_c_target})
endif()
include("${PROJECT_SOURCE_DIR}/cmake/system-core-runtime.cmake")
rmec_core_configure_image(${board_c_target} "rtos/board_c_rtos.c" board_c "${CMAKE_OBJCOPY}")
