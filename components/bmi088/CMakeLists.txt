add_library(rmec_bmi088 STATIC rmec_bmi088.c rmec_bmi088_port.c rmec_imu.c)
target_include_directories(rmec_bmi088 PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(rmec_bmi088 PUBLIC rmec_system_core)
