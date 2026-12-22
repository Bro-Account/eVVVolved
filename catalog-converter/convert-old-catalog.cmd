@echo off
setlocal

if "%~1"=="" (
    echo Usage: convert-old-catalog.cmd "old-catalog.vvv" [more-catalogs.vvv ...] [-Force]
    echo.
    echo Converts one or many old catalogs. Wildcards work too, e.g. "D:\Cats\*.vvv".
    echo Each new catalog is written next to its old one as ^<name^>-fb5.vvv.
    echo You can also drag old catalog files onto this .cmd file.
    echo.
    pause
    exit /b 1
)

set "POWERSHELL=%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe"
"%POWERSHELL%" -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0convert-old-catalog.ps1" %*
set "CODE=%ERRORLEVEL%"

if not "%CODE%"=="0" (
    echo.
    pause
)

exit /b %CODE%
