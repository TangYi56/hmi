@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem Windows counterpart of build.sh.
rem UI 根由仓库根 honeygui-designer-target.json 的 target 决定（HONEYGUI_UI_DIR）。
rem
rem Usage:
rem   scripts\build.bat
rem   scripts\build.bat -p
rem   scripts\build.bat --pristine
rem   set BOARD=rtl87x3g_evb && scripts\build.bat
rem   set DRY=1 && scripts\build.bat

rem This branch serves two layouts: <workspace>\applications\scripts (app root
rem is the parent of scripts) and <workspace>\scripts (app root is applications).
for %%I in ("%~dp0..") do set "APP_ROOT=%%~fI"
if exist "%APP_ROOT%\CMakeLists.txt" goto :app_root_ready
if exist "%APP_ROOT%\applications\CMakeLists.txt" set "APP_ROOT=%APP_ROOT%\applications"
:app_root_ready
for %%I in ("%APP_ROOT%\..") do set "WS_ROOT=%%~fI"

if not defined BOARD set "BOARD=rtl87x3g_evb"
set "PRISTINE="

:parse_args
if "%~1"=="" goto :load_target
if /I "%~1"=="-p" (
  set "PRISTINE=-p"
  shift
  goto :parse_args
)
if /I "%~1"=="--pristine" (
  set "PRISTINE=-p"
  shift
  goto :parse_args
)

echo [build] Unknown argument: %~1 1>&2
exit /b 1

:load_target
set "HONEYGUI_UI_DIR="
set "HONEYGUI_CONFIG="
set "PY="
if defined HONEYGUI_PYTHON (
  set PY="%HONEYGUI_PYTHON%"
) else (
  where py >nul 2>&1 && set "PY=py -3"
  if not defined PY where python >nul 2>&1 && set "PY=python"
)

if defined HONEYGUI_BUILD_UI_DIR (
  set "HONEYGUI_UI_DIR=%HONEYGUI_BUILD_UI_DIR%"
  goto validate_ui
)

if exist "%WS_ROOT%\honeygui-designer-target.json" if exist "%WS_ROOT%\ui\tools\release-kit\honeygui_target.py" (
  if not defined PY (
    echo [build] Python not found; needed to read honeygui-designer-target.json 1>&2
    exit /b 1
  )
  rem 同步 Designer project.json 标记并解析 UI 根
  for /f "usebackq tokens=1,* delims==" %%A in (`call %PY% "%WS_ROOT%\ui\tools\release-kit\honeygui_target.py" apply --format bat 2^>nul`) do (
    set "%%A=%%B"
  )
  if not defined HONEYGUI_UI_DIR (
    echo [build] Failed to resolve honeygui-designer-target.json 1>&2
    %PY% "%WS_ROOT%\ui\tools\release-kit\honeygui_target.py" apply --format bat
    exit /b 1
  )
  goto validate_ui
)

rem 旧工作区缺失 honeygui-designer-target.json 或 release-kit 时无感回退默认 ui
set "HONEYGUI_UI_DIR=ui"

:validate_ui
if not exist "%WS_ROOT%\%HONEYGUI_UI_DIR%\CMakeLists.txt" (
  echo [build] Missing UI CMakeLists.txt: %HONEYGUI_UI_DIR% 1>&2
  exit /b 1
)
if defined PY if exist "%WS_ROOT%\ui\tools\release-kit\check_view_lifecycle.py" (
  %PY% "%WS_ROOT%\ui\tools\release-kit\check_view_lifecycle.py" "%WS_ROOT%\%HONEYGUI_UI_DIR%"
  if errorlevel 1 exit /b 1
)

rem Optional per-UI Kconfig fragment (e.g. widgets only that UI needs).
rem Listed first so release-level fragments (display profile) still win.
set "UI_CONF=%WS_ROOT%\%HONEYGUI_UI_DIR%\firmware.conf"
if exist "%UI_CONF%" (
  set "UI_CONF=!UI_CONF:\=/!"
  if defined HONEYGUI_EXTRA_CONF_FILE (
    set "HONEYGUI_EXTRA_CONF_FILE=!UI_CONF!;!HONEYGUI_EXTRA_CONF_FILE!"
  ) else (
    set "HONEYGUI_EXTRA_CONF_FILE=!UI_CONF!"
  )
  echo [build] UI Kconfig fragment = !UI_CONF!
)

rem Optional per-UI devicetree overlay (appended after board default overlay).
set "UI_OVERLAY=%WS_ROOT%\%HONEYGUI_UI_DIR%\firmware.overlay"
if exist "%UI_OVERLAY%" (
  set "UI_OVERLAY=!UI_OVERLAY:\=/!"
  if defined HONEYGUI_EXTRA_DTC_OVERLAY_FILE (
    set "HONEYGUI_EXTRA_DTC_OVERLAY_FILE=!UI_OVERLAY!;!HONEYGUI_EXTRA_DTC_OVERLAY_FILE!"
  ) else (
    set "HONEYGUI_EXTRA_DTC_OVERLAY_FILE=!UI_OVERLAY!"
  )
  echo [build] UI DTC overlay = !UI_OVERLAY!
)

rem UI 根相对上次 cmake cache 变化时强制 pristine
if exist "%APP_ROOT%\build\CMakeCache.txt" (
  findstr /X /C:"HONEYGUI_UI_DIR:STRING=!HONEYGUI_UI_DIR!" "%APP_ROOT%\build\CMakeCache.txt" >nul 2>&1
  if errorlevel 1 (
    echo [build] HONEYGUI_UI_DIR changed -^> forcing pristine rebuild
    set "PRISTINE=-p"
  )
)

:run
rem SDK post-build invokes bash for MP version/MD5 naming. Desktop launchers
rem may not inherit Git Bash in PATH even when Git for Windows is installed.
where bash >nul 2>&1
if errorlevel 1 (
  if exist "%ProgramFiles%\Git\bin\bash.exe" (
    set "PATH=%ProgramFiles%\Git\bin;%ProgramFiles%\Git\usr\bin;!PATH!"
  ) else if exist "%LocalAppData%\Programs\Git\bin\bash.exe" (
    set "PATH=%LocalAppData%\Programs\Git\bin;%LocalAppData%\Programs\Git\usr\bin;!PATH!"
  ) else (
    echo [build] Git Bash is required by the SDK post-build. Install Git for Windows or add bash to PATH. 1>&2
    exit /b 1
  )
)
set "BUILD_DIR=%APP_ROOT%\build"
if defined HONEYGUI_BUILD_DIR set "BUILD_DIR=%HONEYGUI_BUILD_DIR%"
if defined PRISTINE (
  echo [build] board = %BOARD%   mode = pristine   UI = %HONEYGUI_UI_DIR%
) else (
  echo [build] board = %BOARD%   UI = %HONEYGUI_UI_DIR%
)
echo [build] config = %HONEYGUI_CONFIG%

pushd "%APP_ROOT%" >nul || (
  echo [build] Cannot enter application directory: %APP_ROOT% 1>&2
  exit /b 1
)

set "CMAKE_EXTRA_ARGS=-DHONEYGUI_UI_DIR=%HONEYGUI_UI_DIR%"
if defined HONEYGUI_EXTRA_CONF_FILE (
  set "CMAKE_EXTRA_ARGS=!CMAKE_EXTRA_ARGS! "-DEXTRA_CONF_FILE=!HONEYGUI_EXTRA_CONF_FILE!""
)
if defined HONEYGUI_EXTRA_DTC_OVERLAY_FILE (
  set "CMAKE_EXTRA_ARGS=!CMAKE_EXTRA_ARGS! "-DEXTRA_DTC_OVERLAY_FILE=!HONEYGUI_EXTRA_DTC_OVERLAY_FILE!""
)

if /I "%DRY%"=="1" (
  echo [build][dry-run] west build -d "%BUILD_DIR%" -b "%BOARD%" %PRISTINE% -- !CMAKE_EXTRA_ARGS!
  set "RC=0"
) else (
  west build -d "%BUILD_DIR%" -b "%BOARD%" %PRISTINE% -- !CMAKE_EXTRA_ARGS!
  set "RC=!ERRORLEVEL!"
)

popd >nul
endlocal & exit /b %RC%
