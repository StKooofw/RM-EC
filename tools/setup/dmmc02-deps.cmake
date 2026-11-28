# Run from any directory with cmake -P.
get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(deps "${root}/out/deps/dmmc02")

function(download_files repo revision destination)
    foreach(path IN LISTS ARGN)
        set(output "${deps}/${destination}/${path}")
        if(EXISTS "${output}")
            continue()
        endif()
        file(DOWNLOAD "https://raw.githubusercontent.com/STMicroelectronics/${repo}/${revision}/${path}"
            "${output}.part" TLS_VERIFY ON TIMEOUT 60 STATUS result)
        list(GET result 0 code)
        if(NOT code EQUAL 0)
            message(FATAL_ERROR "Cannot download ${repo}/${path}: ${result}")
        endif()
        file(RENAME "${output}.part" "${output}")
        message(STATUS "Downloaded ${destination}/${path}")
    endforeach()
endfunction()

# STM32CubeH7 v1.11.1 CMSIS-Core, CMSIS Device v1.10.3, and HAL v1.11.1.
download_files(STM32CubeH7 ed7d3d4a8e0961ad2bcb21ba7681d5443964253c cube
    Drivers/CMSIS/LICENSE.txt
    Drivers/CMSIS/Include/cmsis_version.h
    Drivers/CMSIS/Include/cmsis_compiler.h
    Drivers/CMSIS/Include/cmsis_gcc.h
    Drivers/CMSIS/Include/core_cm7.h
    Drivers/CMSIS/Include/mpu_armv7.h)
download_files(cmsis-device-h7 6dac8c24d7b38ab20806d27dd7d8285a6433b8f7 device
    LICENSE.md
    Include/stm32h7xx.h Include/stm32h723xx.h Include/system_stm32h7xx.h
    Source/Templates/gcc/startup_stm32h723xx.s Source/Templates/system_stm32h7xx.c)
download_files(stm32h7xx-hal-driver b716379524ba3549e4db11804889776ffeb239d1 hal
    LICENSE.md
    Inc/stm32h7xx_hal.h Inc/stm32h7xx_hal_def.h Inc/Legacy/stm32_hal_legacy.h
    Inc/stm32h7xx_hal_cortex.h Inc/stm32h7xx_hal_gpio.h Inc/stm32h7xx_hal_gpio_ex.h
    Inc/stm32h7xx_hal_flash.h Inc/stm32h7xx_hal_flash_ex.h
    Inc/stm32h7xx_hal_rcc.h Inc/stm32h7xx_hal_rcc_ex.h
    Src/stm32h7xx_hal.c Src/stm32h7xx_hal_cortex.c
    Src/stm32h7xx_hal_gpio.c Src/stm32h7xx_hal_rcc.c)

download_files(stm32h7xx-hal-driver b716379524ba3549e4db11804889776ffeb239d1 hal
    Inc/stm32h7xx_hal_fdcan.h Src/stm32h7xx_hal_fdcan.c)
