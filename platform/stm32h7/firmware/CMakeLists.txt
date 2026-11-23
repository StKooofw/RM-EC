set(deps "${PROJECT_SOURCE_DIR}/out/deps/dmmc02")
set(device "${deps}/device")
set(hal "${deps}/hal")
set(startup "${device}/Source/Templates/gcc/startup_stm32h723xx.s")
set(linker_script "${CMAKE_CURRENT_SOURCE_DIR}/stm32h723vg.ld")
if(NOT EXISTS "${startup}" OR NOT EXISTS "${hal}/Inc/stm32h7xx_hal_flash_ex.h")
    message(FATAL_ERROR "DM-MC02 SDK missing. Run cmake -P tools/setup/dmmc02-deps.cmake")
endif()

set(target rmec_dmmc02_minimal)
add_subdirectory("${PROJECT_SOURCE_DIR}/components/system" "${PROJECT_BINARY_DIR}/components/system")
add_executable(${target}
    main.c
    dmmc02_platform.c
    "${PROJECT_SOURCE_DIR}/bsp/dmmc02/dmmc02_gpio.c"
    "${startup}"
    "${device}/Source/Templates/system_stm32h7xx.c"
    "${hal}/Src/stm32h7xx_hal.c"
    "${hal}/Src/stm32h7xx_hal_cortex.c"
    "${hal}/Src/stm32h7xx_hal_gpio.c"
    "${hal}/Src/stm32h7xx_hal_rcc.c")
target_link_libraries(${target} PRIVATE rmec_system_core)
target_include_directories(${target} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/bsp/dmmc02")
target_include_directories(${target} SYSTEM PRIVATE
    "${deps}/cube/Drivers/CMSIS/Include" "${device}/Include" "${hal}/Inc")
target_compile_definitions(${target} PRIVATE STM32H723xx USE_HAL_DRIVER USER_VECT_TAB_ADDRESS)

set(cpu_flags -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard)
target_compile_options(rmec_system_core PRIVATE ${cpu_flags} -ffunction-sections -fdata-sections
    $<$<CONFIG:Debug>:-Og;-g3>)
target_compile_options(${target} PRIVATE ${cpu_flags}
    $<$<COMPILE_LANGUAGE:C>:-ffunction-sections;-fdata-sections;-Werror=implicit-function-declaration>
    $<$<CONFIG:Debug>:-Og;-g3>)
set_source_files_properties(main.c dmmc02_platform.c "${PROJECT_SOURCE_DIR}/bsp/dmmc02/dmmc02_gpio.c"
    PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
target_link_options(${target} PRIVATE ${cpu_flags} -nostartfiles
    -T "${linker_script}" "LINKER:--gc-sections,--fatal-warnings,-Map,${PROJECT_BINARY_DIR}/${target}.map")
set_target_properties(${target} PROPERTIES
    SUFFIX ".elf" RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}" LINK_DEPENDS "${linker_script}")

get_filename_component(gnu_bin "${CMAKE_C_COMPILER}" DIRECTORY)
find_program(arm_objcopy NAMES arm-none-eabi-objcopy PATHS "${gnu_bin}" NO_DEFAULT_PATH REQUIRED)
add_custom_target(${target}_hex ALL
    COMMAND "${arm_objcopy}" -O ihex "$<TARGET_FILE:${target}>" "${PROJECT_BINARY_DIR}/${target}.hex"
    BYPRODUCTS "${PROJECT_BINARY_DIR}/${target}.hex"
    DEPENDS ${target}
    VERBATIM)
set_property(TARGET ${target} APPEND PROPERTY ADDITIONAL_CLEAN_FILES "${PROJECT_BINARY_DIR}/${target}.map")
