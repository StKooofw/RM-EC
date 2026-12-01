target_sources(${target} PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/rmec_rs485_async.c"
    "${PROJECT_SOURCE_DIR}/platform/stm32h7/firmware/stm32h7_rs485.async.c")

# Keep the callable candidate in the V1 bench images while their entry points
# continue to select V1. Linker roots create no calls or hardware side effects.
foreach(entry IN ITEMS dmmc02_rs485_p4_init rmec_rs485_async_start rmec_rs485_async_stop
        rmec_rs485_async_recover_quiesce rmec_rs485_async_deinit rmec_rs485_async_submit
        rmec_rs485_async_service rmec_rs485_async_cancel rmec_rs485_async_take_result
        rmec_rs485_async_receive)
    target_link_options(${target} PRIVATE "LINKER:--undefined=${entry}")
endforeach()
