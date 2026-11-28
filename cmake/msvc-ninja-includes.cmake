# Ninja compares /showIncludes output byte-for-byte. On a localized MSVC
# installation CMake's console-code-page conversion can change that prefix.
set(probe_dir "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/rmec-includes")
file(MAKE_DIRECTORY "${probe_dir}")
file(WRITE "${probe_dir}/probe.h" "\n")
file(WRITE "${probe_dir}/probe.c" "#include \"probe.h\"\n")
execute_process(
    COMMAND "${CMAKE_C_COMPILER}" /nologo /Zs /showIncludes probe.c
    WORKING_DIRECTORY "${probe_dir}"
    RESULT_VARIABLE probe_result
    OUTPUT_VARIABLE probe_output
    ERROR_VARIABLE probe_error
    ENCODING NONE)
if(NOT probe_result EQUAL 0 OR
   NOT "${probe_output}\n${probe_error}" MATCHES "(^|\n)([^\r\n]+:[ \t]+)([A-Za-z]:[/\\\\]|[/\\\\]{2})[^\r\n]*probe\\.h")
    message(FATAL_ERROR "Cannot identify MSVC /showIncludes prefix for Ninja: ${probe_output}${probe_error}")
endif()
set(CMAKE_CL_SHOWINCLUDES_PREFIX "${CMAKE_MATCH_2}")
