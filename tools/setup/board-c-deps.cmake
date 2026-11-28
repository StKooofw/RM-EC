# Prepare the official Board C snapshot consumed by the existing firmware targets.
set(revision 59d12b1adcd321dbf1f9e9166aef5eb95ab657bf)
set(source "${CMAKE_CURRENT_LIST_DIR}/../../reference/board_c")
find_package(Git REQUIRED)
if(NOT EXISTS "${source}")
    execute_process(COMMAND "${GIT_EXECUTABLE}" init "${source}" COMMAND_ERROR_IS_FATAL ANY)
endif()
if(NOT EXISTS "${source}/.git")
    message(FATAL_ERROR "Board C reference directory exists without Git metadata: ${source}")
endif()
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${source}" rev-parse --verify --quiet HEAD
    OUTPUT_VARIABLE actual OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE result)
if(result EQUAL 1)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${source}" fetch --depth=1 --no-tags
        https://github.com/RoboMaster/Development-Board-C-Examples.git "${revision}"
        COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${source}" switch --detach FETCH_HEAD
        COMMAND_ERROR_IS_FATAL ANY)
    set(actual "${revision}")
elseif(NOT result EQUAL 0)
    message(FATAL_ERROR "Cannot determine the Board C reference revision")
endif()
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${source}" status --porcelain --untracked-files=all
    OUTPUT_VARIABLE changes OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
if(NOT actual STREQUAL revision OR NOT changes STREQUAL "")
    message(FATAL_ERROR "Board C reference must be clean at ${revision}")
endif()
message(STATUS "Board C reference ${revision}")
