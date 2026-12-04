# Windows client build (the owner's PC, driven over SSH from the Mac)

Decided 2026-12-04: the Windows client is built on the owner's Windows PC; the Mac session connects over SSH (key auth, Windows built-in OpenSSH Server) to sync code, build and read errors.

## 1. SSH access (the owner, once, PowerShell as Administrator)

- Install + start OpenSSH Server: `Add-WindowsCapability -Online -Name OpenSSH.Server~~~~0.0.1.0`, `Start-Service sshd`, `Set-Service sshd -StartupType Automatic` (the installer adds the inbound firewall rule `OpenSSH-Server-In-TCP`).
- Key auth: the Mac's public key goes in `C:\ProgramData\ssh\administrators_authorized_keys` for an admin account (permissions: Administrators + SYSTEM only), or `%USERPROFILE%\.ssh\authorized_keys` for a standard account.
- Default shell PowerShell: `HKLM:\SOFTWARE\OpenSSH` `DefaultShell` = `C:\Windows\System32\WindowsPowerShell\v1.0\powershell.exe`.
- No passwords are kept in this repository.

## 2. Toolchain (upstream CI equivalent, `.github/workflows/continuous-integration.yml`)

| Tool | Version | Source |
|---|---|---|
| Visual Studio 2022 Build Tools, "Desktop development with C++" (MSVC v143, Windows SDK, CMake, Ninja) + Spectre-mitigated libs | 2022 | winget `Microsoft.VisualStudio.2022.BuildTools` |
| Git | latest | winget `Git.Git` |
| CMake | ≥ 3.24 (VS bundled is fine) | VS / winget `Kitware.CMake` |
| Qt, MSVC 2022 64-bit kit (Core, Widgets, Network + tools incl. windeployqt) | 6.12 (min 6.7) | aqtinstall (as CI) or Qt online installer (needs Qt account) |
| vcpkg (classic mode) → `openssl:x64-windows-release` | master | git clone `microsoft/vcpkg` |
| WiX 5.0.2 | optional, installer only | `dotnet tool install --global wix` |

## 3. Configure + build (x64 Native Tools environment, i.e. after `vcvars64.bat`)

```
set PATH=C:\Qt\6.12.0\msvc2022_64\bin;%PATH%
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DDESKFLOW_DEV_IDENTITY=ON ^
  -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-release ^
  -DCMAKE_PREFIX_PATH=C:\Qt\6.12.0\msvc2022_64
cmake --build build
set QT_QPA_PLATFORM=offscreen
ctest --test-dir build\src\unittests --output-on-failure
```

- Output: `build\bin\deskflow.exe`, `build\bin\deskflow-core.exe`, `deskflow-daemon.exe`; windeployqt runs as a post-build step and copies Qt DLLs next to them (`src/apps/deskflow-gui/CMakeLists.txt:70-85`). Configure fails if `windeployqt` is not on PATH (`CMakeLists.txt:195-210`).
- Configure writes a generated `vcpkg.json` into the source root on Windows (`CMakeLists.txt:84-90`); do not commit it.
- Keep the checkout path short (e.g. `C:\src\deskflow`).
- Paths/versions above are the plan; adjust to what is actually installed and update this file.

## 4. Code sync

Working (2026-12-04): the PC has a clone of upstream at `C:\src\deskflow`. On the Mac, remote `pc` = `<user>@<pc-address>:C:/src/deskflow` with `remote.pc.receivepack = "git receive-pack"` and `remote.pc.uploadpack = "git upload-pack"` (the default `git-receive-pack 'path'` form fails under the PowerShell SSH shell). Sync:

```
git push pc feature/macos-gestures:refs/heads/mac      # on the Mac
ssh <user>@<pc-address> 'cd C:\src\deskflow; git reset -q --hard mac'
```

The PC checkout is a build mirror only; never edit there.

## Installed on the PC (2026-12-04)

- Qt 6.12.1 `C:\Qt\6.12.1\msvc2022_64` via aqtinstall pinned to CI's commit `16db45a70b5905ad596941b223469bc86a56901e` with CI's `aqt.ini` (`AQT_CONFIG=C:\src\aqt.ini`). PyPI aqtinstall 3.3.0 fails on Qt 6.11+ (new repo layout, no `Updates.xml` checksum).
- vcpkg `C:\vcpkg` (bootstrapped, metrics off).
- VS 2022 Community + "Desktop development with C++" + Spectre libs (VS 2019 Community is also installed; unused). The VS installer refuses with exit code 8006 while Visual Studio is open.

## First build (2026-12-04)

- Script: `tools/windows/build.cmd` (copied to `C:\src\build.cmd`; `build.cmd configure` for a fresh configure). vcpkg manifest mode installs OpenSSL into `build\vcpkg_installed` on the first configure (~15 min).
- Result: `deskflow.exe`, `deskflow-core.exe`, `deskflow-daemon.exe` in `C:\src\deskflow\build\bin`, Qt + OpenSSL DLLs copied next to them.
- Tests: 28/29 pass. `ArchNetworkTests::setNoDelayOnSocket_returnsPreviousValue` fails (`ArchNetworkTests.cpp:473`: `setNoDelayOnSocket(true)` reports the option was already on). Our changes do not touch `arch`/`net`; treated as pre-existing / environment-specific, not investigated.
- Running a test exe by hand needs Qt bin and `build\bin` on PATH, otherwise exit code `-1073741515` (DLL not found).
- GUI apps cannot be started over SSH (no desktop session); the owner starts `deskflow.exe` on the PC.

## Update the PC with one command (2026-12-04)

```
tools/windows/update-pc.sh
```

- Pushes the committed `HEAD` to the PC (`pc` remote, branch `mac`, forced) and resets `C:\src\deskflow` to it. Uncommitted changes are not sent.
- Then runs `tools/windows/update.ps1` on the PC: stops `custom-deskflow.exe` and `deskflow-core.exe` started from `build\bin` (stock Deskflow is left alone), builds with `SKIP_TESTS=1`, and starts the app.
- The app is started through the scheduled task **Custom Deskflow** (interactive logon, no trigger, no time limit), because an SSH session has no desktop. `update.ps1` creates it on the first run. The user must be logged on to the PC.
- Over SSH `USERDOMAIN` is `WORKGROUP`; the task user comes from `WindowsIdentity.GetCurrent()` (`<PC>\<user>`).
- Verified: the app restarts, its core starts, and the client reconnects to the Mac server without any click on the PC.
- Service (2026-12-04): `tools/windows/install-service.ps1` (admin, once) installs the **Custom Deskflow** Windows service (`deskflow-daemon.exe` from `build\bin`, LocalSystem, auto start, restart on failure) and sets the GUI to service mode (`core/processMode=0`). `update.ps1` stops the service before building and starts it after. Stock Deskflow's own service "Deskflow" (stopped) is untouched.
  - Why: without it the core runs non-elevated, and Windows (UIPI) blocks its injected mouse input over elevated windows. Symptom (the owner, 2026-12-04): after a desktop-switch swipe the Windows cursor froze until the core restarted; elevated windows open on the PC: Task Manager, Windows Terminal, RustDesk.
  - Before the service, the first GUI start showed "Background service offline"; **Disable** set desktop mode.
- Logs: core `%LOCALAPPDATA%\Custom Deskflow\core.log` (Debug, set in `%APPDATA%\Custom Deskflow\Custom Deskflow.conf` `[log]`). The Windows clock was ~0.37 s behind the Mac on 2026-12-04.
- Unit tests: run `C:\src\deskflow\tools\windows\build.cmd` (the repo copy; `C:\src\build.cmd` is an old copy).
