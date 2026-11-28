@echo off
rem ===========================================================================
rem  SonobusTW - one-click Windows build
rem  Double-click this file (it lives in the "sonobus" folder).
rem  Result: dist-win\SonobusTW-<version>-Windows.zip  (SonobusTW.exe + READ ME)
rem  See WINDOWS-BUILD.txt for what to install first.
rem ===========================================================================
setlocal EnableExtensions
cd /d "%~dp0"
title SonobusTW Windows build

echo.
echo === SonobusTW Windows build ===
echo.

where cmake >nul 2>nul
if errorlevel 1 (
  echo [PROBLEM] CMake was not found.
  echo           Install it from https://cmake.org/download/ and tick
  echo           "Add CMake to the system PATH", then run this again.
  goto fail
)

if exist "..\asiosdk\common\asio.h" (
  echo [OK] ASIO SDK found - building WITH ASIO support.
) else (
  echo [NOTE] ASIO SDK not found next to this folder ^(..\asiosdk\common\asio.h^).
  echo        Building WITHOUT ASIO ^(Windows Audio only^). See WINDOWS-BUILD.txt, step 3.
)
echo.

echo --- Step 1 of 3: preparing the build (first time takes a few minutes) ---
cmake -S . -B build-win -G "Visual Studio 17 2022" -A x64
if errorlevel 1 (
  echo.
  echo [PROBLEM] Preparing the build failed. Is "Visual Studio 2022 Build Tools"
  echo           installed with "Desktop development with C++"? See WINDOWS-BUILD.txt.
  goto fail
)

echo.
echo --- Step 2 of 3: building SonobusTW (10-30 minutes the first time) ---
cmake --build build-win --config Release --target SonoBus_Standalone --parallel
if errorlevel 1 (
  echo.
  echo [PROBLEM] The build failed. Scroll up to the first "error" line.
  goto fail
)

set "EXE=build-win\SonoBus_artefacts\Release\Standalone\SonobusTW.exe"
if not exist "%EXE%" (
  echo [PROBLEM] The build finished but %EXE% is missing.
  goto fail
)

echo.
echo --- Step 3 of 3: packing the ZIP ---
set "TWVER="
if exist "build-win\tw-version-string.txt" set /p TWVER=<"build-win\tw-version-string.txt"
if "%TWVER%"=="" set "TWVER=unknown"

set "OUTNAME=SonobusTW-%TWVER%-Windows"
set "OUTDIR=dist-win\%OUTNAME%"
if exist "%OUTDIR%" rmdir /s /q "%OUTDIR%"
mkdir "%OUTDIR%"
copy /y "%EXE%" "%OUTDIR%\SonobusTW.exe" >nul
copy /y "windows-tw\READ ME FIRST (Windows).txt" "%OUTDIR%\READ ME FIRST.txt" >nul
if exist "dist-win\%OUTNAME%.zip" del /q "dist-win\%OUTNAME%.zip"
powershell -NoProfile -Command "Compress-Archive -Path 'dist-win\%OUTNAME%\*' -DestinationPath 'dist-win\%OUTNAME%.zip'"
if errorlevel 1 (
  echo [PROBLEM] Making the ZIP failed - the app itself is in %OUTDIR%
  goto fail
)

echo.
echo === DONE ===
echo   App:  %CD%\%OUTDIR%\SonobusTW.exe
echo   ZIP:  %CD%\dist-win\%OUTNAME%.zip
echo.
explorer "dist-win"
pause
exit /b 0

:fail
echo.
echo Build stopped. Nothing was installed or changed outside this folder.
pause
exit /b 1
