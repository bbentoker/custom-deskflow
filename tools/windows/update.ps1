# Custom Deskflow: update the PC build and restart the app. Run over SSH by tools/windows/update-pc.sh
# after the Mac pushed the code to branch `mac` and reset C:\src\deskflow to it.
# Steps: stop the running build -> build (no tests) -> start the app on the user's desktop.
# Exit code: 0 = built and restarted, 1 = build failed (the old binaries may be partly replaced).
$ErrorActionPreference = 'Stop'
$repo = 'C:\src\deskflow'
$bin = Join-Path $repo 'build\bin'
$exe = Join-Path $bin 'custom-deskflow.exe'
$taskName = 'Custom Deskflow'

# 1. Stop only the processes started from this build folder (stock Deskflow in Program Files is left alone).
#    GUI first, so it does not restart the core.
foreach ($name in 'custom-deskflow', 'deskflow-core') {
  Get-Process -Name $name -ErrorAction SilentlyContinue |
    Where-Object { $_.Path -and $_.Path.StartsWith($bin, [StringComparison]::OrdinalIgnoreCase) } |
    ForEach-Object { Write-Host "Stopping $($_.Name) ($($_.Id))"; Stop-Process -Id $_.Id -Force }
}
Start-Sleep -Milliseconds 500

# 2. Build (exe files are unlocked now).
$env:SKIP_TESTS = '1'
& cmd /c (Join-Path $repo 'tools\windows\build.cmd')
$buildOk = ($LASTEXITCODE -eq 0)
if (-not $buildOk) { Write-Host "BUILD FAILED (exit $LASTEXITCODE)" }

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
if (Test-Path $exe) {
  Start-ScheduledTask -TaskName $taskName
  Start-Sleep -Seconds 3
  $p = Get-Process -Name 'custom-deskflow' -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe }
  if ($p) { Write-Host "Started custom-deskflow ($($p.Id)) in session $($p.SessionId)" }
  else { Write-Host 'WARNING: app did not start (is the user logged on to the PC?)' }
}
if ($buildOk) { exit 0 } else { exit 1 }
