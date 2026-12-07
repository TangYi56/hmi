@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem shift also shifts %0, so capture the script directory before parsing args.
set "SCRIPT_DIR=%~dp0"

rem Flash HoneyGUI romfs for the UI root selected by honeygui-designer-target.json.
rem Usage: flash-win32-romfs.bat COM39
rem Optional: FW, ADDR, BAUD, MPCLI_EXE, DRY, NOPAUSE

if exist "%SCRIPT_DIR%..\prj.conf" (
  for %%I in ("%SCRIPT_DIR%..\..") do set "WS_ROOT=%%~fI"
) else (
  for %%I in ("%SCRIPT_DIR%..") do set "WS_ROOT=%%~fI"
)

if not "%~1"=="" set "PORT=%~1"

if not defined MPCLI_EXE set "MPCLI_EXE=%SCRIPT_DIR%tool\mpcli\mpcli.exe"
if not defined BAUD set "BAUD=2000000"

set "PY=python"
where py >nul 2>&1 && set "PY=py -3"
where python >nul 2>&1 || where py >nul 2>&1 || (
  echo [flash-romfs] Python not found 1>&2
  goto :fail
)

if not defined FW (
  for /f "usebackq tokens=1,* delims==" %%A in (`%PY% "%WS_ROOT%\ui\tools\release-kit\honeygui_target.py" resolve --format bat 2^>nul`) do (
    set "%%A=%%B"
  )
  if defined HONEYGUI_ROMFS set "FW=!HONEYGUI_ROMFS!"
  if defined HONEYGUI_ROMFS_ADDR set "ADDR=!HONEYGUI_ROMFS_ADDR!"
)
if not defined ADDR set "ADDR=0x704D1000"

if not defined PORT (
  echo [flash-romfs] Missing COM port. Usage: scripts\flash-win32-romfs.bat COMx 1>&2
  goto :fail
)
if not exist "%MPCLI_EXE%" (
  echo [flash-romfs] mpcli.exe not found: %MPCLI_EXE% 1>&2
  goto :fail
)
if not exist "%FW%" (
  echo [flash-romfs] Firmware not found: %FW% 1>&2
  echo [flash-romfs] Run Designer Simulate on the configured UI first. 1>&2
  goto :fail
)

echo [flash-romfs] exe  = %MPCLI_EXE%
echo [flash-romfs] port = %PORT%   addr = %ADDR%   baud = %BAUD%
echo [flash-romfs] fw   = %FW%
if defined HONEYGUI_UI_DIR echo [flash-romfs] UI   = %HONEYGUI_UI_DIR%

pushd "%SCRIPT_DIR%tool\mpcli" >nul || goto :fail

if /I "%DRY%"=="1" (
  echo [flash-romfs][dry-run] "%MPCLI_EXE%" -c %PORT% -T RTL87X3G -M 5 -p -A %ADDR% -F "%FW%" -b %BAUD% -r -u -d
  set "RC=0"
) else (
  "%MPCLI_EXE%" -c %PORT% -T RTL87X3G -M 5 -p -A %ADDR% -F "%FW%" -b %BAUD% -r -u -d
  set "RC=!ERRORLEVEL!"
)

popd >nul
goto :done

:fail
set "RC=1"

:done
if /I not "%NOPAUSE%"=="1" (
  echo.
  pause
)
endlocal & exit /b %RC%
