add_library(rmec_referee STATIC rmec_referee.c)
target_include_directories(rmec_referee PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(rmec_referee PRIVATE rmec_algorithms)
