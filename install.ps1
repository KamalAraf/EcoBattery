# Installs EcoBattery for the current user and starts it at every sign-in. No administrator rights needed.
param([switch]$Uninstall)
$dir = "$env:LOCALAPPDATA\Programs\EcoBattery"
$run = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
if (Test-Path "$dir\EcoBattery.exe") { & "$dir\EcoBattery.exe" --stop; Start-Sleep 1 }
if ($Uninstall) {
    Remove-ItemProperty $run -Name EcoBattery -ErrorAction SilentlyContinue
    Remove-Item "$dir\EcoBattery.exe" -ErrorAction SilentlyContinue
    'EcoBattery removed'
    return
}
New-Item -ItemType Directory -Force $dir | Out-Null
Copy-Item "$PSScriptRoot\EcoBattery.exe" $dir -Force -ErrorAction Stop
Set-ItemProperty $run -Name EcoBattery -Value "`"$dir\EcoBattery.exe`""
Start-Process "$dir\EcoBattery.exe"
'EcoBattery installed and running'
