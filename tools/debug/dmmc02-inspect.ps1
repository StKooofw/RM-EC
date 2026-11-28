param(
    [ValidateSet('debug', 'release')][string]$Configuration = 'debug',
    [switch]$Rtos,
    [string]$BuildDirectory,
    [switch]$FpuDiagnostic
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot/../..").Path
$variant = if ($FpuDiagnostic) { 'rtos_fpu' } elseif ($Rtos) { 'rtos' } else { 'minimal' }
$preset = if ($FpuDiagnostic) { "dmmc02-rtos-fpu-$Configuration" }
    elseif ($Rtos) { "dmmc02-rtos-$Configuration" } else { "dmmc02-$Configuration" }
$build = if ($BuildDirectory) {
    (Resolve-Path -LiteralPath $BuildDirectory).Path
} else {
    "$root/out/build/$preset"
}
$image = "$build/rmec_dmmc02_$variant"
$elfPath = "$image.elf"
$hexPath = "$image.hex"
$mapPath = "$image.map"
$toolchain = $env:ARM_GNU_TOOLCHAIN_BIN
foreach ($file in @($elfPath, $hexPath, $mapPath)) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) {
        throw "Missing build artifact: $file"
    }
}

function Invoke-Binutils($name, [string[]]$arguments) {
    $tool = "arm-none-eabi-$name"
    if ($toolchain) {
        $tool = Join-Path $toolchain "$tool.exe"
    }
    $result = & $tool @arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$name failed with exit code $LASTEXITCODE"
    }
    $result
}

$size = Invoke-Binutils size @('-A', '-x', $elfPath)
$header = Invoke-Binutils readelf @('-h', '-l', '-S', '-A', '-W', $elfPath)
$sections = Invoke-Binutils objdump @('-h', $elfPath)
$vectors = Invoke-Binutils objdump @('-s', '-j', '.isr_vector', $elfPath)
$reset = Invoke-Binutils objdump @('-d', '--disassemble=Reset_Handler', $elfPath)
$symbols = Invoke-Binutils nm @('-n', $elfPath)
$undefined = Invoke-Binutils nm @('-u', $elfPath)
$size | Set-Content -LiteralPath "$build/size-report.txt"
@($header; $sections; $vectors; $reset; $symbols) |
    Set-Content -LiteralPath "$build/elf-inspection.txt"

if (($header -join "`n") -notmatch '(?m)Class:\s+ELF32' -or
    ($header -join "`n") -notmatch '(?m)Type:\s+EXEC' -or
    ($header -join "`n") -notmatch '(?m)Machine:\s+ARM' -or $undefined) {
    throw 'Unexpected ELF format or undefined symbols'
}

$addresses = @{}
foreach ($line in $symbols) {
    if ($line -match '^([0-9a-fA-F]+)\s+\S\s+(\S+)$') {
        $addresses[$Matches[2]] = [Convert]::ToUInt32($Matches[1], 16)
    }
}
foreach ($name in @('g_pfnVectors', 'Reset_Handler', 'main', 'SystemInit', 'SysTick_Handler',
        '__libc_init_array', '_sidata', '_sdata', '_edata', '_sbss', '_ebss', '_estack',
        '__stack_limit__', '__heap_start__', '__heap_end__')) {
    if (!$addresses.ContainsKey($name)) {
        throw "Missing ELF symbol: $name"
    }
}
if ($addresses.g_pfnVectors -ne 0x08000000 -or $addresses._estack -ne 0x20020000 -or
    $addresses._sdata -ne 0x20000000 -or $addresses._edata -gt $addresses._sbss -or
    $addresses._ebss -gt $addresses.__stack_limit__ -or
    $addresses.__heap_start__ -ne $addresses.__heap_end__ -or
    ($addresses._estack - $addresses.__stack_limit__) -ne 4096 -or
    $addresses._sidata -lt 0x08000000 -or $addresses._sidata -ge 0x08100000) {
    throw 'Unexpected vector, Flash, DTCM, stack or heap layout'
}

$mapText = Get-Content -LiteralPath $mapPath -Raw
if ($mapText -notmatch '(?m)^FLASH\s+0x0*8000000\s+0x0*100000\s' -or
    $mapText -notmatch '(?m)^DTCM\s+0x0*20000000\s+0x0*20000\s') {
    throw 'MAP region mismatch'
}

$hexBytes = @{}
$base = 0
$entry = $null
$ended = $false
foreach ($record in Get-Content -LiteralPath $hexPath) {
    if ($ended -or $record -notmatch '^:(?:[0-9a-fA-F]{2}){5,}$') {
        throw 'Malformed HEX record'
    }
    $bytes = @([regex]::Matches($record.Substring(1), '..') |
        ForEach-Object { [Convert]::ToInt32($_.Value, 16) })
    $count = $bytes[0]
    $offset = 256 * $bytes[1] + $bytes[2]
    if ($bytes.Count -ne ($count + 5) -or (($bytes | Measure-Object -Sum).Sum % 256) -ne 0) {
        throw 'HEX record length or checksum mismatch'
    }
    switch ($bytes[3]) {
        0 {
            for ($i = 0; $i -lt $count; $i++) {
                $address = $base + $offset + $i
                if ($address -lt 0x08000000 -or $address -ge 0x08020000 -or
                    $hexBytes.ContainsKey($address)) {
                    throw 'HEX exceeds sector 0 or contains overlapping records'
                }
                $hexBytes[$address] = $bytes[4 + $i]
            }
        }
        1 { $ended = $true }
        4 { $base = 65536 * (256 * $bytes[4] + $bytes[5]) }
        5 { $entry = 16777216 * $bytes[4] + 65536 * $bytes[5] + 256 * $bytes[6] + $bytes[7] }
        default { throw "Unsupported HEX record type $($bytes[3])" }
    }
}
function Get-VectorWord([int]$address) {
    $value = 0
    for ($i = 0; $i -lt 4; $i++) {
        $value = $value -bor ($hexBytes[$address + $i] -shl (8 * $i))
    }
    $value
}
$resetAddress = $addresses.Reset_Handler -bor 1
$entryText = ($header | Select-String 'Entry point address:\s+(0x[0-9a-f]+)').Matches.Groups[1].Value
if (!$ended -or $entry -ne $resetAddress -or [Convert]::ToUInt32($entryText, 16) -ne $resetAddress -or
    (Get-VectorWord 0x08000000) -ne $addresses._estack -or
    (Get-VectorWord 0x08000004) -ne $resetAddress -or
    (Get-VectorWord 0x0800003c) -ne ($addresses.SysTick_Handler -bor 1)) {
    throw 'ELF entry, HEX entry or vector contents disagree'
}

if ($Rtos -or $FpuDiagnostic) {
    $vectorSlots = @{ SVC_Handler = 11; PendSV_Handler = 14; SysTick_Handler = 15; TIM23_IRQHandler = 177 }
    foreach ($handler in @('SVC_Handler', 'PendSV_Handler', 'SysTick_Handler', 'TIM23_IRQHandler')) {
        $strong = $symbols -match "^[0-9a-fA-F]+\s+T\s+$handler$"
        $slotAddress = 0x08000000 + 4 * $vectorSlots[$handler]
        $vectorWord = Get-VectorWord $slotAddress
        if (@($strong).Count -ne 1 -or
            $vectorWord -ne ($addresses[$handler] -bor 1)) {
            throw "Incorrect RTOS vector binding: $handler"
        }
        $line = '{0}: symbol 0x{1:X8}, slot 0x{2:X8}, entry 0x{3:X8}' -f
            $handler, $addresses[$handler], $slotAddress, $vectorWord
        $line | Add-Content -LiteralPath "$build/elf-inspection.txt"
        $line
    }
}

$summary = 'PASS {0}: Flash payload {1} B, .data {2} B, .bss {3} B, stack 4096 B, heap 0 B, entry 0x{4:X8}' -f
    $preset, $hexBytes.Count, ($addresses._edata - $addresses._sdata),
    ($addresses._ebss - $addresses._sbss), $entry
$summary | Add-Content -LiteralPath "$build/elf-inspection.txt"
$summary
