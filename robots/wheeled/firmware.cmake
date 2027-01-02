target_compile_definitions(${robot_target} PRIVATE RMEC_WHEELED_ROBOT)
target_include_directories(${robot_target} PRIVATE "${PROJECT_SOURCE_DIR}/platform"
    "${PROJECT_SOURCE_DIR}/robots" "${PROJECT_SOURCE_DIR}/application/chassis"
    "${PROJECT_SOURCE_DIR}/components/can" "${PROJECT_SOURCE_DIR}/middleware/message_center")
if(RMEC_TARGET STREQUAL "dmmc02" AND RMEC_DMMC02_REFEREE_921600)
    target_compile_definitions(${robot_target} PRIVATE RMEC_DMMC02_REFEREE_921600)
endif()
option(RMEC_ROBOT_FIXTURE "Use the alternate assembly acceptance fixture" OFF)
if(RMEC_ROBOT_FIXTURE)
    target_compile_definitions(${robot_target} PRIVATE RMEC_ROBOT_FIXTURE)
endif()
option(RMEC_CAN_BENCH_ACTIVE "Enable TX for a confirmed isolated motor bench" OFF)
if(RMEC_CAN_BENCH_ACTIVE)
    target_compile_definitions(${robot_target} PRIVATE RMEC_CAN_BENCH_ACTIVE)
endif()
target_sources(${robot_target} PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/assembly.c"
    "${CMAKE_CURRENT_LIST_DIR}/assembly_${RMEC_TARGET}.c"
    "${PROJECT_SOURCE_DIR}/bsp/${RMEC_TARGET}/robot_inputs.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/rmec_chassis.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_task.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_supervision.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_diagnostics.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_input.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_command.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_control.c")
foreach(module IN ITEMS components/algorithms components/dbus components/referee components/dji_motor components/motor middleware)
    add_subdirectory("${PROJECT_SOURCE_DIR}/${module}" "${PROJECT_BINARY_DIR}/${module}")
endforeach()
target_link_libraries(${robot_target} PRIVATE rmec_middleware rmec_dji_motor rmec_dbus rmec_referee rmec_motor)
if(RMEC_BMI088_EXAMPLE)
    target_sources(${robot_target} PRIVATE "${PROJECT_SOURCE_DIR}/application/chassis/wheeled_imu.c")
    target_link_libraries(${robot_target} PRIVATE m)
endif()
add_library(rmec_robot_motor_supervision STATIC
    "${PROJECT_SOURCE_DIR}/middleware/rmec_motor_supervision.c")
target_include_directories(rmec_robot_motor_supervision PUBLIC "${PROJECT_SOURCE_DIR}/middleware"
    "${PROJECT_SOURCE_DIR}/components/system")
target_compile_features(rmec_robot_motor_supervision PUBLIC c_std_11)
if(RMEC_TARGET STREQUAL "board_c")
    target_compile_options(rmec_robot_motor_supervision PRIVATE ${f407_cpu_flags})
elseif(RMEC_TARGET STREQUAL "dmmc02")
    target_compile_options(rmec_robot_motor_supervision PRIVATE ${cpu_flags})
else()
    message(FATAL_ERROR "No Robot motor supervision ABI for ${RMEC_TARGET}")
endif()
target_compile_options(rmec_robot_motor_supervision PRIVATE -ffunction-sections -fdata-sections
    -Wall -Wextra -Werror -fstack-usage)
target_link_libraries(${robot_target} PRIVATE rmec_robot_motor_supervision)
set_property(SOURCE "${PROJECT_SOURCE_DIR}/application/chassis/robot_task.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_control.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_supervision.c"
    APPEND PROPERTY COMPILE_OPTIONS -fstack-usage)
foreach(module IN ITEMS rmec_dbus rmec_referee rmec_dji_motor rmec_middleware rmec_motor)
    target_compile_options(${module} PRIVATE $<TARGET_PROPERTY:${robot_target},COMPILE_OPTIONS>
        -ffunction-sections -fdata-sections)
endforeach()

if(RMEC_DMMC02_REFEREE_921600)
    # Limit optimized Debug code to byte handling. Keep the control task debuggable.
    set_property(SOURCE "${PROJECT_SOURCE_DIR}/application/chassis/robot_input.c"
        APPEND PROPERTY COMPILE_DEFINITIONS RMEC_ROBOT_REFEREE_HIGH_RATE)
    set_property(SOURCE "${PROJECT_SOURCE_DIR}/application/chassis/robot_input.c"
        APPEND PROPERTY COMPILE_OPTIONS "$<$<CONFIG:Debug>:-O3>")
    target_compile_options(rmec_referee PRIVATE "$<$<CONFIG:Debug>:-O3>")
endif()
