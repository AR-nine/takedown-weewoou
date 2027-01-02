@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "WIILOAD=tcp:10.10.10.119"
set "LOADER=C:\devkitPro\tools\bin\wiiload.exe"
set "IMAGE=takedown_native_lan.wuhb"
set "CHECK="
set "WAIT=1"
:args
if "%~1"=="" goto locate
if /i "%~1"=="--release" (
  set "IMAGE=takedown_native.wuhb"
) else if /i "%~1"=="--check" (
  set "CHECK=1"
  set "WAIT="
) else if /i "%~1"=="--no-pause" (
  set "WAIT="
) else (
  echo Usage: send-wiiu-native.cmd [--release] [--check] [--no-pause]
  exit /b 64
)
shift /1
goto args

:locate
set "BUILD="
for %%D in ("%~dp0build-native" "%~dp0." "%~dp0..\..\build-native" "%USERPROFILE%\Documents\bur3\build-native") do (
  if not defined BUILD if exist "%%~fD\%IMAGE%" set "BUILD=%%~fD"
)
echo Wiiload: "%LOADER%"
echo Wii U:   %WIILOAD% port 4299
if not defined BUILD (
  echo Missing %IMAGE% in build-native or next to the sender.
  set "STATUS=3"
  goto end
)
echo Build:   "%BUILD%\%IMAGE%"
if not exist "%LOADER%" (
  echo Missing wiiload.exe. Check your devkitPro installation.
  set "STATUS=2"
  goto end
)
for %%I in ("%BUILD%\%IMAGE%") do if %%~zI LEQ 0 (
  echo Empty WUHB file.
  set "STATUS=3"
  goto end
)
if defined CHECK (
  echo Files OK. No network test or upload requested.
  exit /b 0
)
pushd "%BUILD%" || (
  echo Cannot enter build directory.
  set "STATUS=4"
  goto end
)
set "LOG=%BUILD%\send-wiiu-native.log"
echo Sending %IMAGE% now. Leave the Wii U on the HOME Menu.
> "%LOG%" echo [%DATE% %TIME%] "%LOADER%" "%BUILD%\%IMAGE%" to %WIILOAD%:4299
if errorlevel 1 (
  echo Could not write "%LOG%". Sending with console output only.
  goto console
)
"%LOADER%" "%IMAGE%" >> "%LOG%" 2>&1
set "STATUS=%ERRORLEVEL%"
>> "%LOG%" echo Wiiload exit code: %STATUS%
type "%LOG%"
echo Log: "%LOG%"
goto result
:console
"%LOADER%" "%IMAGE%"
set "STATUS=%ERRORLEVEL%"
:result
popd
if "%STATUS%"=="0" (
  echo Wiiload completed. Check the Wii U screen.
) else (
  echo Transfer failed. Exit code %STATUS%.
  echo Check the Wii U address, Aroma Wiiload plugin and TCP port 4299.
  echo A ping reply alone does not confirm that Wiiload is listening.
)
:end
if defined WAIT pause
exit /b %STATUS%
