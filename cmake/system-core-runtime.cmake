include_guard(GLOBAL)

function(rmec_core_configure_image image source board objcopy)
    get_property(mode GLOBAL PROPERTY RMEC_SYSTEM_CORE_MODE)
    if(NOT mode)
        message(FATAL_ERROR "System Core profile must be resolved before runtime integration")
    endif()
    get_target_property(image_dir ${image} RUNTIME_OUTPUT_DIRECTORY)
    if(NOT image_dir)
        set(image_dir "${CMAKE_CURRENT_BINARY_DIR}")
    endif()
    set(map "${image_dir}/${image}.map")
    set(hex "${image_dir}/${image}.hex")
    if(NOT mode STREQUAL "isolated")
        add_custom_command(TARGET ${image} POST_BUILD
            COMMAND "${objcopy}" -O ihex "$<TARGET_FILE:${image}>" "${hex}"
            BYPRODUCTS "${hex}" "${map}"
            VERBATIM)
        return()
    endif()
    get_target_property(sources "${image}" SOURCES)
    set(runtime_sources)
    set(image_sources)
    foreach(item IN LISTS sources)
        if(IS_ABSOLUTE "${item}")
            set(absolute "${item}")
        else()
            get_filename_component(absolute "${item}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
        endif()
        if(absolute STREQUAL "${CMAKE_CURRENT_SOURCE_DIR}/${source}")
            list(APPEND runtime_sources "${item}")
        else()
            list(APPEND image_sources "${item}")
        endif()
    endforeach()
    list(LENGTH runtime_sources runtime_source_count)
    if(NOT runtime_source_count EQUAL 1)
        message(FATAL_ERROR "Profile requires one RTOS runtime source ${source}, found=${runtime_sources}")
    endif()
    set_property(TARGET "${image}" PROPERTY SOURCES "${image_sources}")

    if(board STREQUAL "board_c")
        set(runtime_target rmec_board_c_rtos_runtime)
        add_library(${runtime_target} OBJECT "${source}")
        set(includes "${PROJECT_SOURCE_DIR}/platform/stm32f407/firmware"
            "${PROJECT_SOURCE_DIR}/platform/stm32f407/firmware/rtos" "${PROJECT_SOURCE_DIR}/bsp/board_c"
            "${PROJECT_SOURCE_DIR}/components/system" "${rmec_freertos_source}/include"
            "${rmec_freertos_source}/portable/GCC/ARM_CM4F" "${board_c_cmsis}/Include"
            "${board_c_cmsis}/Device/ST/STM32F4xx/Include" "${board_c_hal}/Inc" "${board_c_reference}/Inc")
        if(RMEC_CAN_BENCH OR RMEC_WHEELED_ROBOT)
            list(APPEND includes "${PROJECT_SOURCE_DIR}/reference/board_c/14.CAN/Drivers/STM32F4xx_HAL_Driver/Inc")
            target_compile_definitions(${runtime_target} PRIVATE HAL_CAN_MODULE_ENABLED)
        endif()
        target_include_directories(${runtime_target} PRIVATE ${includes})
        target_compile_definitions(${runtime_target} PRIVATE STM32F407xx USE_HAL_DRIVER HSE_VALUE=12000000U RMEC_BOARD_C_RTOS)
        if(RMEC_CPU_PROFILE OR RMEC_INFRA_BENCH)
            target_compile_definitions(${runtime_target} PRIVATE RMEC_CPU_PROFILE)
        endif()
        target_compile_options(${runtime_target} PRIVATE ${f407_cpu_flags} -ffunction-sections -fdata-sections
            -Wall -Wextra -Werror $<$<CONFIG:Debug>:-Og> $<$<CONFIG:Release>:-Os>)
    elseif(board STREQUAL "dmmc02")
        set(runtime_target rmec_dmmc02_rtos_runtime)
        add_library(${runtime_target} OBJECT "${source}")
        set(includes "${PROJECT_SOURCE_DIR}/platform/stm32h7/firmware"
            "${PROJECT_SOURCE_DIR}/platform/stm32h7/firmware/rtos" "${PROJECT_SOURCE_DIR}/bsp/dmmc02"
            "${PROJECT_SOURCE_DIR}/components/system" "${rmec_freertos_source}/include"
            "${rmec_freertos_source}/portable/GCC/ARM_CM4F" "${deps}/cube/Drivers/CMSIS/Include"
            "${device}/Include" "${hal}/Inc")
        if(RMEC_DMMC02_UART_DIAGNOSTIC)
            target_compile_definitions(${image} PRIVATE RMEC_SYSTEM_CORE_ISOLATED_UART_V1)
            target_compile_definitions(${runtime_target} PRIVATE RMEC_SYSTEM_CORE_ISOLATED_UART_V1)
        endif()
        target_include_directories(${runtime_target} PRIVATE ${includes})
        target_compile_definitions(${runtime_target} PRIVATE STM32H723xx USE_HAL_DRIVER USER_VECT_TAB_ADDRESS RMEC_DMMC02_RTOS)
        if(RMEC_CAN_BENCH OR RMEC_WHEELED_ROBOT)
            target_compile_definitions(${runtime_target} PRIVATE HAL_FDCAN_MODULE_ENABLED)
        endif()
        if(RMEC_CPU_PROFILE OR RMEC_INFRA_BENCH)
            target_compile_definitions(${runtime_target} PRIVATE RMEC_CPU_PROFILE)
        endif()
        # Preserve the previous image runtime's Release optimization for 921600.
        target_compile_options(${runtime_target} PRIVATE ${cpu_flags} -ffunction-sections -fdata-sections
            -Werror=implicit-function-declaration $<$<CONFIG:Debug>:-Og;-g3>)
        if(NOT RMEC_DMMC02_REFEREE_921600)
            target_compile_options(${runtime_target} PRIVATE $<$<CONFIG:Release>:-Os>)
        endif()
        target_compile_options(${runtime_target} PRIVATE -Wall -Wextra -Werror)
    else()
        message(FATAL_ERROR "Unsupported RTOS board ${board}")
    endif()
    if(RMEC_INFRA_BENCH)
        target_compile_definitions(${image} PRIVATE RMEC_SYSTEM_CORE_ISOLATED_INFRA)
        target_compile_definitions(${runtime_target} PRIVATE RMEC_SYSTEM_CORE_ISOLATED_INFRA)
    endif()
    if(RMEC_BMI088_EXAMPLE AND NOT RMEC_WHEELED_ROBOT)
        target_compile_definitions(${image} PRIVATE RMEC_SYSTEM_CORE_ISOLATED_BMI088)
        target_compile_definitions(${runtime_target} PRIVATE RMEC_SYSTEM_CORE_ISOLATED_BMI088)
    endif()
    set_property(TARGET ${runtime_target} PROPERTY RMEC_SYSTEM_CORE_ROLE runtime)
    get_target_property(runtime_sources ${runtime_target} SOURCES)
    if(NOT runtime_sources STREQUAL "${source}")
        message(FATAL_ERROR "Isolated runtime must contain exactly ${source}, got=${runtime_sources}")
    endif()
    # Check the final properties after deferred assembly.
    foreach(property IN ITEMS LINK_LIBRARIES INTERFACE_LINK_LIBRARIES INTERFACE_LINK_LIBRARIES_DIRECT
            INTERFACE_LINK_OPTIONS INTERFACE_LINK_DEPENDS INTERFACE_SOURCES
            LINK_OPTIONS LINK_FLAGS LINK_DEPENDS)
        set(value "$<TARGET_PROPERTY:${runtime_target},${property}>")
        set(violation "${runtime_target} must not declare ${property} (found '${value}')")
        file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${runtime_target}-${property}-$<CONFIG>.stamp"
            CONTENT ""
            CONDITION "$<IF:$<STREQUAL:${value},>,0,${violation}>")
    endforeach()
    get_target_property(profile ${image} RMEC_SYSTEM_CORE_PROFILE)
    file(GENERATE OUTPUT "${PROJECT_BINARY_DIR}/system-core-runtime-$<CONFIG>.tsv"
        CONTENT "target\t${runtime_target}\nsource\t${source}\nlinks\t$<TARGET_PROPERTY:${runtime_target},LINK_LIBRARIES>\nboard\t${board}\nconfig\t${CMAKE_BUILD_TYPE}\nimage\t${image}\nprofile\t${profile}\n")
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    if(NOT CMAKE_GENERATOR MATCHES "Ninja")
        message(FATAL_ERROR "System Core contract gate requires Ninja depfile inspection")
    endif()
    get_filename_component(arm_bin "${CMAKE_C_COMPILER}" DIRECTORY)
    find_program(arm_nm NAMES arm-none-eabi-nm PATHS "${arm_bin}" NO_DEFAULT_PATH REQUIRED)
    find_program(arm_ar NAMES arm-none-eabi-ar PATHS "${arm_bin}" NO_DEFAULT_PATH REQUIRED)
    set(gate_script "${PROJECT_SOURCE_DIR}/tools/team/system_core_gate.py")
    set(policy "${PROJECT_SOURCE_DIR}/tools/team/system-core-providers.json")
    set(audit_dir "${PROJECT_BINARY_DIR}/system-core-gate")
    set_property(TARGET ${image} APPEND PROPERTY LINK_DEPENDS
        "${gate_script}" "${PROJECT_SOURCE_DIR}/tools/team/system_core_gate_support.py"
        "${RMEC_SYSTEM_CORE_MANIFEST}" "${policy}")
    set(gate_args --source "${PROJECT_SOURCE_DIR}" --build "${PROJECT_BINARY_DIR}"
        --board "${board}" --config "${CMAKE_BUILD_TYPE}" --target "${image}"
        --runtime-target "${runtime_target}" --runtime-source "${source}"
        --profile "${profile}" --manifest "${RMEC_SYSTEM_CORE_MANIFEST}" --policy "${policy}"
        --arm-bin "${arm_bin}" --nm "${arm_nm}" --ar "${arm_ar}" --ninja "${CMAKE_MAKE_PROGRAM}"
        --workdir "${audit_dir}")
    if(RMEC_CUSTOM_APPLICATION)
        if("can" IN_LIST RMEC_APPLICATION_COMPONENTS)
            list(APPEND gate_args --application-can)
        endif()
        if("gpio" IN_LIST RMEC_APPLICATION_COMPONENTS)
            list(APPEND gate_args --application-gpio)
        endif()
        foreach(application_source IN LISTS rmec_application_sources)
            list(APPEND gate_args --application-source "${application_source}")
        endforeach()
    endif()
    add_custom_command(TARGET ${image} PRE_LINK
        COMMAND "${CMAKE_COMMAND}" -E rm -f "$<TARGET_FILE:${image}>" "${map}" "${hex}"
            "${audit_dir}/${profile}-prelink.json" "${audit_dir}/${profile}-postlink.json"
            "${audit_dir}/providers.json" "${audit_dir}/provider-imports.log"
        COMMAND "${Python3_EXECUTABLE}" "${gate_script}" --stage prelink ${gate_args}
        VERBATIM)
    add_custom_command(TARGET ${image} POST_BUILD
        COMMAND "${Python3_EXECUTABLE}" "${gate_script}" --stage postlink ${gate_args}
            --objcopy "${objcopy}"
        BYPRODUCTS "${hex}" "${map}"
        VERBATIM)
    target_sources(${image} PRIVATE $<TARGET_OBJECTS:${runtime_target}>)
endfunction()
