@echo off
rem ==========================================================================
rem  TomlLint build script
rem  Usage : build.bat [x64|Win32|ARM64] [test]   (default x64)
rem          "test" also builds and runs tests\unit_tests.cpp
rem  - Works from plain cmd / PowerShell (no Developer Prompt, no CMake needed)
rem  - Finds Visual Studio (2022 / 2026 ...) via vswhere, then calls cl.exe
rem ==========================================================================
setlocal EnableExtensions
set "RC=0"
cd /d "%~dp0"

set ARCH=%~1
if "%ARCH%"=="" set ARCH=x64
if /i "%ARCH%"=="x86"   set ARCH=Win32
if /i "%ARCH%"=="x64"   set VCARCH=x64
if /i "%ARCH%"=="Win32" set VCARCH=x86
if /i "%ARCH%"=="ARM64" set VCARCH=x64_arm64
if "%VCARCH%"=="" goto :badarch

rem ---- locate Visual Studio with C++ tools --------------------------------
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :novs

set "VSDIR="
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if "%VSDIR%"=="" goto :novc

set "VCVARS=%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat"
if not exist "%VCVARS%" goto :novc

echo [INFO] Visual Studio : %VSDIR%
echo [INFO] Target arch   : %ARCH% (%VCARCH%)

call "%VCVARS%" %VCARCH% >nul
if errorlevel 1 goto :err

rem ---- build ---------------------------------------------------------------
set "OBJ=build\%ARCH%\obj"
set "OUT=build\%ARCH%\Release"
if not exist "%OBJ%" mkdir "%OBJ%"
if not exist "%OUT%" mkdir "%OUT%"

rc /nologo /i src /fo "%OBJ%\TomlLint.res" src\TomlLint.rc
if errorlevel 1 goto :err

cl /nologo /std:c++17 /O2 /MT /EHsc /utf-8 /permissive- /W3 /LD ^
   /DNDEBUG /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN ^
   /Ivendor\npp /Ivendor\tomlplusplus ^
   /Fo"%OBJ%\\" src\TomlLint.cpp "%OBJ%\TomlLint.res" ^
   /Fe"%OUT%\TomlLint.dll" ^
   /link shlwapi.lib user32.lib
if errorlevel 1 goto :err

echo.
echo [OK] %OUT%\TomlLint.dll

if /i not "%~2"=="test" set "RC=0" & goto :end
if /i not "%ARCH%"=="x64" if /i not "%ARCH%"=="Win32" set "RC=0" & goto :end
echo.
echo [INFO] unit tests
cl /nologo /std:c++17 /O1 /EHsc /utf-8 /W3 /Ivendor\tomlplusplus /Isrc ^
   /Fo"%OBJ%\\" tests\unit_tests.cpp /Fe"%OBJ%\unit_tests.exe" >nul
if errorlevel 1 goto :err
"%OBJ%\unit_tests.exe"
if errorlevel 1 goto :err
set "RC=0" & goto :end

:badarch
echo [FAIL] unknown arch "%ARCH%". Use x64, Win32 or ARM64.
set "RC=1" & goto :end
:novs
echo [FAIL] vswhere.exe not found - Visual Studio is not installed.
set "RC=1" & goto :end
:novc
echo [FAIL] Visual Studio found, but C++ build tools are missing.
echo        Visual Studio Installer - Modify - check "Desktop development with C++".
set "RC=1" & goto :end
:err
echo [FAIL] build failed
set "RC=1" & goto :end

:end
if not defined NOPAUSE pause
exit /b %RC%
