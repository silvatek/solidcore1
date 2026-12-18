@echo off
setlocal EnableExtensions
rem Launch SolidCore1 in Play In Editor and hold ue.lock until the editor exits.
rem
rem Launches only when ue.lock is missing or its word is Free. Then writes PIE,
rem starts the squad proxy, starts Unreal Editor with -immersive (the switch
rem that opens the editor and starts PIE), waits until UnrealEditor.exe has
rem exited, terminates the squad proxy, and writes Free.
rem Any other word leaves the lock unchanged and does not start the editor.
rem
rem Usage:
rem   tools\pie.bat
rem   tools\pie.bat -log
rem   tools\pie.bat -DebugShot
rem
rem -DebugShot runs the current debug shot once the world is ready, writes the
rem playshot, and quits the editor. The lock is released when the process exits.
rem
rem Optional env:
rem   UE_ROOT   Engine root (default: C:\Program Files\Epic Games\UE_5.8)
rem   PROJECT   Path to .uproject (default: this repo's SolidCore1.uproject)
rem
rem Extra arguments are passed through to UnrealEditor.exe.

if not defined UE_ROOT set "UE_ROOT=C:\Program Files\Epic Games\UE_5.8"

set "SCRIPT_DIR=%~dp0"
if not defined PROJECT set "PROJECT=%SCRIPT_DIR%..\SolidCore1.uproject"
for %%I in ("%PROJECT%") do set "PROJECT=%%~fI"

set "LOCKPY=%SCRIPT_DIR%ue_lock.py"

set "EDITOR=%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EDITOR%" (
  echo ERROR: UnrealEditor not found at:
  echo   %EDITOR%
  echo Set UE_ROOT to your engine install and retry.
  exit /b 1
)
if not exist "%PROJECT%" (
  echo ERROR: Project not found at:
  echo   %PROJECT%
  echo Set PROJECT to your SolidCore1.uproject and retry.
  exit /b 1
)

python "%LOCKPY%" acquire PIE --session
if errorlevel 1 exit /b 1

call :FindSquadProxy
if not defined PROXY (
  echo ERROR: SolidSquadProxy.exe was not found under:
  echo   %SCRIPT_DIR%..\Source\Server\SolidSquadProxy\build
  echo Build the squad proxy, then run tools\pie.bat again.
  set "ERR=1"
  goto EditorClosed
)

echo Squad proxy: %PROXY%
set "PROXY_PID="
for /f "usebackq delims=" %%P in (`powershell -NoProfile -Command "Write-Output (Start-Process -FilePath $env:PROXY -WindowStyle Hidden -PassThru).Id"`) do set "PROXY_PID=%%P"
echo %PROXY_PID%| findstr /R "^[0-9][0-9]*$" >nul
if errorlevel 1 (
  echo ERROR: SolidSquadProxy did not start.
  set "PROXY_PID="
  set "ERR=1"
  goto EditorClosed
)

ping -n 2 127.0.0.1 >nul
tasklist /FI "PID eq %PROXY_PID%" /NH 2>nul | find /I "SolidSquadProxy.exe" >nul
if errorlevel 1 (
  echo ERROR: SolidSquadProxy exited. Port 8080 may already be in use.
  set "PROXY_PID="
  set "ERR=1"
  goto EditorClosed
)

echo Launching Play In Editor ^(-immersive^)
echo Project: %PROJECT%
echo Engine:  %UE_ROOT%
echo.

"%EDITOR%" "%PROJECT%" -immersive %*
set "ERR=%ERRORLEVEL%"

echo Editor launch returned ^(%ERR%^). Waiting until UnrealEditor.exe has exited.

:WaitForEditor
tasklist /FI "IMAGENAME eq UnrealEditor.exe" /NH 2>nul | find /I "UnrealEditor.exe" >nul
if errorlevel 1 goto EditorClosed
ping -n 3 127.0.0.1 >nul
goto WaitForEditor

:EditorClosed
if defined PROXY_PID taskkill /PID %PROXY_PID% /T /F >nul 2>&1
python "%LOCKPY%" release PIE
if errorlevel 1 if "%ERR%"=="0" set "ERR=1"
exit /b %ERR%

:FindSquadProxy
set "PROXY_DIR=%SCRIPT_DIR%..\Source\Server\SolidSquadProxy\build"
set "PROXY="
if exist "%PROXY_DIR%\Release\SolidSquadProxy.exe" set "PROXY=%PROXY_DIR%\Release\SolidSquadProxy.exe"
if not defined PROXY if exist "%PROXY_DIR%\Debug\SolidSquadProxy.exe" set "PROXY=%PROXY_DIR%\Debug\SolidSquadProxy.exe"
if not defined PROXY if exist "%PROXY_DIR%\SolidSquadProxy.exe" set "PROXY=%PROXY_DIR%\SolidSquadProxy.exe"
if defined PROXY for %%I in ("%PROXY%") do set "PROXY=%%~fI"
exit /b 0
