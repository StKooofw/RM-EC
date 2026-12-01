add_library(rmec_system_core STATIC
    rmec_board.c
    rmec_error.c
    rmec_system.c
    rmec_time.c)
target_include_directories(rmec_system_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

# At generation time, even late deferred calls have updated the link properties.
# A valid target generates no file. A nonempty property makes CONDITION report the violation.
foreach(link_property IN ITEMS LINK_LIBRARIES INTERFACE_LINK_LIBRARIES INTERFACE_LINK_LIBRARIES_DIRECT)
    set(links "$<TARGET_PROPERTY:rmec_system_core,${link_property}>")
    set(violation "rmec_system_core must not declare ${link_property} (found '${links}')")
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/core-${link_property}-$<CONFIG>.stamp"
        CONTENT ""
        CONDITION "$<IF:$<STREQUAL:${links},>,0,${violation}>")
endforeach()

if(MSVC)
    target_compile_options(rmec_system_core PRIVATE /W4 /WX)
else()
    target_compile_options(rmec_system_core PRIVATE -Wall -Wextra -Werror)
endif()
