# SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
# SPDX-License-Identifier: MIT
# Custom Deskflow: update the PC build and restart the app. Run over SSH by tools/windows/update-pc.sh
# after the Mac pushed the code to branch `mac` and reset C:\src\deskflow to it.
# Steps: stop the running build (and the service, if installed) -> build (no tests) -> start the service
# and the app on the user's desktop.
# Exit code: 0 = built and restarted, 1 = build failed (the old binaries may be partly replaced).
$ErrorActionPreference = 'Stop'
$repo = 'C:\src\deskflow'
$bin = Join-Path $repo 'build\bin'
$exe = Join-Path $bin 'custom-deskflow.exe'
$taskName = 'Custom Deskflow'
$serviceName = 'Custom Deskflow' # optional, from install-service.ps1; it holds deskflow-daemon.exe and the core
$service = Get-Service -Name $serviceName -ErrorAction SilentlyContinue

# 1. Stop only the processes started from this build folder (stock Deskflow in Program Files is left alone).
#    GUI first, so it does not restart the core.
function Stop-DevBuild {
  if ($service -and (Get-Service -Name $serviceName).Status -ne 'Stopped') {
    Write-Host "Stopping service $serviceName"
    Stop-Service -Name $serviceName -Force
  }
  foreach ($name in 'custom-deskflow', 'deskflow-core', 'deskflow-daemon') {
    Get-Process -Name $name -ErrorAction SilentlyContinue |
      Where-Object { $_.Path -and $_.Path.StartsWith($bin, [StringComparison]::OrdinalIgnoreCase) } |
      ForEach-Object { Write-Host "Stopping $($_.Name) ($($_.Id))"; Stop-Process -Id $_.Id -Force }
  }
  Start-Sleep -Milliseconds 500
}

# 2. Build (exe files are unlocked now). If the app was started again during the build
#    (e.g. by hand), the link fails with LNK1104 (file in use): stop it and build once more.
$env:SKIP_TESTS = '1'
$buildOk = $false
for ($attempt = 1; $attempt -le 2 -and -not $buildOk; $attempt++) {
  Stop-DevBuild
  & cmd /c (Join-Path $repo 'tools\windows\build.cmd')
  $buildOk = ($LASTEXITCODE -eq 0)
  if (-not $buildOk) { Write-Host "BUILD FAILED (attempt $attempt, exit $LASTEXITCODE)" }
}

if ($service) {
  Start-Service -Name $serviceName
  Write-Host "Started service $serviceName"
}

# 3. Start the app in the logged-on user's desktop session. An SSH session has no desktop, so a
#    scheduled task with an interactive logon starts it there. Created once, on the first run.
if (-not (Get-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue)) {
  $user = [Security.Principal.WindowsIdentity]::GetCurrent().Name  # USERDOMAIN is WORKGROUP over SSH
  $action = New-ScheduledTaskAction -Execute $exe -WorkingDirectory $bin
  $principal = New-ScheduledTaskPrincipal -UserId $user -LogonType Interactive -RunLevel Limited
  # No time limit (the default 72 h limit would kill the app); no trigger: started on demand only.
  $settings = New-ScheduledTaskSettingsSet -ExecutionTimeLimit ([TimeSpan]::Zero) -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -MultipleInstances IgnoreNew
  Register-ScheduledTask -TaskName $taskName -Action $action -Principal $principal -Settings $settings `
    -Description 'Starts the Custom Deskflow dev build on the desktop; used by tools/windows/update.ps1' | Out-Null
  Write-Host "Created scheduled task '$taskName'"
}
$running = Get-Process -Name 'custom-deskflow' -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe }
if ($running) {
  Write-Host "custom-deskflow already running ($($running.Id -join ' ')), not starting another"
} elseif (Test-Path $exe) {
  Start-ScheduledTask -TaskName $taskName
  Start-Sleep -Seconds 3
  $p = Get-Process -Name 'custom-deskflow' -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe }
  if ($p) { Write-Host "Started custom-deskflow ($($p.Id)) in session $($p.SessionId)" }
  else { Write-Host 'WARNING: app did not start (is the user logged on to the PC?)' }
}
if ($buildOk) { exit 0 } else { exit 1 }
