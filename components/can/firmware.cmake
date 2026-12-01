if(RMEC_TARGET STREQUAL "board_c")
    set(rmec_can_target ${board_c_target})
    set(rmec_can_bsp board_c)
else()
    set(rmec_can_target ${target})
    set(rmec_can_bsp dmmc02)
endif()
target_sources(${rmec_can_target} PRIVATE "${CMAKE_CURRENT_LIST_DIR}/rmec_can_instance.c")
target_include_directories(${rmec_can_target} PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/bsp/${rmec_can_bsp}")
target_compile_definitions(${rmec_can_target} PRIVATE RMEC_CAN_INSTANCE_ENABLED)
# Keep the BSP entry and its backend inspectable in V1 images without a boot-time call.
target_link_options(${rmec_can_target} PRIVATE
    "-Wl,--undefined=rmec_${rmec_can_bsp}_can1_binding"
    "-Wl,--undefined=rmec_can_instance_init,--undefined=rmec_can_instance_start,--undefined=rmec_can_instance_stop,--undefined=rmec_can_instance_deinit"
    "-Wl,--undefined=rmec_can_instance_submit,--undefined=rmec_can_instance_service,--undefined=rmec_can_instance_cancel,--undefined=rmec_can_instance_take_tx"
    "-Wl,--undefined=rmec_can_instance_receive,--undefined=rmec_can_instance_diagnostics")
