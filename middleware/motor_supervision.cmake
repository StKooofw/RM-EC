add_library(rmec_motor_supervision STATIC EXCLUDE_FROM_ALL
    "${CMAKE_CURRENT_LIST_DIR}/rmec_motor_supervision.c")
target_include_directories(rmec_motor_supervision PUBLIC "${CMAKE_CURRENT_LIST_DIR}"
    "${CMAKE_CURRENT_LIST_DIR}/../components/system")
target_compile_features(rmec_motor_supervision PUBLIC c_std_11)
