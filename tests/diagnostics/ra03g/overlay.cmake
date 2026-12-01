if(NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    return()
endif()

function(ra03g_configure)
    if(NOT RMEC_WHEELED_ROBOT OR RMEC_CAN_BENCH_ACTIVE)
        message(FATAL_ERROR "RA-03g requires a silent Robot preset")
    endif()
    if(RMEC_TARGET STREQUAL "board_c")
        set(target rmec_board_c_rtos_robot)
    elseif(RMEC_TARGET STREQUAL "dmmc02")
        set(target rmec_dmmc02_rtos_robot)
    else()
        message(FATAL_ERROR "RA-03g supports Board C and DM-MC02")
    endif()
    target_sources(${target} PRIVATE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/rx_probe.c")
    target_link_options(${target} PRIVATE
        -Wl,--wrap=rmec_robot_create_task
        -Wl,--wrap=rmec_uart_async_rx_drain
        -Wl,--wrap=rmec_referee_feed)
endfunction()

cmake_language(DEFER CALL ra03g_configure)
