include("${PROJECT_SOURCE_DIR}/tools/setup/dmmc02-freertos.cmake")
if(DEFINED FREERTOS_HEAP)
    message(FATAL_ERROR "Board C FreeRTOS requires static allocation")
endif()
set(FREERTOS_PORT GCC_ARM_CM4F)
add_library(freertos_config INTERFACE)
target_include_directories(freertos_config INTERFACE "${CMAKE_CURRENT_LIST_DIR}")
target_include_directories(freertos_config SYSTEM INTERFACE
    "${board_c_cmsis}/Include" "${board_c_cmsis}/Device/ST/STM32F4xx/Include")
target_compile_definitions(freertos_config INTERFACE STM32F407xx)
option(RMEC_CPU_PROFILE "Register and sample the RTOS task inventory" ON)
if(RMEC_CPU_PROFILE OR RMEC_INFRA_BENCH)
    target_compile_definitions(freertos_config INTERFACE RMEC_CPU_PROFILE)
    target_include_directories(${board_c_target} PRIVATE "${PROJECT_SOURCE_DIR}/middleware")
    target_sources(${board_c_target} PRIVATE "${PROJECT_SOURCE_DIR}/platform/rmec_cpu_profile.c")
endif()
if(RMEC_INFRA_BENCH)
    if(RMEC_CAN_BENCH OR RMEC_WHEELED_ROBOT OR RMEC_BMI088_EXAMPLE OR RMEC_BOARD_C_SENSOR_DIAGNOSTIC OR
       RMEC_DMMC02_UART_DIAGNOSTIC OR RMEC_DMMC02_VL53L0X_DIAGNOSTIC OR RMEC_DMMC02_FPU_DIAGNOSTIC)
        message(FATAL_ERROR "Use a dedicated infrastructure bench build")
    endif()
    target_compile_definitions(freertos_config INTERFACE RMEC_INFRA_BENCH)
    target_include_directories(${board_c_target} PRIVATE "${PROJECT_SOURCE_DIR}/middleware")
    target_sources(${board_c_target} PRIVATE "${PROJECT_SOURCE_DIR}/platform/rmec_infra_bench.c"
        "${PROJECT_SOURCE_DIR}/middleware/rmec_diagnostics.c"
        "${PROJECT_SOURCE_DIR}/middleware/rmec_isr_diagnostics.c")
    target_compile_definitions(${board_c_target} PRIVATE RMEC_DIAG_F407)
    target_sources(${board_c_target} PRIVATE "${board_c_hal}/Src/stm32f4xx_hal_gpio.c")
endif()
add_subdirectory("${rmec_freertos_source}" "${PROJECT_BINARY_DIR}/freertos-kernel")
foreach(kernel_target IN ITEMS freertos_kernel freertos_kernel_port)
    target_compile_options(${kernel_target} PRIVATE ${f407_cpu_flags} -ffunction-sections -fdata-sections)
endforeach()
target_compile_definitions(${board_c_target} PRIVATE RMEC_BOARD_C_RTOS)
target_sources(${board_c_target} PRIVATE rtos/board_c_rtos.c rtos/timebase_tim7.c rtos/fpu_check.S)
target_link_libraries(${board_c_target} PRIVATE freertos_kernel)
target_link_options(${board_c_target} PRIVATE "LINKER:-z,noexecstack")
foreach(rtos_target IN ITEMS ${board_c_target} freertos_kernel freertos_kernel_port)
    target_compile_options(${rtos_target} PRIVATE $<$<CONFIG:Debug>:-Og> $<$<CONFIG:Release>:-Os>)
endforeach()
if(RMEC_BOARD_C_SENSOR_DIAGNOSTIC OR RMEC_BMI088_EXAMPLE)
    set(board_c_components spi bmi088)
    if(RMEC_BOARD_C_SENSOR_DIAGNOSTIC)
        list(APPEND board_c_components ist8310 gpio uart pwm)
    endif()
    foreach(component IN LISTS board_c_components)
        add_subdirectory("${PROJECT_SOURCE_DIR}/components/${component}"
            "${PROJECT_BINARY_DIR}/components/${component}")
        target_compile_options(rmec_${component} PRIVATE ${f407_cpu_flags}
            -Os -ffunction-sections -fdata-sections -fstack-usage -Wall -Wextra -Werror)
        target_link_libraries(${board_c_target} PRIVATE rmec_${component})
    endforeach()
    target_include_directories(${board_c_target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_sources(${board_c_target} PRIVATE stm32f407_spi.c "${board_c_bsp}/board_c_spi.c")
endif()
if(RMEC_BMI088_EXAMPLE)
    target_compile_definitions(${board_c_target} PRIVATE RMEC_BMI088_EXAMPLE)
    target_sources(${board_c_target} PRIVATE "${PROJECT_SOURCE_DIR}/application/bmi088_example/bmi088_example.c"
        "${board_c_bsp}/board_c_bmi088.c")
elseif(RMEC_BOARD_C_SENSOR_DIAGNOSTIC)
    set(hardware_tests "${PROJECT_SOURCE_DIR}/tests/hardware")
    target_include_directories(${board_c_target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${hardware_tests}")
    target_compile_definitions(${board_c_target} PRIVATE RMEC_BOARD_C_SENSOR_DIAGNOSTIC)
    target_sources(${board_c_target} PRIVATE stm32f407_diagnostics.c stm32f407_board_io.c
        "${board_c_bsp}/board_c_io.c" "${board_c_hal}/Src/stm32f4xx_hal_gpio.c"
        "${board_c_bsp}/board_c_diagnostics.c"
        "${hardware_tests}/bmi088_validation.c" "${hardware_tests}/board_c_sensor_validation.c")
endif()

if(RMEC_TOPIC_BOARD_BENCH)
    if(RMEC_CAN_BENCH OR RMEC_WHEELED_ROBOT OR RMEC_INFRA_BENCH OR RMEC_BOARD_C_SENSOR_DIAGNOSTIC OR RMEC_BMI088_EXAMPLE)
        message(FATAL_ERROR "Use a dedicated non-actuator topic bench")
    endif()
    target_compile_definitions(${board_c_target} PRIVATE RMEC_TOPIC_BOARD_BENCH)
    target_include_directories(${board_c_target} PRIVATE "${PROJECT_SOURCE_DIR}/middleware"
        "${PROJECT_SOURCE_DIR}/application/chassis" "${PROJECT_SOURCE_DIR}/components/can"
        "${PROJECT_SOURCE_DIR}/components/dji_motor")
    target_sources(${board_c_target} PRIVATE
        "${PROJECT_SOURCE_DIR}/tests/hardware/board_c_topic_validation.c"
        "${PROJECT_SOURCE_DIR}/application/chassis/robot_diagnostics.c"
        "${PROJECT_SOURCE_DIR}/middleware/rmec_services.c"
        "${PROJECT_SOURCE_DIR}/middleware/rmec_diagnostics.c")
endif()
