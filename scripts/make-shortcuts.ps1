# Creates a Desktop shortcut and a Start menu entry for the installed copy (dist\LlamaSlate).
# Run scripts\install.ps1 first.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$exe  = Join-Path $root 'dist\LlamaSlate\LlamaSlate.exe'
if (-not (Test-Path $exe)) { throw "Not installed yet: $exe (run scripts\install.ps1)" }

$targets = @(
    (Join-Path ([Environment]::GetFolderPath('Desktop'))  'Llama Slate.lnk'),
    (Join-Path ([Environment]::GetFolderPath('Programs')) 'Llama Slate.lnk')
)
$shell = New-Object -ComObject WScript.Shell
foreach ($lnk in $targets) {
    $s = $shell.CreateShortcut($lnk)
    $s.TargetPath       = $exe
    $s.WorkingDirectory = Split-Path -Parent $exe
    $s.IconLocation     = "$exe,0"
    $s.Description      = 'Llama Slate - llama.cpp control panel'
    $s.Save()
    Write-Host "Shortcut: $lnk"
}
