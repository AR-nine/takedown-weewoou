@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "WIILOAD=tcp:10.10.10.119"
set "LOADER=C:\devkitPro\tools\bin\wiiload.exe"
set "DIR=%~dp0..\..\build-native"
if exist "%~dp0build-native\takedown_native_lan.wuhb" set "DIR=%~dp0build-native"
if exist "%~dp0takedown_native_lan.wuhb" set "DIR=%~dp0."
set "IMAGE=takedown_native_lan.wuhb"
if /i "%~1"=="--release" set "IMAGE=takedown_native.wuhb"
if not exist "%LOADER%" exit /b 2
if not exist "%DIR%\%IMAGE%" exit /b 3
pushd "%DIR%" || exit /b 4
echo Wiiload %IMAGE% to %WIILOAD%
if /i "%~1"=="--check" goto checked
if /i "%~2"=="--check" goto checked
"%LOADER%" "%IMAGE%"
set "STATUS=%ERRORLEVEL%"
popd
exit /b %STATUS%
:checked
echo Check passed. No transfer.
popd
exit /b 0
