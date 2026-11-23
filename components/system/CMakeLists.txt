add_library(rmec_system_core STATIC
    rmec_board.c
    rmec_error.c
    rmec_system.c
    rmec_time.c)
target_include_directories(rmec_system_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

if(MSVC)
    target_compile_options(rmec_system_core PRIVATE /W4 /WX)
else()
    target_compile_options(rmec_system_core PRIVATE -Wall -Wextra -Werror)
endif()
