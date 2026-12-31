[CmdletBinding()]
param()

$tools = @('python', 'git', 'cmake', 'ctest', 'ninja', 'arm-none-eabi-gcc', 'arm-none-eabi-gdb',
    'arm-none-eabi-objcopy', 'openocd', 'clang-format')

foreach ($tool in $tools) {
    if ($tool.StartsWith('arm-none-eabi-') -and $env:ARM_GNU_TOOLCHAIN_BIN) {
        $candidate = Join-Path $env:ARM_GNU_TOOLCHAIN_BIN "$tool.exe"
        $commandPath = $null
        if (Test-Path -LiteralPath $candidate -PathType Leaf) {
            $commandPath = $candidate
        }
    } else {
        $name = if ($tool -eq 'openocd' -and $env:RMEC_OPENOCD) {
            [WildcardPattern]::Escape($env:RMEC_OPENOCD)
        } else { $tool }
        $commandPath = Get-Command $name -CommandType Application -ErrorAction SilentlyContinue |
            Select-Object -First 1 -ExpandProperty Source
    }

    if (-not $commandPath) {
        "$tool -- unavailable in this shell"
        continue
    }

    $version = & $commandPath --version 2>&1
    if ($LASTEXITCODE -eq 0) {
        "$tool -- $($version | Select-Object -First 1)"
    } else {
        "$tool -- version check failed (exit $LASTEXITCODE)"
    }
}

$hostCompiler = Get-Command cl, clang, gcc -CommandType Application -ErrorAction SilentlyContinue |
    Select-Object -First 1 -ExpandProperty Name
if ($hostCompiler) {
    "Host C compiler -- $hostCompiler"
} else {
    'Host C compiler -- launch a Visual Studio Developer PowerShell or make clang/gcc available'
}
