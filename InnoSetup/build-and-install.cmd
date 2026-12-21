@echo off
setlocal
title VVV installer build

rem Builds InnoSetup\vvv.iss with Inno Setup 7, then runs the new setup
rem silently (no prompts, just the progress window).
rem The window stays open at the end so the exit codes remain visible.

set "ISCC=%LOCALAPPDATA%\Programs\Inno Setup 7\ISCC.exe"
set "REPO=%~dp0.."

rem silent setup: no prompts, progress window only.
rem /TASKS= disables all optional tasks, so the installed VVV 1.5 is kept
rem for testing and no desktop icon is created. Add a task if you want it,
rem e.g.: set "SETUP_ARGS=/SILENT /NORESTART /TASKS="desktopicon""
rem Use /VERYSILENT instead of /SILENT to hide the progress window too.
set "SETUP_ARGS=/SILENT /NORESTART /TASKS="

for /f "tokens=2 delims==" %%A in ('findstr /b "OutputBaseFilename=" "%~dp0vvv.iss"') do set "SETUP=%~dp0%%A.exe"
if not defined SETUP (
    echo ERROR: could not read OutputBaseFilename from vvv.iss
    goto :done
)

if not exist "%ISCC%" (
    echo ERROR: Inno Setup 7 compiler not found:
    echo        "%ISCC%"
    goto :done
)
if not exist "%REPO%\run-x64\vvv.exe" (
    echo ERROR: staged runtime not found in "%REPO%\run-x64"
    echo        run build.ps1 first.
    goto :done
)

tasklist /fi "imagename eq vvv.exe" 2>nul | findstr /i "vvv.exe" >nul
if not errorlevel 1 echo WARNING: vvv.exe is running - close it before installing.

pushd "%REPO%"
echo.
echo === building the installer ===
"%ISCC%" "InnoSetup\vvv.iss"
set "RC=%ERRORLEVEL%"
popd
if not "%RC%"=="0" (
    echo.
    echo ERROR: Inno Setup failed with exit code %RC%.
    goto :done
)

echo.
echo === running "%SETUP%" %SETUP_ARGS% ===
"%SETUP%" %SETUP_ARGS%
set "RC=%ERRORLEVEL%"
echo.
echo Installer finished with exit code %RC%.

:done
echo.
echo Press any key to close this window...
pause >nul
endlocal
