add_library(rmec_middleware STATIC
    rmec_common_services.c rmec_diagnostics.c rmec_isr_diagnostics.c rmec_task_registry.c)
include(motor_supervision.cmake)
target_include_directories(rmec_middleware PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
if(MSVC)
    target_compile_options(rmec_middleware PUBLIC /experimental:c11atomics)
endif()
