execute_process(COMMAND "${CMAKE_COMMAND}" --preset "${preset}" -B "${build}"
    "-DRMEC_BOARD_C_${diagnostic}_DIAGNOSTIC=ON"
    WORKING_DIRECTORY "${source}" RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
if(NOT result STREQUAL "1" OR NOT error MATCHES "diagnostic console both[ \r\n]+own[ \r\n]+USART6")
    message(FATAL_ERROR "Expected USART6 ownership rejection, got ${result}\n${output}\n${error}")
endif()
