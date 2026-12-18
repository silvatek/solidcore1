@echo off
setlocal EnableExtensions
rem Start the squad proxy, then the packaged Win64 Development game.
rem
rem The packaged game does not use the Unreal Editor, so this script does not
rem take the editor lock.
rem
rem Usage:
rem   tools\play.bat [game arguments]
rem
rem The game is Saved\Packaged\Windows\SolidCore1.exe from tools\package.bat.
rem Arguments are passed through, as tools\pie.bat does. For example:
rem   tools\play.bat -Autoplay=Playshot
rem When SolidCore1.exe has exited, the squad proxy is stopped.

set "SCRIPT_DIR=%~dp0"
for %%I in ("%SCRIPT_DIR%..\Saved\Packaged\Windows\SolidCore1.exe") do set "GAME=%%~fI"
for %%I in ("%SCRIPT_DIR%..\Saved\Packaged\Windows") do set "GAME_DIR=%%~fI"

if not exist "%GAME%" (
  echo ERROR: Packaged game not found at:
  echo   %GAME%
  echo Run tools\package.bat, then tools\play.bat again.
  exit /b 1
)

call :FindSquadProxy
if not defined PROXY (
  echo ERROR: SolidSquadProxy.exe was not found under:
  echo   %SCRIPT_DIR%..\Source\Server\SolidSquadProxy\build
  echo Build the squad proxy, then run tools\play.bat again.
  exit /b 1
)

echo Squad proxy: %PROXY%
set "PROXY_PID="
for /f "usebackq delims=" %%P in (`powershell -NoProfile -Command "Write-Output (Start-Process -FilePath $env:PROXY -WindowStyle Hidden -PassThru).Id"`) do set "PROXY_PID=%%P"
echo %PROXY_PID%| findstr /R "^[0-9][0-9]*$" >nul
if errorlevel 1 (
  echo ERROR: SolidSquadProxy did not start.
  set "PROXY_PID="
  set "ERR=1"
  goto GameClosed
)

ping -n 2 127.0.0.1 >nul
tasklist /FI "PID eq %PROXY_PID%" /NH 2>nul | find /I "SolidSquadProxy.exe" >nul
if errorlevel 1 (
  echo ERROR: SolidSquadProxy exited. Port 8080 may already be in use.
  set "PROXY_PID="
  set "ERR=1"
  goto GameClosed
)

echo Launching packaged game
echo Game: %GAME%
if not "%~1"=="" echo Arguments: %*
echo.

pushd "%GAME_DIR%"
"%GAME%" %*
set "ERR=%ERRORLEVEL%"
popd

echo Packaged game returned ^(%ERR%^). Waiting until SolidCore1.exe has exited.
ping -n 2 127.0.0.1 >nul

:WaitForGame
tasklist /FI "IMAGENAME eq SolidCore1.exe" /NH 2>nul | find /I "SolidCore1.exe" >nul
if errorlevel 1 goto GameClosed
ping -n 3 127.0.0.1 >nul
goto WaitForGame

:GameClosed
if defined PROXY_PID taskkill /PID %PROXY_PID% /T /F >nul 2>&1
exit /b %ERR%

:FindSquadProxy
set "PROXY_DIR=%SCRIPT_DIR%..\Source\Server\SolidSquadProxy\build"
set "PROXY="
if exist "%PROXY_DIR%\Release\SolidSquadProxy.exe" set "PROXY=%PROXY_DIR%\Release\SolidSquadProxy.exe"
if not defined PROXY if exist "%PROXY_DIR%\Debug\SolidSquadProxy.exe" set "PROXY=%PROXY_DIR%\Debug\SolidSquadProxy.exe"
if not defined PROXY if exist "%PROXY_DIR%\SolidSquadProxy.exe" set "PROXY=%PROXY_DIR%\SolidSquadProxy.exe"
if defined PROXY for %%I in ("%PROXY%") do set "PROXY=%%~fI"
exit /b 0
