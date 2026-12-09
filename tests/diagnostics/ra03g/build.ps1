param(
    [ValidatePattern('^[a-zA-Z0-9][a-zA-Z0-9_-]*$')]
    [string]$OutputName = 'ra03g-build',
    [int]$Parallel = 4,
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Debug'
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
    $mode = $Configuration.ToLowerInvariant()
    $presets = [ordered]@{
        "f407-robot-$mode" = @('board_c', 'platform/stm32f407/firmware/rmec_board_c_rtos_robot')
        "dmmc02-robot-$mode" = @('dmmc02', 'rmec_dmmc02_rtos_robot')
        "dmmc02-robot-referee-921600-$mode" = @('dmmc02', 'rmec_dmmc02_rtos_robot')
    }
    # External interrupt numbers from the pinned CMSIS device headers.
    $irqs = @{
        board_c = [ordered]@{ USART3_IRQHandler = 39; USART6_IRQHandler = 71 }
        dmmc02 = [ordered]@{ UART5_IRQHandler = 53; USART1_IRQHandler = 37 }
    }
    foreach ($preset in $presets.Keys) {
        $board, $image = $presets[$preset]
        $build = "$output/$preset"
        cmake --preset $preset -B $build "-DCMAKE_PROJECT_INCLUDE:FILEPATH=$PSScriptRoot/overlay.cmake" *> "$output/$preset-config.log"
        if ($LASTEXITCODE) { throw "Configure failed: $output/$preset-config.log" }
        cmake --build $build --parallel $Parallel *> "$output/$preset-build.log"
        if ($LASTEXITCODE) { throw "Build failed: $output/$preset-build.log" }

        $elf = "$build/$image.elf"
        $hex = "$build/$image.hex"
        $map = "$build/$image.map"
        $symbols = & "$bin/arm-none-eabi-nm" --defined-only --print-size $elf
        if ($LASTEXITCODE) { throw "Cannot inspect $elf" }
        $symbols | Set-Content "$output/$preset-nm.log"
        if ((Get-Item -LiteralPath $map).Length -eq 0) { throw "Empty map: $map" }
        foreach ($name in 'ra03g_capture', 'ra03g_capture_sequence', 'ra03g_hold_request_ms',
            '__wrap_rmec_robot_create_task', '__wrap_rmec_uart_async_rx_drain', '__wrap_rmec_referee_feed') {
            if (!($symbols -cmatch " [TtBD] $name$")) { throw "Missing non-weak symbol $name in $elf" }
        }
        if ($symbols -match ' [Tt] rmec_robot_(create_task|step|tx_send|tx_update_arm)$') {
            throw "Robot control or motor TX linked into $elf"
        }
        $vectorPath = "$output/$preset-vectors.bin"
        & "$bin/arm-none-eabi-objcopy" -O binary --only-section=.isr_vector $elf $vectorPath
        if ($LASTEXITCODE) { throw "Cannot export interrupt vector table: $elf" }
        $vectors = [IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $vectorPath).Path)
        $layout = "$output/$preset-rx-layout.log"
        foreach ($handler in $irqs[$board].Keys) {
            $symbol = $symbols -cmatch "^[0-9a-f]+ [0-9a-f]+ T $handler$"
            if ($symbol.Count -ne 1) { throw "Missing unique strong $handler in $elf" }
            $address = [Convert]::ToUInt32(($symbol -split ' ')[0], 16)
            $irq = $irqs[$board][$handler]
            $offset = 4 * (16 + $irq)
            if ($offset + 4 -gt $vectors.Length) { throw "Missing IRQ $irq entry in $elf" }
            $entry = [BitConverter]::ToUInt32($vectors, $offset)
            if ($entry -ne ($address -bor 1)) { throw "IRQ $irq does not point to $handler in $elf" }
            'IRQ {0} {1} entry=0x{2:x8}' -f $irq, $handler, $entry | Add-Content $layout
        }
        $slotCounts = [ordered]@{ dbus_slots = 63; referee_slots = 511 }
        foreach ($name in $slotCounts.Keys) {
            $match = [regex]::Match(($symbols -join "`n"), "(?m)^([0-9a-f]+) ([0-9a-f]+) b $name$")
            if (!$match.Success) { throw "Missing $name buffer in $elf" }
            $address = [Convert]::ToUInt32($match.Groups[1].Value, 16)
            $size = [Convert]::ToUInt32($match.Groups[2].Value, 16)
            $slots = $slotCounts[$name]
            # The current ARM RX slot is 8 bytes. Both linker scripts place .bss in this RAM range.
            if ($size -ne (8 * $slots) -or $address -lt 0x20000000 -or $address + $size -gt 0x20020000) {
                throw "Unexpected $name buffer size or RAM placement in $elf"
            }
            '{0} slots={1} bytes={2} address=0x{3:x8}' -f $name, $slots, $size, $address | Add-Content $layout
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
