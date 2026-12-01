add_library(rmec_system_core STATIC
    rmec_board.c
    rmec_error.c
    rmec_system.c
    rmec_time.c)
target_include_directories(rmec_system_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

function(rmec_check_system_core_link_boundary)
    foreach(property IN ITEMS LINK_LIBRARIES INTERFACE_LINK_LIBRARIES INTERFACE_LINK_LIBRARIES_DIRECT)
        get_property(dependencies TARGET rmec_system_core PROPERTY "${property}")
        if(NOT "${dependencies}" STREQUAL "")
            message(FATAL_ERROR "rmec_system_core must not declare ${property}: ${dependencies}")
        endif()
    endforeach()
endfunction()

# Check after the enclosing project has assembled its firmware or test targets.
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL rmec_check_system_core_link_boundary)

if(MSVC)
    target_compile_options(rmec_system_core PRIVATE /W4 /WX)
else()
    target_compile_options(rmec_system_core PRIVATE -Wall -Wextra -Werror)
endif()
