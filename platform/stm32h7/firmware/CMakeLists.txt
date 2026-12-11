include("${PROJECT_SOURCE_DIR}/tools/setup/dmmc02-deps.cmake")
set(deps "${rmec_h7_sdk}")
set(device "${deps}/device")
set(hal "${deps}/hal")
set(startup "${device}/Source/Templates/gcc/startup_stm32h723xx.s")
set(linker_script "${CMAKE_CURRENT_SOURCE_DIR}/stm32h723vg.ld")

option(RMEC_DMMC02_RTOS "Build the separate DM-MC02 FreeRTOS candidate" OFF)
option(RMEC_RS485_ECHO_BENCH "Enable the addressed RS485 acceptance fixture" OFF)
if(RMEC_RS485_ECHO_BENCH AND NOT RMEC_RS485_BENCH)
    message(FATAL_ERROR "RS485 echo needs the dedicated RS485 bench image")
endif()
option(RMEC_DMMC02_FPU_DIAGNOSTIC "Build the DM-MC02 FreeRTOS FPU diagnostic image" OFF)
option(RMEC_DMMC02_UART_DIAGNOSTIC "Build the separate DM-MC02 UART diagnostic image" OFF)
option(RMEC_DMMC02_GPIO_V1 "Use GPIO V1 for the DM-MC02 user key in a separate candidate" OFF)
option(RMEC_DMMC02_SPI_DIAGNOSTIC "Build the separate DM-MC02 SPI software candidate" OFF)
option(RMEC_DMMC02_BMI088_DIAGNOSTIC "Build the DM-MC02 RTOS BMI088 component diagnostic" OFF)
option(RMEC_BMI088_EXAMPLE "Build the shared BMI088 sampling example" OFF)
option(RMEC_SPI2_DMA_BENCH "Experimental H723 BMI088 DMA candidate" OFF)
if(RMEC_SPI2_DMA_BENCH AND NOT RMEC_BMI088_EXAMPLE)
    message(FATAL_ERROR "SPI2 DMA bench requires the BMI088 example")
endif()
if(RMEC_BMI088_EXAMPLE AND (NOT RMEC_DMMC02_RTOS OR RMEC_DMMC02_SPI_DIAGNOSTIC OR RMEC_DMMC02_BMI088_DIAGNOSTIC))
    message(FATAL_ERROR "The BMI088 example requires RTOS and exclusive ownership of SPI2")
endif()
if(RMEC_DMMC02_BMI088_DIAGNOSTIC AND (NOT RMEC_DMMC02_RTOS OR RMEC_DMMC02_SPI_DIAGNOSTIC))
    message(FATAL_ERROR "The BMI088 diagnostic requires RTOS and exclusive ownership of SPI2")
endif()
option(RMEC_DMMC02_PWM_DIAGNOSTIC "Build the separate DM-MC02 PWM candidate" OFF)
option(RMEC_DMMC02_I2C_V1 "Link the DM-MC02 I2C1 and I2C2 candidate" OFF)
option(RMEC_DMMC02_VL53L0X_DIAGNOSTIC "Build the diagnostic for an external VL53L0X on DM-MC02 I2C2" OFF)
if(RMEC_DMMC02_VL53L0X_DIAGNOSTIC)
    set(RMEC_DMMC02_I2C_V1 ON)
endif()
if(RMEC_DMMC02_FPU_DIAGNOSTIC AND NOT RMEC_DMMC02_RTOS)
    message(FATAL_ERROR "The FPU diagnostic requires RMEC_DMMC02_RTOS")
endif()
if(RMEC_DMMC02_UART_DIAGNOSTIC AND (RMEC_WHEELED_ROBOT OR "uart_async" IN_LIST RMEC_APPLICATION_COMPONENTS))
    message(FATAL_ERROR "The asynchronous referee input and UART diagnostic both own USART1")
endif()
option(RMEC_TOPIC_BOARD_BENCH "Build the dedicated two-subscriber Topic bench" OFF)
if(RMEC_TOPIC_BOARD_BENCH AND (NOT RMEC_DMMC02_RTOS OR RMEC_WHEELED_ROBOT OR
   RMEC_CAN_BENCH OR RMEC_RS485_BENCH OR RMEC_INFRA_BENCH OR RMEC_BMI088_EXAMPLE OR
   RMEC_DMMC02_FPU_DIAGNOSTIC OR RMEC_DMMC02_UART_DIAGNOSTIC OR
   RMEC_DMMC02_SPI_DIAGNOSTIC OR RMEC_DMMC02_BMI088_DIAGNOSTIC OR
   RMEC_DMMC02_PWM_DIAGNOSTIC OR RMEC_DMMC02_VL53L0X_DIAGNOSTIC))
    message(FATAL_ERROR "The Topic bench requires a dedicated DM-MC02 RTOS image")
endif()
if(RMEC_DMMC02_RTOS)
    set(target rmec_dmmc02_rtos)
    set(entry rtos/main.c)
    if(RMEC_DMMC02_FPU_DIAGNOSTIC)
        set(target rmec_dmmc02_rtos_fpu)
    endif()
else()
    set(target rmec_dmmc02_minimal)
    set(entry main.c)
endif()
if(RMEC_DMMC02_UART_DIAGNOSTIC)
    if(RMEC_DMMC02_FPU_DIAGNOSTIC)
        message(FATAL_ERROR "UART and FPU diagnostics use separate images")
    endif()
    string(APPEND target "_uart")
endif()
if(RMEC_DMMC02_GPIO_V1)
    string(APPEND target "_gpio")
endif()
if(RMEC_DMMC02_SPI_DIAGNOSTIC)
    string(APPEND target "_spi")
endif()
if(RMEC_DMMC02_BMI088_DIAGNOSTIC)
    string(APPEND target "_bmi088")
elseif(RMEC_BMI088_EXAMPLE)
    string(APPEND target "_bmi088_example")
endif()
if(RMEC_DMMC02_PWM_DIAGNOSTIC)
    string(APPEND target "_pwm")
endif()
if(RMEC_DMMC02_I2C_V1)
    string(APPEND target "_i2c")
endif()
if(RMEC_DMMC02_VL53L0X_DIAGNOSTIC)
    string(APPEND target "_vl53l0x")
endif()

if(RMEC_WHEELED_ROBOT AND RMEC_CAN_BENCH)
    message(FATAL_ERROR "Select exactly one application image: Robot or CAN bench")
endif()
if(RMEC_WHEELED_ROBOT)
    string(APPEND target "_robot")
elseif(RMEC_CAN_BENCH)
    string(APPEND target "_can_bench")
elseif(RMEC_TOPIC_BOARD_BENCH)
    string(APPEND target "_topic")
endif()
if(RMEC_CUSTOM_APPLICATION)
    string(APPEND target "_application")
endif()

add_subdirectory("${PROJECT_SOURCE_DIR}/components/system" "${PROJECT_BINARY_DIR}/components/system")
add_executable(${target}
    ${entry}
    dmmc02_context.c
    dmmc02_platform.c
    "${PROJECT_SOURCE_DIR}/bsp/dmmc02/dmmc02_gpio.c"
    "${startup}"
    "${device}/Source/Templates/system_stm32h7xx.c"
    "${hal}/Src/stm32h7xx_hal.c"
    "${hal}/Src/stm32h7xx_hal_cortex.c"
    "${hal}/Src/stm32h7xx_hal_gpio.c"
    "${hal}/Src/stm32h7xx_hal_rcc.c")
target_link_libraries(${target} PRIVATE rmec_system_core)
target_include_directories(${target} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/bsp/dmmc02")
target_include_directories(${target} SYSTEM PRIVATE
    "${deps}/cube/Drivers/CMSIS/Include" "${device}/Include" "${hal}/Inc")
target_compile_definitions(${target} PRIVATE STM32H723xx USE_HAL_DRIVER USER_VECT_TAB_ADDRESS)

set(cpu_flags -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard)
target_compile_options(rmec_system_core PRIVATE ${cpu_flags} -ffunction-sections -fdata-sections
    $<$<CONFIG:Debug>:-Og;-g3>)
target_compile_options(${target} PRIVATE ${cpu_flags}
    $<$<COMPILE_LANGUAGE:C>:-ffunction-sections;-fdata-sections;-Werror=implicit-function-declaration>
    $<$<CONFIG:Debug>:-Og;-g3>)
set_source_files_properties(${entry} dmmc02_platform.c dmmc02_context.c
    "${PROJECT_SOURCE_DIR}/bsp/dmmc02/dmmc02_gpio.c"
    PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
if(RMEC_DMMC02_RTOS)
    include(rtos/integration.cmake)
endif()
add_subdirectory("${PROJECT_SOURCE_DIR}/components/uart" "${PROJECT_BINARY_DIR}/components/uart" EXCLUDE_FROM_ALL)
if(RMEC_DMMC02_UART_DIAGNOSTIC)
    target_compile_options(rmec_uart PRIVATE ${cpu_flags} -ffunction-sections -fdata-sections -fstack-usage
        $<$<CONFIG:Debug>:-Og;-g3> $<$<CONFIG:Release>:-Os>)
    set(uart_sources stm32h7_uart.c
        "${PROJECT_SOURCE_DIR}/bsp/dmmc02/dmmc02_uart.c"
        "${PROJECT_SOURCE_DIR}/tests/hardware/dmmc02_uart_validation.c")
    set_source_files_properties(${uart_sources} PROPERTIES
        COMPILE_OPTIONS "-Wall;-Wextra;-Werror;-fstack-usage;$<$<CONFIG:Release>:-Os>")
    target_compile_definitions(${target} PRIVATE RMEC_DMMC02_UART_DIAGNOSTIC)
    target_sources(${target} PRIVATE ${uart_sources})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests/hardware")
    target_link_libraries(${target} PRIVATE rmec_uart)
elseif(RMEC_WHEELED_ROBOT OR "uart_async" IN_LIST RMEC_APPLICATION_COMPONENTS)
    target_compile_options(rmec_uart_async PRIVATE ${cpu_flags} -ffunction-sections -fdata-sections
        -fstack-usage $<$<CONFIG:Debug>:-Og;-g3> $<$<CONFIG:Release>:-Os>)
    set(uart_async_sources stm32h7_uart_async.c "${PROJECT_SOURCE_DIR}/bsp/dmmc02/rmec_uart_async.c")
    set_source_files_properties(${uart_async_sources} PROPERTIES
        COMPILE_OPTIONS "-Wall;-Wextra;-Werror;-fstack-usage;$<$<CONFIG:Release>:-Os>")
    target_sources(${target} PRIVATE ${uart_async_sources})
    target_link_libraries(${target} PRIVATE rmec_uart_async)
    if("uart_async" IN_LIST RMEC_APPLICATION_COMPONENTS)
        target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/bsp/dmmc02/robot_inputs.c")
        target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/bsp")
    endif()
endif()
if(RMEC_DMMC02_GPIO_V1)
    add_subdirectory("${PROJECT_SOURCE_DIR}/components/gpio" "${PROJECT_BINARY_DIR}/components/gpio")
    target_compile_options(rmec_gpio PRIVATE ${cpu_flags} -ffunction-sections -fdata-sections -fstack-usage
        $<$<CONFIG:Debug>:-Og;-g3> $<$<CONFIG:Release>:-Os>)
    set_source_files_properties(stm32h7_gpio.c PROPERTIES
        COMPILE_OPTIONS "-Wall;-Wextra;-Werror;-fstack-usage;$<$<CONFIG:Release>:-Os>")
    target_compile_definitions(${target} PRIVATE RMEC_DMMC02_GPIO_V1)
    target_sources(${target} PRIVATE stm32h7_gpio.c)
    target_link_libraries(${target} PRIVATE rmec_gpio)
endif()
if(RMEC_DMMC02_SPI_DIAGNOSTIC OR RMEC_DMMC02_BMI088_DIAGNOSTIC OR RMEC_BMI088_EXAMPLE OR
   "bmi088" IN_LIST RMEC_APPLICATION_COMPONENTS)
    add_subdirectory("${PROJECT_SOURCE_DIR}/components/spi" "${PROJECT_BINARY_DIR}/components/spi")
    target_compile_options(rmec_spi PRIVATE ${cpu_flags} -ffunction-sections -fdata-sections -fstack-usage
        $<$<CONFIG:Debug>:-Og;-g3> $<$<CONFIG:Release>:-Os>)
    set(spi_sources stm32h7_spi.c "${PROJECT_SOURCE_DIR}/bsp/dmmc02/dmmc02_spi.c")
    if(RMEC_DMMC02_SPI_DIAGNOSTIC)
        list(APPEND spi_sources "${PROJECT_SOURCE_DIR}/tests/hardware/dmmc02_spi_validation.c")
        target_compile_definitions(${target} PRIVATE RMEC_DMMC02_SPI_DIAGNOSTIC)
    else()
        add_subdirectory("${PROJECT_SOURCE_DIR}/components/bmi088" "${PROJECT_BINARY_DIR}/components/bmi088")
        target_compile_options(rmec_bmi088 PRIVATE ${cpu_flags} -ffunction-sections -fdata-sections
            -Wall -Wextra -Werror -fstack-usage)
        target_link_libraries(${target} PRIVATE rmec_bmi088)
        if(RMEC_BMI088_EXAMPLE)
            list(APPEND spi_sources "${PROJECT_SOURCE_DIR}/application/bmi088_example/bmi088_example.c"
                "${PROJECT_SOURCE_DIR}/bsp/dmmc02/dmmc02_bmi088.c")
            target_compile_definitions(${target} PRIVATE RMEC_BMI088_EXAMPLE)
            if(RMEC_SPI2_DMA_BENCH)
                target_compile_definitions(${target} PRIVATE RMEC_SPI2_DMA_BENCH)
            endif()
        elseif(RMEC_DMMC02_BMI088_DIAGNOSTIC)
            list(APPEND spi_sources "${PROJECT_SOURCE_DIR}/tests/hardware/bmi088_validation.c"
                "${PROJECT_SOURCE_DIR}/tests/hardware/dmmc02_bmi088_validation.c")
            target_compile_definitions(${target} PRIVATE RMEC_DMMC02_BMI088_DIAGNOSTIC)
        else()
            list(APPEND spi_sources "${PROJECT_SOURCE_DIR}/bsp/dmmc02/dmmc02_bmi088.c")
        endif()
    endif()
    set_source_files_properties(${spi_sources} PROPERTIES
        COMPILE_OPTIONS "-Wall;-Wextra;-Werror;-fstack-usage;$<$<CONFIG:Release>:-Os>")
    target_sources(${target} PRIVATE ${spi_sources})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests/hardware")
    target_link_libraries(${target} PRIVATE rmec_spi)
endif()
if(RMEC_DMMC02_PWM_DIAGNOSTIC)
    add_subdirectory("${PROJECT_SOURCE_DIR}/components/pwm" "${PROJECT_BINARY_DIR}/components/pwm")
    target_compile_options(rmec_pwm PRIVATE ${cpu_flags} -ffunction-sections -fdata-sections -fstack-usage
        $<$<CONFIG:Debug>:-Og;-g3> $<$<CONFIG:Release>:-Os>)
    set(pwm_sources stm32h7_pwm.c "${PROJECT_SOURCE_DIR}/bsp/dmmc02/dmmc02_pwm.c"
        "${PROJECT_SOURCE_DIR}/tests/hardware/dmmc02_pwm_validation.c")
    set_source_files_properties(${pwm_sources} PROPERTIES
        COMPILE_OPTIONS "-Wall;-Wextra;-Werror;-fstack-usage;$<$<CONFIG:Release>:-Os>")
    target_compile_definitions(${target} PRIVATE RMEC_DMMC02_PWM_DIAGNOSTIC)
    target_sources(${target} PRIVATE ${pwm_sources})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests/hardware")
    target_link_libraries(${target} PRIVATE rmec_pwm)
endif()
if(RMEC_DMMC02_I2C_V1 OR "i2c" IN_LIST RMEC_APPLICATION_COMPONENTS)
    add_subdirectory("${PROJECT_SOURCE_DIR}/components/i2c" "${PROJECT_BINARY_DIR}/components/i2c")
    target_compile_options(rmec_i2c PRIVATE ${cpu_flags} -ffunction-sections -fdata-sections
        -fstack-usage $<$<CONFIG:Debug>:-Og;-g3> $<$<CONFIG:Release>:-Os>)
    set(i2c_sources stm32h7_i2c.c "${PROJECT_SOURCE_DIR}/bsp/dmmc02/dmmc02_i2c.c")
    set_source_files_properties(${i2c_sources} PROPERTIES
        COMPILE_OPTIONS "-Wall;-Wextra;-Werror;-fstack-usage;$<$<CONFIG:Release>:-Os>")
    target_sources(${target} PRIVATE ${i2c_sources})
    target_link_libraries(${target} PRIVATE rmec_i2c)
    if(RMEC_DMMC02_I2C_V1)
        # Retain the BSP and public API for offline inspection without a boot call.
        target_link_options(${target} PRIVATE
            "LINKER:--undefined=dmmc02_i2c1,--undefined=dmmc02_i2c2,--undefined=rmec_i2c_init,--undefined=rmec_i2c_deinit,--undefined=rmec_i2c_transfer")
    endif()
endif()
if(RMEC_DMMC02_VL53L0X_DIAGNOSTIC)
    add_subdirectory("${PROJECT_SOURCE_DIR}/components/vl53l0x" "${PROJECT_BINARY_DIR}/components/vl53l0x")
    target_compile_options(rmec_vl53l0x PRIVATE ${cpu_flags} -ffunction-sections -fdata-sections
        -fstack-usage $<$<CONFIG:Debug>:-Og;-g3> $<$<CONFIG:Release>:-Os>)
    target_link_libraries(${target} PRIVATE rmec_vl53l0x)
    set(validation "${PROJECT_SOURCE_DIR}/tests/hardware/dmmc02_vl53l0x_validation.c")
    target_sources(${target} PRIVATE "${validation}")
    target_compile_definitions(${target} PRIVATE RMEC_DMMC02_VL53L0X_DIAGNOSTIC)
    set_source_files_properties("${validation}" PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror;-fstack-usage")
endif()
target_link_options(${target} PRIVATE ${cpu_flags} -nostartfiles
    -T "${linker_script}" "LINKER:--gc-sections,--fatal-warnings,--cref,-Map,${PROJECT_BINARY_DIR}/${target}.map")
set_target_properties(${target} PROPERTIES
    SUFFIX ".elf" RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}" LINK_DEPENDS "${linker_script}")

get_filename_component(gnu_bin "${CMAKE_C_COMPILER}" DIRECTORY)
find_program(arm_objcopy NAMES arm-none-eabi-objcopy PATHS "${gnu_bin}" NO_DEFAULT_PATH REQUIRED)
if(RMEC_CAN_BENCH OR RMEC_WHEELED_ROBOT OR "can" IN_LIST RMEC_APPLICATION_COMPONENTS)
    if(NOT RMEC_DMMC02_RTOS)
        message(FATAL_ERROR "The CAN application requires DM-MC02 FreeRTOS")
    endif()
    target_compile_definitions(${target} PRIVATE HAL_FDCAN_MODULE_ENABLED)
    target_sources(${target} PRIVATE stm32h7_can.c "${PROJECT_SOURCE_DIR}/bsp/dmmc02/dmmc02_can.c"
        "${hal}/Src/stm32h7xx_hal_fdcan.c")
    include("${PROJECT_SOURCE_DIR}/components/can/firmware.cmake" OPTIONAL)
    if(RMEC_WHEELED_ROBOT)
        set(robot_target ${target})
        include("${PROJECT_SOURCE_DIR}/robots/wheeled/firmware.cmake")
    elseif(RMEC_CAN_BENCH)
        set(bench_target ${target})
        include("${PROJECT_SOURCE_DIR}/application/can_bench/firmware.cmake")
    endif()
endif()

if(RMEC_ADC_BENCH OR RMEC_RS485_BENCH)
    if(RMEC_DMMC02_RTOS OR RMEC_CAN_BENCH OR RMEC_WHEELED_ROBOT OR RMEC_DMMC02_UART_DIAGNOSTIC OR RMEC_BMI088_EXAMPLE)
        message(FATAL_ERROR "Use a dedicated bare-metal peripheral candidate")
    endif()
endif()
if(RMEC_ADC_BENCH)
    target_compile_definitions(${target} PRIVATE RMEC_ADC_BENCH)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/components/adc")
    target_sources(${target} PRIVATE stm32h7_adc.c "${PROJECT_SOURCE_DIR}/bsp/dmmc02/dmmc02_adc.c"
        "${PROJECT_SOURCE_DIR}/components/adc/rmec_adc.c" "${PROJECT_SOURCE_DIR}/tests/hardware/adc_observe.c")
endif()
if(RMEC_RS485_BENCH)
    target_compile_definitions(${target} PRIVATE RMEC_RS485_BENCH)
    if(RMEC_RS485_ECHO_BENCH)
        target_compile_definitions(${target} PRIVATE RMEC_RS485_ECHO_BENCH)
    endif()
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/components/rs485"
        "${PROJECT_SOURCE_DIR}/middleware")
    target_sources(${target} PRIVATE stm32h7_rs485.c
        "${PROJECT_SOURCE_DIR}/bsp/dmmc02/dmmc02_rs485.c"
        "${PROJECT_SOURCE_DIR}/middleware/rmec_rs485_rx.c"
        "${PROJECT_SOURCE_DIR}/tests/hardware/dmmc02_rs485_observe.c")
    include("${PROJECT_SOURCE_DIR}/components/rs485/firmware.cmake" OPTIONAL)
elseif("rs485" IN_LIST RMEC_APPLICATION_COMPONENTS)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/components/rs485"
        "${PROJECT_SOURCE_DIR}/bsp/dmmc02" "${CMAKE_CURRENT_SOURCE_DIR}")
    target_sources(${target} PRIVATE stm32h7_rs485.c
        "${PROJECT_SOURCE_DIR}/bsp/dmmc02/dmmc02_rs485.c")
    include("${PROJECT_SOURCE_DIR}/components/rs485/firmware.cmake")
endif()
include("${PROJECT_SOURCE_DIR}/cmake/system-core-profile.cmake")
rmec_core_resolve_profile(${target} ${RMEC_TARGET})
if(RMEC_CUSTOM_APPLICATION)
    rmec_attach_custom_application(${target})
endif()
include("${PROJECT_SOURCE_DIR}/cmake/system-core-runtime.cmake")
rmec_core_configure_image(${target} "rtos/dmmc02_rtos.c" dmmc02 "${arm_objcopy}")
# Keep the existing convenience target for callers that request it explicitly.
add_custom_target(${target}_hex DEPENDS "${PROJECT_BINARY_DIR}/${target}.hex")
