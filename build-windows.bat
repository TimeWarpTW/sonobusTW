@echo off
rem ===========================================================================
rem  SonobusTW - one-click Windows build
rem  Double-click this file (it lives in the "sonobus" folder).
rem  Result: dist-win\SonobusTW-<version>-Setup.exe   (installer - needs Inno Setup 6)
rem          dist-win\SonobusTW-<version>-Windows.zip (portable: SonobusTW.exe + READ ME)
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

echo --- Step 1 of 4: preparing the build (first time takes a few minutes) ---
cmake -S . -B build-win -G "Visual Studio 17 2022" -A x64
if errorlevel 1 (
  echo.
  echo [PROBLEM] Preparing the build failed. Is "Visual Studio 2022 Build Tools"
  echo           installed with "Desktop development with C++"? See WINDOWS-BUILD.txt.
  goto fail
)

echo.
echo --- Step 2 of 4: building SonobusTW (10-30 minutes the first time) ---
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
echo --- Step 3 of 4: packing the ZIP ---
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
echo --- Step 4 of 4: making the installer (SonobusTW-%TWVER%-Setup.exe) ---
set "ISCC="
if exist "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" set "ISCC=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if exist "%ProgramFiles%\Inno Setup 6\ISCC.exe" set "ISCC=%ProgramFiles%\Inno Setup 6\ISCC.exe"
if exist "%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe" set "ISCC=%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe"
set "SETUPEXE="
if not defined ISCC (
  echo [NOTE] Inno Setup 6 is not installed, so no installer was made.
  echo        Install it from https://jrsoftware.org/isdl.php and run this again.
  goto done
)
rem the app icon that the build made, for the installer's own icon
set "ICONARG="
for /r "build-win" %%I in (icon.ico) do if exist "%%I" set ICONARG="/DIconFile=%%I"
"%ISCC%" /Q "/DAppVersion=%TWVER%" "/DSourceDir=%CD%\%OUTDIR%" "/DOutDir=%CD%\dist-win" %ICONARG% "windows-tw\SonobusTW.iss"
if errorlevel 1 (
  echo [PROBLEM] Making the installer failed - the ZIP above still works.
  goto done
)
set "SETUPEXE=%CD%\dist-win\SonobusTW-%TWVER%-Setup.exe"

:done
echo.
echo === DONE ===
if defined SETUPEXE echo   Installer:  %SETUPEXE%
echo   ZIP:        %CD%\dist-win\%OUTNAME%.zip
echo   App:        %CD%\%OUTDIR%\SonobusTW.exe
echo.
explorer "dist-win"
pause
exit /b 0

:fail
echo.
echo Build stopped. Nothing was installed or changed outside this folder.
pause
exit /b 1
