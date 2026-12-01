include("${PROJECT_SOURCE_DIR}/tools/setup/dmmc02-freertos.cmake")

if(DEFINED FREERTOS_HEAP)
    message(FATAL_ERROR "DM-MC02 FreeRTOS uses static allocation. Remove FREERTOS_HEAP.")
endif()
set(FREERTOS_PORT GCC_ARM_CM4F)
add_library(freertos_config INTERFACE)
target_include_directories(freertos_config INTERFACE "${CMAKE_CURRENT_LIST_DIR}")
target_include_directories(freertos_config SYSTEM INTERFACE
    "${deps}/cube/Drivers/CMSIS/Include" "${device}/Include")
target_compile_definitions(freertos_config INTERFACE STM32H723xx)
option(RMEC_CPU_PROFILE "Register and sample the RTOS task inventory" ON)
if(RMEC_CPU_PROFILE OR RMEC_INFRA_BENCH)
    target_compile_definitions(freertos_config INTERFACE RMEC_CPU_PROFILE)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/middleware")
    target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/platform/rmec_cpu_profile.c")
endif()
if(RMEC_INFRA_BENCH)
    if(RMEC_CAN_BENCH OR RMEC_WHEELED_ROBOT OR RMEC_BMI088_EXAMPLE OR RMEC_BOARD_C_SENSOR_DIAGNOSTIC OR
       RMEC_DMMC02_UART_DIAGNOSTIC OR RMEC_DMMC02_VL53L0X_DIAGNOSTIC OR RMEC_DMMC02_FPU_DIAGNOSTIC)
        message(FATAL_ERROR "Use a dedicated infrastructure bench build")
    endif()
    target_compile_definitions(freertos_config INTERFACE RMEC_INFRA_BENCH)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/middleware")
    target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/platform/rmec_infra_bench.c"
        "${PROJECT_SOURCE_DIR}/middleware/rmec_diagnostics.c"
        "${PROJECT_SOURCE_DIR}/middleware/rmec_isr_diagnostics.c")
endif()
add_subdirectory("${rmec_freertos_source}" "${PROJECT_BINARY_DIR}/freertos-kernel")
foreach(kernel_target IN ITEMS freertos_kernel freertos_kernel_port)
    target_compile_options(${kernel_target} PRIVATE ${cpu_flags}
        -ffunction-sections -fdata-sections $<$<CONFIG:Debug>:-Og;-g3>)
endforeach()

target_compile_definitions(${target} PRIVATE RMEC_DMMC02_RTOS)
target_sources(${target} PRIVATE rtos/dmmc02_hal_timebase_tim23.c rtos/dmmc02_rtos.c)
set_source_files_properties(rtos/dmmc02_hal_timebase_tim23.c rtos/dmmc02_rtos.c
    PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
if(RMEC_DMMC02_FPU_DIAGNOSTIC)
    target_compile_definitions(freertos_config INTERFACE RMEC_DMMC02_FPU_DIAGNOSTIC)
    target_sources(${target} PRIVATE rtos/fpu_diagnostic.c rtos/fpu_register_check.S)
    set_source_files_properties(rtos/fpu_diagnostic.c
        PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
    target_link_options(${target} PRIVATE "LINKER:-z,noexecstack")
endif()
if(RMEC_TOPIC_BOARD_BENCH)
    target_compile_definitions(${target} PRIVATE RMEC_TOPIC_BOARD_BENCH)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/middleware"
        "${PROJECT_SOURCE_DIR}/application/chassis" "${PROJECT_SOURCE_DIR}/components/can"
        "${PROJECT_SOURCE_DIR}/components/dji_motor")
    target_sources(${target} PRIVATE
        "${PROJECT_SOURCE_DIR}/tests/hardware/board_c_topic_validation.c"
        "${PROJECT_SOURCE_DIR}/application/chassis/robot_diagnostics.c"
        "${PROJECT_SOURCE_DIR}/middleware/rmec_services.c"
        "${PROJECT_SOURCE_DIR}/middleware/rmec_diagnostics.c")
endif()
target_link_libraries(${target} PRIVATE freertos_kernel)
