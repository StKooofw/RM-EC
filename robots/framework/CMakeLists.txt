add_library(rmec_application_runtime STATIC rmec_application_runtime.c)
target_include_directories(rmec_application_runtime PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${PROJECT_SOURCE_DIR}/components/system")
target_compile_features(rmec_application_runtime PUBLIC c_std_11)
if(MSVC)
    target_compile_options(rmec_application_runtime PRIVATE /W4 /WX)
else()
    target_compile_options(rmec_application_runtime PRIVATE -Wall -Wextra -Werror)
endif()
