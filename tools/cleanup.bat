@echo off
setlocal EnableExtensions
rem Remove playshots, logs, and GameData items older than a couple of days.
rem
rem Usage:
rem   tools\cleanup.bat
rem   tools\cleanup.bat --days 2
rem   tools\cleanup.bat --dry-run

set "SCRIPT_DIR=%~dp0"
python "%SCRIPT_DIR%cleanup.py" %*
exit /b %ERRORLEVEL%
