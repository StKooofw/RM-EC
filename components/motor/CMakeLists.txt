add_library(rmec_motor STATIC rmec_motor.c)
target_include_directories(rmec_motor PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(rmec_motor PUBLIC rmec_algorithms rmec_system_core)
