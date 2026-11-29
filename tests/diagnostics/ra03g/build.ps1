param(
    [ValidatePattern('^[a-zA-Z0-9][a-zA-Z0-9_-]*$')]
    [string]$OutputName = 'ra03g-build',
    [int]$Parallel = 4
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot/../../..").Path
Push-Location $repo
try {
    $output = "out/$OutputName"
    if (Test-Path -LiteralPath $output) { throw "Choose a fresh output name: $output" }
    New-Item -ItemType Directory -Path $output | Out-Null

    $bin = $env:ARM_GNU_TOOLCHAIN_BIN
    if (!$bin) { $bin = Split-Path (Get-Command arm-none-eabi-gcc).Source }
    & "$bin/arm-none-eabi-gcc" --version | Set-Content "$output/toolchain.log"
    if ($LASTEXITCODE) { throw 'ARM compiler version failed' }

    foreach ($setup in 'board-c-deps', 'dmmc02-deps', 'dmmc02-freertos') {
        cmake -P "tools/setup/$setup.cmake" *> "$output/$setup.log"
        if ($LASTEXITCODE) { throw "Dependency setup failed: $output/$setup.log" }
    }
    $presets = [ordered]@{
        'f407-robot-debug' = @('board_c', 'platform/stm32f407/firmware/rmec_board_c_rtos_robot', 'USART3', 'USART6')
        'dmmc02-robot-debug' = @('dmmc02', 'rmec_dmmc02_rtos_robot', 'UART5', 'USART1')
        'dmmc02-robot-referee-921600-debug' = @('dmmc02', 'rmec_dmmc02_rtos_robot', 'UART5', 'USART1')
    }
    foreach ($preset in $presets.Keys) {
        $board, $image, $dbus, $referee = $presets[$preset]
        $build = "$output/$preset"
        cmake --preset $preset -B $build "-DCMAKE_PROJECT_INCLUDE:FILEPATH=$PSScriptRoot/overlay.cmake" *> "$output/$preset-config.log"
        if ($LASTEXITCODE) { throw "Configure failed: $output/$preset-config.log" }
        cmake --build $build --parallel $Parallel *> "$output/$preset-build.log"
        if ($LASTEXITCODE) { throw "Build failed: $output/$preset-build.log" }

        $elf = "$build/$image.elf"
        $hex = "$build/$image.hex"
        $map = "$build/$image.map"
        $symbols = & "$bin/arm-none-eabi-nm" --defined-only $elf
        if ($LASTEXITCODE) { throw "Cannot inspect $elf" }
        $symbols | Set-Content "$output/$preset-nm.log"
        if ((Get-Item -LiteralPath $map).Length -eq 0) { throw "Empty map: $map" }
        foreach ($name in 'ra03g_capture', 'ra03g_capture_sequence', 'ra03g_hold_request_ms',
            '__wrap_rmec_robot_create_task', '__wrap_rmec_uart_async_rx_drain', '__wrap_rmec_referee_feed',
            "${dbus}_IRQHandler", "${referee}_IRQHandler") {
            if (!($symbols -cmatch " [TtBD] $name$")) { throw "Missing non-weak symbol $name in $elf" }
        }
        if ($symbols -match ' [Tt] rmec_robot_(create_task|step|tx_send|tx_update_arm)$') {
            throw "Robot control or motor TX linked into $elf"
        }
        & "$bin/arm-none-eabi-objcopy" -O ihex $elf "$output/$preset-from-elf.hex"
        if ($LASTEXITCODE) { throw "Cannot export $elf" }
        if ((Get-FileHash $hex).Hash -ne (Get-FileHash "$output/$preset-from-elf.hex").Hash) {
            throw "ELF export differs from $hex"
        }
        python tools/debug/firmware_evidence.py inspect $board $hex > "$output/$preset-flash.json"
        if ($LASTEXITCODE) { throw "Invalid HEX: $hex" }
        Get-FileHash -Algorithm SHA256 $elf, $hex, $map |
            Select-Object Hash, Path | Export-Csv -NoTypeInformation "$output/$preset-sha256.csv"
        Write-Output "$preset RX diagnostic verified at $build"
    }
}
finally {
    Pop-Location
}
