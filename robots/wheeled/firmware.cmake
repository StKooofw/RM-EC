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
    "${PROJECT_SOURCE_DIR}/bsp/${RMEC_TARGET}/robot_inputs.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/rmec_chassis.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_task.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_diagnostics.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_input.c"
    "${PROJECT_SOURCE_DIR}/application/chassis/robot_control.c")
foreach(module IN ITEMS components/algorithms components/dbus components/referee components/dji_motor components/motor middleware)
    add_subdirectory("${PROJECT_SOURCE_DIR}/${module}" "${PROJECT_BINARY_DIR}/${module}")
endforeach()
target_link_libraries(${robot_target} PRIVATE rmec_middleware rmec_dbus rmec_referee rmec_motor)
foreach(module IN ITEMS rmec_dbus rmec_referee rmec_dji_motor rmec_middleware rmec_motor)
    target_compile_options(${module} PRIVATE $<TARGET_PROPERTY:${robot_target},COMPILE_OPTIONS>
        -ffunction-sections -fdata-sections)
endforeach()
