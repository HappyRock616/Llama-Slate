# Llama Slate real-data check: runs the built app invisibly against the REAL llama.cpp servers and
# the real Hermes / Hindsight files, read only (no buttons are pressed), saves screenshots and logs
# what it saw, then exits. Settings go to a throwaway folder in the build folder.
$ErrorActionPreference = 'Stop'
$root    = Resolve-Path (Join-Path $PSScriptRoot '..')
$release = Join-Path $root 'build\release'
$exe     = Join-Path $release 'LlamaSlate.exe'
if (-not (Test-Path $exe)) { Write-Output "FAIL: $exe not built"; exit 1 }
Add-Type -Namespace LlamaSlate -Name Win32 -MemberDefinition '[DllImport("kernel32.dll")] public static extern uint SetErrorMode(uint mode);'
[LlamaSlate.Win32]::SetErrorMode(0x0001 -bor 0x0002 -bor 0x8000) | Out-Null
$config = Join-Path $release ("logs\selftest\config_real_" + (Get-Date -Format 'yyyyMMdd_HHmmss'))
New-Item -ItemType Directory -Force -Path $config | Out-Null
$env:LLAMASLATE_SNAPSHOT   = '1'
$env:LLAMASLATE_CONFIG_DIR = $config
$env:QT_QPA_PLATFORM       = 'offscreen'
$env:QT_QUICK_BACKEND      = 'software'
$env:QT_QPA_FONTDIR        = Join-Path $env:SystemRoot 'Fonts'
$started = Get-Date
$p = Start-Process -FilePath $exe -WorkingDirectory $release -PassThru -WindowStyle Hidden
if (-not $p.WaitForExit(60000)) { Stop-Process -Id $p.Id -Force; Write-Output 'FAIL: did not finish in 60 s' }
else { Write-Output "Exit code: $($p.ExitCode)" }
$log = Get-ChildItem (Join-Path $release 'logs\selftest') -Filter 'selftest_*.log' |
       Where-Object { $_.LastWriteTime -ge $started.AddSeconds(-2) } | Sort-Object LastWriteTime | Select-Object -Last 1
if ($log) { Get-Content $log.FullName }
