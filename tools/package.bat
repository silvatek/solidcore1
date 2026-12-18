@echo off
setlocal EnableExtensions
rem Cook and stage the SolidCore1 Win64 Development game.
rem
rem Usage:
rem   tools\package.bat
rem   tools\package.bat <agent-id>
rem
rem The agent id is the first argument, otherwise SOLID_AGENT_ID.
rem When both are unset the holder word is Build.
rem When this script finishes it writes Free.
rem Maps, editor content, and always-cooked folders come from Config\DefaultGame.ini.
rem
rem Optional env:
rem   UE_ROOT          Engine root (default: C:\Program Files\Epic Games\UE_5.8)
rem   PROJECT          Path to .uproject (default: this repo's SolidCore1.uproject)
rem   SOLID_AGENT_ID   Holder word when no argument is passed

if not defined UE_ROOT set "UE_ROOT=C:\Program Files\Epic Games\UE_5.8"

set "SCRIPT_DIR=%~dp0"
if not defined PROJECT set "PROJECT=%SCRIPT_DIR%..\SolidCore1.uproject"
for %%I in ("%PROJECT%") do set "PROJECT=%%~fI"
for %%I in ("%SCRIPT_DIR%..\Saved\Packaged") do set "ARCHIVE=%%~fI"

set "UAT=%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat"
if not exist "%UAT%" (
  echo ERROR: RunUAT.bat not found at:
  echo   %UAT%
  echo Set UE_ROOT to your engine install and retry.
  exit /b 1
)
if not exist "%PROJECT%" (
  echo ERROR: Project not found at:
  echo   %PROJECT%
  echo Set PROJECT to your SolidCore1.uproject and retry.
  exit /b 1
)

set "HOLDER=%~1"
if "%HOLDER%"=="" set "HOLDER=%SOLID_AGENT_ID%"
set "LOCKWORD=%HOLDER%"
if "%LOCKWORD%"=="" set "LOCKWORD=Build"
set "LOCKPY=%SCRIPT_DIR%ue_lock.py"
if "%HOLDER%"=="" (
  python "%LOCKPY%" acquire Build --build --default
) else (
  python "%LOCKPY%" acquire "%HOLDER%" --build
)
if errorlevel 1 exit /b 1

echo Packaging SolidCore1 Win64 Development
echo Project: %PROJECT%
echo Engine:  %UE_ROOT%
echo Archive: %ARCHIVE%
echo.

call "%UAT%" BuildCookRun -project="%PROJECT%" -noP4 -utf8output -platform=Win64 -clientconfig=Development -target=SolidCore1 -build -cook -stage -pak -archive -archivedirectory="%ARCHIVE%"
set "ERR=%ERRORLEVEL%"
python "%LOCKPY%" release "%LOCKWORD%"
if errorlevel 1 if "%ERR%"=="0" set "ERR=1"
exit /b %ERR%
