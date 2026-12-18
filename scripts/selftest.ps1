# Llama Slate self-test: runs the built app invisibly (Qt offscreen) against pretend llama.cpp servers
# inside the app, with a throwaway settings folder in the build folder. Saves screenshots and a log,
# then prints the result. Nothing real is touched: the real servers, Hermes and Hindsight files are
# only ever read by the real app, and the test points every path at its own sandbox.
$ErrorActionPreference = 'Stop'
$root    = Resolve-Path (Join-Path $PSScriptRoot '..')
$release = Join-Path $root 'build\release'
$exe     = Join-Path $release 'LlamaSlate.exe'
if (-not (Test-Path $exe)) { Write-Output "FAIL: $exe not built"; exit 1 }

# Children inherit this: no "DLL not found" or crash boxes, the exit code and log say why
Add-Type -Namespace LlamaSlate -Name Win32 -MemberDefinition '[DllImport("kernel32.dll")] public static extern uint SetErrorMode(uint mode);'
[LlamaSlate.Win32]::SetErrorMode(0x0001 -bor 0x0002 -bor 0x8000) | Out-Null

$stamp  = Get-Date -Format 'yyyyMMdd_HHmmss'
$config = Join-Path $release "logs\selftest\config_$stamp"
New-Item -ItemType Directory -Force -Path $config | Out-Null

$env:LLAMASLATE_SELFTEST   = '1'
$env:LLAMASLATE_CONFIG_DIR = $config
$env:QT_QPA_PLATFORM       = 'offscreen'
$env:QT_QUICK_BACKEND      = 'software'
$env:QT_QPA_FONTDIR        = Join-Path $env:SystemRoot 'Fonts'

$started = Get-Date
$p = Start-Process -FilePath $exe -WorkingDirectory $release -PassThru -WindowStyle Hidden
if (-not $p.WaitForExit(120000)) {
    Stop-Process -Id $p.Id -Force
    Write-Output 'FAIL: self-test did not finish within 120 s (stopped it)'
}
else {
    $code = $p.ExitCode
    $hint = switch ($code) { 0 { 'passed' } 2 { 'failures or warnings' } -1073741515 { 'a DLL is missing (0xC0000135)' } -1073741819 { 'crashed (access violation)' } default { '' } }
    Write-Output ("Exit code: {0} {1}" -f $code, $hint)
}

$log = Get-ChildItem (Join-Path $release 'logs\selftest') -Filter 'selftest_*.log' |
       Where-Object { $_.LastWriteTime -ge $started.AddSeconds(-2) } | Sort-Object LastWriteTime | Select-Object -Last 1
if ($log) { Write-Output "Log: $($log.FullName)"; Get-Content $log.FullName }
else { Write-Output 'FAIL: no self-test log written' }
