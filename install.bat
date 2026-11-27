@echo off
rem ==========================================================================
rem  TomlLint installer
rem  Usage : install.bat [x64|Win32|ARM64] ["Notepad++ install dir"]
rem  - Auto-elevates (UAC prompt) when not running as Administrator
rem  - Auto-detects Notepad++ in Program Files / Program Files (x86)
rem ==========================================================================
setlocal EnableExtensions
cd /d "%~dp0"

set "ARCH=%~1"
if "%ARCH%"=="" set "ARCH=x64"
set "NPP=%~2"
set "ELEVATED=%~3"

set "SRC=%~dp0build\%ARCH%\Release\TomlLint.dll"
if not exist "%SRC%" goto :nosrc

rem ---- find Notepad++ ------------------------------------------------------
if not "%NPP%"=="" goto :checknpp
set "NPP=%ProgramFiles%\Notepad++"
if exist "%NPP%\notepad++.exe" goto :checknpp
set "NPP=%ProgramFiles(x86)%\Notepad++"
:checknpp
if not exist "%NPP%\notepad++.exe" goto :nonpp

rem ---- admin check / self-elevate -----------------------------------------
net session >nul 2>&1
if not errorlevel 1 goto :admin
if /i "%ELEVATED%"=="elevated" goto :noadmin
echo [INFO] Administrator rights required - requesting elevation (UAC)...
powershell -NoProfile -ExecutionPolicy Bypass -Command "Start-Process -FilePath '%~f0' -ArgumentList '%ARCH%','\"%NPP%\"','elevated' -Verb RunAs"
exit /b 0

:admin
echo [INFO] Notepad++ : %NPP%
echo [INFO] Source    : %SRC%

tasklist /FI "IMAGENAME eq notepad++.exe" 2>nul | find /i "notepad++.exe" >nul
if not errorlevel 1 goto :running

rem NOTE: "if errorlevel" checks the LAST command only - check each step separately
if exist "%NPP%\plugins\TomlLint\" goto :copy
mkdir "%NPP%\plugins\TomlLint"
if errorlevel 1 goto :fail_mkdir

:copy
copy /Y "%SRC%" "%NPP%\plugins\TomlLint\TomlLint.dll"
if errorlevel 1 goto :fail

echo [OK] installed: %NPP%\plugins\TomlLint\TomlLint.dll
goto :end

:nosrc
echo [FAIL] %SRC% not found. Run build.bat %ARCH% first.
goto :end
:nonpp
echo [FAIL] notepad++.exe not found in "%NPP%".
echo        Usage: install.bat x64 "D:\path\to\Notepad++"
goto :end
:noadmin
echo [FAIL] elevation failed - run PowerShell as Administrator.
goto :end
:running
echo [FAIL] Notepad++ is running. Close it and run install.bat again.
goto :end
:fail_mkdir
echo [FAIL] cannot create %NPP%\plugins\TomlLint
goto :end
:fail
echo [FAIL] copy failed (DLL in use? close Notepad++ and retry)
:end
if not defined NOPAUSE pause
exit /b
