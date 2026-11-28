add_library(rmec_dji_motor STATIC rmec_dji_motor.c)
target_include_directories(rmec_dji_motor PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(rmec_dji_motor PUBLIC rmec_algorithms rmec_system_core)
target_include_directories(rmec_dji_motor PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../can")
