add_library(rmec_dm_motor STATIC rmec_dm_motor.c)
target_include_directories(rmec_dm_motor PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../can" "${CMAKE_CURRENT_SOURCE_DIR}/../system")
if(RMEC_TARGET STREQUAL "board_c")
    target_compile_options(rmec_dm_motor PRIVATE -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
        -ffunction-sections -fdata-sections)
elseif(RMEC_TARGET STREQUAL "dmmc02")
    target_compile_options(rmec_dm_motor PRIVATE -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard
        -ffunction-sections -fdata-sections)
endif()
