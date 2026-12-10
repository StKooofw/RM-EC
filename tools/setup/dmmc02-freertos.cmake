set(rmec_freertos_revision 89592801dd8b73329a7583719b7e3567b50910e5)
get_filename_component(rmec_root "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(rmec_freertos_source "${rmec_root}/out/deps/FreeRTOS-Kernel-${rmec_freertos_revision}")
find_package(Git REQUIRED)
set(rmec_freertos_git "${GIT_EXECUTABLE}")
if(CMAKE_HOST_WIN32)
    # The pinned tree contains paths that can exceed MAX_PATH in an extracted release.
    list(APPEND rmec_freertos_git -c core.longpaths=true)
endif()

if(CMAKE_SCRIPT_MODE_FILE)
    file(LOCK "${rmec_freertos_source}.lock" GUARD PROCESS TIMEOUT 30)
    if(NOT EXISTS "${rmec_freertos_source}")
        execute_process(COMMAND ${rmec_freertos_git} init "${rmec_freertos_source}"
            COMMAND_ERROR_IS_FATAL ANY)
    endif()
    if(EXISTS "${rmec_freertos_source}/.git")
        execute_process(COMMAND ${rmec_freertos_git} -C "${rmec_freertos_source}"
            rev-parse --verify --quiet HEAD OUTPUT_QUIET RESULT_VARIABLE head_result)
        # A failed acquisition can be retried while the checkout is empty.
        if(head_result EQUAL 1)
            file(GLOB cache_entries RELATIVE "${rmec_freertos_source}" "${rmec_freertos_source}/*")
            list(REMOVE_ITEM cache_entries ".git")
            if(cache_entries)
                message(FATAL_ERROR "Incomplete FreeRTOS cache has worktree files")
            endif()
            execute_process(COMMAND ${rmec_freertos_git} -C "${rmec_freertos_source}"
                fetch --no-tags --depth=1 https://github.com/FreeRTOS/FreeRTOS-Kernel.git
                "${rmec_freertos_revision}" COMMAND_ERROR_IS_FATAL ANY)
            execute_process(COMMAND ${rmec_freertos_git} -C "${rmec_freertos_source}"
                rev-parse FETCH_HEAD OUTPUT_VARIABLE fetched OUTPUT_STRIP_TRAILING_WHITESPACE
                COMMAND_ERROR_IS_FATAL ANY)
            if(NOT fetched STREQUAL rmec_freertos_revision)
                message(FATAL_ERROR "Unexpected FreeRTOS fetch revision: ${fetched}")
            endif()
            execute_process(COMMAND ${rmec_freertos_git} -C "${rmec_freertos_source}"
                switch --detach "${rmec_freertos_revision}" COMMAND_ERROR_IS_FATAL ANY)
        endif()
    endif()
endif()

if(NOT EXISTS "${rmec_freertos_source}/.git")
    message(FATAL_ERROR "FreeRTOS cache missing. Run cmake -P tools/setup/dmmc02-freertos.cmake")
endif()
execute_process(COMMAND ${rmec_freertos_git} --no-optional-locks -C "${rmec_freertos_source}"
    rev-parse HEAD OUTPUT_VARIABLE revision OUTPUT_STRIP_TRAILING_WHITESPACE
    COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND ${rmec_freertos_git} --no-optional-locks -C "${rmec_freertos_source}"
    status --porcelain --untracked-files=all OUTPUT_VARIABLE changes
    COMMAND_ERROR_IS_FATAL ANY)
if(NOT revision STREQUAL rmec_freertos_revision OR NOT changes STREQUAL "")
    message(FATAL_ERROR "FreeRTOS cache must be clean at ${rmec_freertos_revision}")
endif()
message(STATUS "FreeRTOS Kernel V11.3.3 (${revision})")
