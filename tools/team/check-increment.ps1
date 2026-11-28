param([string]$LlvmBin)
$ErrorActionPreference = 'Stop'
if (!$LlvmBin) {
    $formatter = Get-Command clang-format -ErrorAction SilentlyContinue
    if ($formatter) { $LlvmBin = Split-Path $formatter.Source }
    else {
        $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
        $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Llvm.Clang -property installationPath
        if (!$vs) { throw 'LLVM tools are required for this check' }
        $LlvmBin = Join-Path $vs 'VC/Tools/Llvm/x64/bin'
    }
}
$files = @('middleware/rmec_task_registry.c','middleware/rmec_task_registry.h',
           'middleware/rmec_topic_rtos.h','tests/unit/rmec_task_services_test.c')
& (Join-Path $LlvmBin 'clang-format.exe') --dry-run --Werror -style=LLVM @files
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& (Join-Path $LlvmBin 'clang.exe') --analyze -Xanalyzer -analyzer-output=text -Werror -std=c11 `
    -Imiddleware -Icomponents/dji_motor -Icomponents/can -Icomponents/system -Itests/unit/topic_rtos_mock `
    middleware/rmec_task_registry.c middleware/rmec_diagnostics.c tests/unit/rmec_task_services_test.c
exit $LASTEXITCODE
