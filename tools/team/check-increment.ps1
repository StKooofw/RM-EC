param([string]$LlvmBin, [switch]$CheckWhitespace)
$ErrorActionPreference = 'Stop'

if ($CheckWhitespace) {
    # The existence probe below may fail on a force push. Handle native exit codes explicitly.
    $PSNativeCommandUseErrorActionPreference = $false
    $event = Get-Content -LiteralPath $env:GITHUB_EVENT_PATH -Raw | ConvertFrom-Json
    if ($env:GITHUB_EVENT_NAME -eq 'pull_request') {
        $head = $event.pull_request.head.sha
        $base = git merge-base $event.pull_request.base.sha $head
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    } elseif ($env:GITHUB_EVENT_NAME -eq 'push') {
        if ($event.deleted) {
            Write-Host 'Deleted ref has no changes to check'
            exit 0
        }
        $head = $event.after
        $base = $event.before
        if ($event.created) {
            # Compare a new ref against shared history with the default branch.
            $defaultRef = "refs/remotes/origin/$($event.repository.default_branch)"
            $base = git merge-base $defaultRef $head
            if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
        } else {
            git cat-file -e "${base}^{commit}" 2>$null
            if ($LASTEXITCODE -ne 0) {
                git fetch --no-tags origin $base
                if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
            }
        }
    } else {
        throw "Unsupported GitHub event: $env:GITHUB_EVENT_NAME"
    }
    if (!$base -or !$head) { throw 'Missing Git whitespace comparison endpoint' }
    Write-Host "Git whitespace range: $base..$head"
    git diff --check $base $head --
    exit $LASTEXITCODE
}

if (!$LlvmBin) {
    $formatter = Get-Command clang-format -ErrorAction SilentlyContinue
    if ($formatter) { $LlvmBin = Split-Path $formatter.Source }
    else {
        $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
        $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Llvm.Clang -property installationPath
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
        if (!$vs) { throw 'LLVM tools are required for this check' }
        $LlvmBin = Join-Path $vs 'VC/Tools/Llvm/x64/bin'
    }
}
$files = @('middleware/rmec_task_registry.c','middleware/rmec_task_registry.h',
           'middleware/rmec_topic_rtos.h','tests/unit/rmec_task_services_test.c')
Write-Host "Checking LLVM format with $LlvmBin"
& (Join-Path $LlvmBin 'clang-format.exe') --dry-run --Werror -style=LLVM @files
if ($LASTEXITCODE) { exit $LASTEXITCODE }
Write-Host 'Running Clang static analysis'
& (Join-Path $LlvmBin 'clang.exe') --analyze -Xanalyzer -analyzer-output=text `
    -Xanalyzer -analyzer-werror -Werror -std=c11 `
    -Imiddleware -Icomponents/dji_motor -Icomponents/can -Icomponents/system -Itests/unit/topic_rtos_mock `
    middleware/rmec_task_registry.c middleware/rmec_diagnostics.c tests/unit/rmec_task_services_test.c
exit $LASTEXITCODE
