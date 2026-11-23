cmake_minimum_required(VERSION 3.21)
project(RMEC LANGUAGES NONE)

set(RMEC_TARGET host CACHE STRING "RMEC target: host, board_c or dmmc02")
set_property(CACHE RMEC_TARGET PROPERTY STRINGS host board_c dmmc02)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(RMEC_TARGET STREQUAL "host")
    if(CMAKE_CROSSCOMPILING)
        message(FATAL_ERROR "RMEC host tests require a native compiler. Use --preset host-debug.")
    endif()
    enable_language(C)
    enable_testing()
    add_subdirectory(components/system)
    add_subdirectory(tests/unit)
    return()
endif()

if(RMEC_TARGET STREQUAL "board_c")
    set(rmec_platform_dir platform/stm32f407)
    set(rmec_board_preset f407-debug)
    set(rmec_hardware_docs docs/hardware/board_c.md)
elseif(RMEC_TARGET STREQUAL "dmmc02")
    set(rmec_platform_dir platform/stm32h7)
    set(rmec_board_preset dmmc02-debug)
    set(rmec_hardware_docs docs/hardware/dmmc02.md)
else()
    message(FATAL_ERROR "Unknown RMEC_TARGET '${RMEC_TARGET}'. Choose host, board_c or dmmc02.")
endif()

set(rmec_firmware_dir "${rmec_platform_dir}/firmware")
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${rmec_firmware_dir}/CMakeLists.txt")
    message(FATAL_ERROR
        "RMEC firmware for ${RMEC_TARGET} is not integrated. "
        "Missing ${rmec_firmware_dir}/CMakeLists.txt and its verified board sources. "
        "See ${rmec_hardware_docs} for the required inputs.")
endif()

if(NOT CMAKE_CROSSCOMPILING OR NOT CMAKE_SYSTEM_PROCESSOR STREQUAL "arm")
    message(FATAL_ERROR "RMEC firmware requires the ARM toolchain. Use --preset ${rmec_board_preset}.")
endif()

enable_language(C ASM)
add_subdirectory("${rmec_firmware_dir}")
