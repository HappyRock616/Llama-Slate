# Copies the tested build to dist\LlamaSlate (the copy to run day to day), without the build's logs.
# Run scripts\build.bat and scripts\selftest.ps1 first. If the dist copy is running, it is closed
# first (only that copy, found by its path) and started again afterwards.
$ErrorActionPreference = 'Stop'
$root    = Resolve-Path (Join-Path $PSScriptRoot '..')
$release = Join-Path $root 'build\release'
$dist    = Join-Path $root 'dist\LlamaSlate'
$exe     = Join-Path $dist 'LlamaSlate.exe'
if (-not (Test-Path (Join-Path $release 'LlamaSlate.exe'))) { throw 'Not built yet: run scripts\build.bat' }
$running = @(Get-CimInstance Win32_Process -Filter "Name='LlamaSlate.exe'" | Where-Object { $_.ExecutablePath -eq $exe })
foreach ($r in $running) { Stop-Process -Id $r.ProcessId; Wait-Process -Id $r.ProcessId -Timeout 10 -ErrorAction SilentlyContinue }
New-Item -ItemType Directory -Force -Path $dist | Out-Null
robocopy $release $dist /E /XD logs /NFL /NDL /NJH /NJS /NP | Out-Null
if ($LASTEXITCODE -ge 8) { throw "copy failed (robocopy $LASTEXITCODE)" }
Write-Output "Installed: $exe"
if ($running.Count) { Start-Process $exe; Write-Output 'Restarted the running copy' }
