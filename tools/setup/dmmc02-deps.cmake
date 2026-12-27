# Run with cmake -P to populate the cache, or include to verify it before configuring.
get_filename_component(rmec_h7_root "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(rmec_h7_sdk "${rmec_h7_root}/out/deps/dmmc02")

if(CMAKE_SCRIPT_MODE_FILE)
    file(MAKE_DIRECTORY "${rmec_h7_sdk}")
    file(LOCK "${rmec_h7_sdk}.lock" GUARD PROCESS TIMEOUT 180)
endif()

function(rmec_h7_verify_file path expected)
    file(SHA256 "${path}" actual)
    if(NOT actual STREQUAL expected)
        message(FATAL_ERROR "DM-MC02 SDK SHA-256 mismatch: ${path}\n"
            "Expected ${expected}, got ${actual}. Move the file aside and run "
            "cmake -P tools/setup/dmmc02-deps.cmake to fetch a verified copy.")
    endif()
endfunction()

function(rmec_h7_download_file repo revision relative path)
    set(url "https://raw.githubusercontent.com/STMicroelectronics/${repo}/${revision}/${relative}")
    foreach(attempt RANGE 1 3)
        if(attempt GREATER 1)
            execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep "${attempt}")
        endif()
        if(attempt EQUAL 3 AND DEFINED ENV{GITHUB_ACTIONS} AND DEFINED ENV{GH_TOKEN})
            message(STATUS "Retrying ${relative} via GitHub Contents at ${revision}")
            execute_process(COMMAND gh api --hostname github.com
                "repos/STMicroelectronics/${repo}/contents/${relative}?ref=${revision}"
                -H "Accept: application/vnd.github.raw+json"
                OUTPUT_FILE "${path}" TIMEOUT 60 RESULT_VARIABLE code)
            set(status "GitHub Contents exit ${code}")
        else()
            file(DOWNLOAD "${url}" "${path}" TLS_VERIFY ON TIMEOUT 60 STATUS status)
            list(GET status 0 code)
        endif()
        if(code STREQUAL "0")
            return()
        endif()
    endforeach()
    message(FATAL_ERROR "Cannot download ${url} after 3 attempts: ${status}")
endfunction()

function(rmec_h7_prepare repo revision destination)
    set(entries ${ARGN})
    while(entries)
        list(POP_FRONT entries relative expected)
        set(output "${rmec_h7_sdk}/${destination}/${relative}")
        if(EXISTS "${output}")
            rmec_h7_verify_file("${output}" "${expected}")
            if(NOT CMAKE_SCRIPT_MODE_FILE)
                set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${output}")
            endif()
            continue()
        endif()
        if(NOT CMAKE_SCRIPT_MODE_FILE)
            message(FATAL_ERROR "DM-MC02 SDK file missing: ${output}\n"
                "Run cmake -P tools/setup/dmmc02-deps.cmake.")
        endif()
        rmec_h7_download_file("${repo}" "${revision}" "${relative}" "${output}.part")
        rmec_h7_verify_file("${output}.part" "${expected}")
        file(RENAME "${output}.part" "${output}")
        message(STATUS "Downloaded and verified ${destination}/${relative}")
    endwhile()
endfunction()

# STM32CubeH7 v1.11.1 CMSIS-Core, CMSIS Device v1.10.3, and HAL v1.11.1.
# SHA-256 values are from the raw bytes of the listed upstream Git revisions.
rmec_h7_prepare(STM32CubeH7 ed7d3d4a8e0961ad2bcb21ba7681d5443964253c cube
    Drivers/CMSIS/Include/cmsis_compiler.h
        b51963d271c1571ca3463654c76aa7ea50c4eac5d0a2710df10414ac64d9e0f8
    Drivers/CMSIS/Include/cmsis_gcc.h
        1fba3e120e5c0a439e0982bd37fae04bd033dbd14187428214462a1707c56252
    Drivers/CMSIS/Include/cmsis_version.h
        1b2c47a90e9ae741c8fd4d0f323495327b25ff5d555a6c7afd6749a65ba1bb8e
    Drivers/CMSIS/Include/core_cm7.h
        34d91327a5f1b251c54fa6bb532d9f5ec0423bf3b7f2b679c8f7b3df95af0fc8
    Drivers/CMSIS/Include/mpu_armv7.h
        c9ad7cc99ba0481365550ae997c63cde9732d067d9ec0de28b0d6ac39280656d
    Drivers/CMSIS/LICENSE.txt
        b40930bbcf80744c86c46a12bc9da056641d722716c378f5659b9e555ef833e1)

rmec_h7_prepare(cmsis-device-h7 6dac8c24d7b38ab20806d27dd7d8285a6433b8f7 device
    Include/stm32h723xx.h
        6ebf7ac7fff3c64c5d2818ee55d6d9b328918cb5526b729fb7a25c016f72542f
    Include/stm32h7xx.h
        a5d0e63407e3d06fa2786adb701c423830df43c7f783fae13477eda5ce531fc0
    Include/system_stm32h7xx.h
        65c5ffcfb00d87d8157d4f6a134e7bf4a626253ddb6d25789a6faa5b6624eb01
    LICENSE.md
        49d37f1f2e5c1f9fc9da194b44ffbfa41f966b7cf446fbab4d1e2b0c1e3d20df
    Source/Templates/gcc/startup_stm32h723xx.s
        664f3a76ae227e423834b70245551fd598c1c880190ee39e1f2eb3b28afbd5ee
    Source/Templates/system_stm32h7xx.c
        d664f6062704dce39255b35a8660a9f7691d555fdd3dedaf8c0ddb11afe1430a)

rmec_h7_prepare(stm32h7xx-hal-driver b716379524ba3549e4db11804889776ffeb239d1 hal
    Inc/Legacy/stm32_hal_legacy.h
        58af9fb34e9d8b5c1012aca5c636d1ea5c4abf8c4953cb29c8014491b6249526
    Inc/stm32h7xx_hal.h
        94b39ea4271d38f6a21340c54ea5aa0dd820958f05fe27810b7a6ab4f600b60a
    Inc/stm32h7xx_hal_cortex.h
        13424aed4e14478851258d1500fd0788b1bda99038ca28a4e0e65e2711ac8944
    Inc/stm32h7xx_hal_def.h
        b34e7043a0dc035b47e6ee15df946dd3aa2abf42bba08872ab079b3aa14dc481
    Inc/stm32h7xx_hal_fdcan.h
        e85c22899b674c2b0bdf9f1b22a03586ac80f1e58109f0c7778c1da90a36c7d8
    Inc/stm32h7xx_hal_flash.h
        96340bb9572f6c53554323795b3aa8c86962d14b0596dab550322f34dfccba7c
    Inc/stm32h7xx_hal_flash_ex.h
        0137dae3836e4fc79a9af939269999d92aff53e2633131e9cee5bccd7ed70138
    Inc/stm32h7xx_hal_gpio.h
        8d99a48fd5230a73d8c01a11a63c588b6a8beeeb45446c60692b27d4992185e0
    Inc/stm32h7xx_hal_gpio_ex.h
        51b83a2565c0e79b0cc275b8952ece2cfe06bfd924f64753ba250d933737fc26
    Inc/stm32h7xx_hal_rcc.h
        6f8d9091efd47c14933e7ba05359f44e724e679092c1963027f49f1fce6a4f02
    Inc/stm32h7xx_hal_rcc_ex.h
        ab317edde8f6504b60e8d6097e889a2938699587dd83bbe909c19bcdeeaf5db7
    LICENSE.md
        376c82bcef0be563bf59b93d05cfdd4b6295e4660b55b31dd8a883bf1d6637f7
    Src/stm32h7xx_hal.c
        fa9a447692a17e668a78532a4a3c957d96b109d6f0ed673fcdd055fd74a91399
    Src/stm32h7xx_hal_cortex.c
        3bc845ae2fbe34719d6c28610710a832f66ad1e7304529c8c7dc68ecd6abc557
    Src/stm32h7xx_hal_fdcan.c
        1eec8e035a1ea7bca9b1a60b6906e488f80bfcfdc54dc35c848cfc619660459f
    Src/stm32h7xx_hal_gpio.c
        0f24f8dc15eb99ca595deaef01b7c28d5a7fd9bb895668fafa7292039a663df8
    Src/stm32h7xx_hal_rcc.c
        be24340aad57bb940f3944534b87d43dabf4cb11ac3bdd11e1ddeeafaf4d4a87)
