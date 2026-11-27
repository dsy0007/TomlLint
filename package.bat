@echo off
rem Usage: package.bat [x64|Win32|ARM64 ...]     e.g. package.bat x64 Win32 ARM64
rem Builds the given architectures, then creates dist\*.zip, SHA256SUMS.txt and nppPluginList entries.
setlocal
set "ARCHS=%*"
if "%ARCHS%"=="" set "ARCHS=x64"
set "ARCHS=%ARCHS: =,%"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0package.ps1" -Arch %ARCHS% -Build
set "RC=%ERRORLEVEL%"
if not defined NOPAUSE pause
exit /b %RC%
