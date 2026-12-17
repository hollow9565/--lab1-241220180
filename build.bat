@echo off
rem Build script: compile the desktop GUI and the test executables with MSVC.
rem VCVARS is located through vswhere, with a VS 2022 Community fallback.
pushd "%~dp0"
setlocal

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSPATH="
if exist "%VSWHERE%" (
  for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
)
if not defined VSPATH set "VSPATH=C:\Program Files\Microsoft Visual Studio\2022\Community"
set "VCVARS=%VSPATH%\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VCVARS%" (
  echo [ERROR] vcvars64.bat not found: "%VCVARS%"
  exit /b 1
)
call "%VCVARS%" >nul
if errorlevel 1 exit /b 1

set "SRC=src\app.cpp src\core.cpp src\data\store.cpp src\data\seed.cpp src\domain\clock.cpp src\domain\text_util.cpp src\domain\types.cpp src\service\activity_service.cpp src\service\audit_notify.cpp src\service\auth_service.cpp src\service\checkin_service.cpp src\service\inventory_service.cpp src\service\legacy_diagnostics.cpp src\service\refund_service.cpp src\service\report_service.cpp src\service\scheduler.cpp src\service\trade_service.cpp src\service\waitlist_service.cpp"

set "UI=src\ui\canvas.cpp src\ui\widgets.cpp src\ui\app_window.cpp src\ui\view_login.cpp src\ui\view_participant.cpp src\ui\view_organizer.cpp src\ui\view_checkin.cpp src\ui\view_admin.cpp"

if not exist build mkdir build
if not exist build\test mkdir build\test

echo [1/4] building ticket_gui.exe ...
cl /nologo /std:c++17 /utf-8 /EHsc /W3 /O2 /Zi ^
 /DUNICODE /D_UNICODE /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /I. ^
 /Fo:build\ /Fe:build\ticket_gui.exe ^
 %SRC% %UI% src\main.cpp ^
 /link /SUBSYSTEM:WINDOWS /DEBUG user32.lib gdi32.lib
if errorlevel 1 (
  echo [ERROR] GUI build failed
  exit /b 1
)

echo [2/4] building ticket_tests.exe ...
cl /nologo /std:c++17 /utf-8 /EHsc /W3 /O2 /Zi ^
 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /I. ^
 /Fo:build\test\ /Fe:build\ticket_tests.exe ^
 %SRC% src\test\selftest.cpp src\test\test_main.cpp ^
 /link /SUBSYSTEM:CONSOLE /DEBUG user32.lib gdi32.lib
if errorlevel 1 (
  echo [ERROR] test build failed
  exit /b 1
)

echo [3/4] building ticket_trade_tests.exe ...
cl /nologo /std:c++17 /utf-8 /EHsc /W3 /O2 /Zi ^
 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /I. ^
 /Fo:build\test\ /Fe:build\ticket_trade_tests.exe ^
 %SRC% src\test\trade_order_test.cpp ^
 /link /SUBSYSTEM:CONSOLE /DEBUG user32.lib gdi32.lib
if errorlevel 1 (
  echo [ERROR] trade unit test build failed
  exit /b 1
)

echo [4/4] building ticket_integration.exe ...
cl /nologo /std:c++17 /utf-8 /EHsc /W3 /O2 /Zi ^
 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /I. ^
 /Fo:build\test\ /Fe:build\ticket_integration.exe ^
 %SRC% src\test\integration_test.cpp ^
 /link /SUBSYSTEM:CONSOLE /DEBUG user32.lib gdi32.lib
if errorlevel 1 (
  echo [ERROR] integration test build failed
  exit /b 1
)

echo.
echo Build finished: build\ticket_gui.exe, build\ticket_tests.exe,
echo                 build\ticket_trade_tests.exe, build\ticket_integration.exe
endlocal
popd
