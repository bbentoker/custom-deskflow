@echo off
rem SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
rem SPDX-License-Identifier: MIT
rem Custom Deskflow Windows build (driven over SSH from the Mac). Usage: build.cmd [configure]
rem Set SKIP_TESTS=1 to build without running the unit tests (used by update.ps1).
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set PATH=C:\Qt\6.12.1\msvc2022_64\bin;%PATH%
set VCPKG_ROOT=C:\vcpkg
cd /d C:\src\deskflow || exit /b 1
if "%1"=="configure" (
  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DDESKFLOW_DEV_IDENTITY=ON -DSKIP_BUILD_TESTS=ON ^
    -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-release ^
    -DCMAKE_PREFIX_PATH=C:\Qt\6.12.1\msvc2022_64 || exit /b 1
)
cmake --build build || exit /b 1
if "%SKIP_TESTS%"=="1" exit /b 0
set QT_QPA_PLATFORM=offscreen
ctest --test-dir build\src\unittests --output-on-failure
