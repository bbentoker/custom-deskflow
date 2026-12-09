# SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
# SPDX-License-Identifier: MIT
# Custom Deskflow: install (or repair) the Windows service for the dev build. Run as admin, once.
# Same role as stock Deskflow's service (deploy/windows/wix-patch.xml.in): deskflow-daemon.exe runs as
# LocalSystem and starts deskflow-core.exe in the user's session with full rights, so input works over
# admin windows, UAC prompts and the login screen. The service name must equal kAppName
# ("Custom Deskflow", ArchDaemonWindows.cpp). Stock Deskflow's own "Deskflow" service is not touched.
# Then switches the GUI to service mode (core/processMode=0); the GUI must not be running while it does.
$ErrorActionPreference = 'Stop'
$name = 'Custom Deskflow'
$bin = 'C:\src\deskflow\build\bin'
$daemon = Join-Path $bin 'deskflow-daemon.exe'
$conf = Join-Path $env:APPDATA 'Custom Deskflow\Custom Deskflow.conf'

if (-not (Test-Path $daemon)) { throw "missing $daemon (build first)" }

if (-not (Get-Service -Name $name -ErrorAction SilentlyContinue)) {
  & sc.exe create $name binPath= "`"$daemon`"" start= auto DisplayName= $name | Out-Host
  & sc.exe description $name 'Custom Deskflow dev build: runs the core with full rights (admin windows, UAC prompts, login screen).' | Out-Host
  # restart after a crash: 5 s, 5 s, then 60 s; reset the count after a day
  & sc.exe failure $name reset= 86400 actions= restart/5000/restart/5000/restart/60000 | Out-Host
  Write-Host "Installed service '$name'"
} else {
  Write-Host "Service '$name' already installed"
}

# GUI must be stopped while its settings file is edited, or it writes its old values back.
foreach ($p in 'custom-deskflow', 'deskflow-core') {
  Get-Process -Name $p -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$bin*" } | Stop-Process -Force
}
Start-Sleep -Seconds 1
if (Test-Path $conf) {
  $s = Get-Content -Raw $conf
  if ($s -match 'processMode=\d') { $s = $s -replace 'processMode=\d', 'processMode=0' }
  else { $s = $s -replace '\[core\]', "[core]`r`nprocessMode=0" }
  Set-Content -NoNewline -Path $conf -Value $s
  Write-Host 'GUI set to service mode (core/processMode=0)'
}

Start-Service -Name $name
Get-Service -Name $name | Format-Table Name, Status, StartType -AutoSize | Out-Host
