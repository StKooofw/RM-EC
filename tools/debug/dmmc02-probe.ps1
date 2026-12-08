$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot/../..").Path.Replace('\', '/')
$logDir = "$root/out/phase04"
New-Item -ItemType Directory -Force -Path $logDir | Out-Null

$openocd = $env:RMEC_OPENOCD
if (!$openocd) {
    $openocd = (Get-Command openocd -CommandType Application).Source
}
$options = @('-s', $root)
if ($env:RMEC_OPENOCD_SCRIPTS) {
    $options += @('-s', $env:RMEC_OPENOCD_SCRIPTS.Replace('\', '/'))
}

$log = "$logDir/dmmc02-probe.log"
& $openocd @options -l $log -f "$root/tools/debug/dmmc02-openocd.cfg" `
    -c 'gdb port disabled' -c 'tcl port disabled' -c 'telnet port disabled' `
    -c init -c 'stm32h7x.dap info 0' `
    -c 'mdw 0x5c001000 1' -c 'mdh 0x1ff1e880 1' -c shutdown
$result = $LASTEXITCODE
Get-Content -LiteralPath $log
exit $result
