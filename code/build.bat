@echo off
rem Build script: compile the desktop GUI and the unit-test executable
rem with MSVC (Visual Studio 2022). Adjust VCVARS if VS is installed elsewhere.
setlocal
set VCVARS="C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist %VCVARS% (
  echo [ERROR] vcvars64.bat not found, edit VCVARS in this script.
  exit /b 1
)
call %VCVARS% >nul
if errorlevel 1 exit /b 1

set SRC=src\app.cpp src\core.cpp ^
 src\data\store.cpp src\data\seed.cpp ^
 src\domain\clock.cpp src\domain\text_util.cpp src\domain\types.cpp ^
 src\service\activity_service.cpp src\service\audit_notify.cpp ^
 src\service\auth_service.cpp src\service\checkin_service.cpp ^
 src\service\inventory_service.cpp src\service\refund_service.cpp ^
 src\service\report_service.cpp src\service\scheduler.cpp ^
 src\service\trade_service.cpp src\service\waitlist_service.cpp

set UI=src\ui\canvas.cpp src\ui\widgets.cpp src\ui\app_window.cpp ^
 src\ui\view_login.cpp src\ui\view_participant.cpp ^
 src\ui\view_organizer.cpp src\ui\view_checkin.cpp ^
 src\ui\view_admin.cpp

if not exist build mkdir build
if not exist build\test mkdir build\test

echo [1/2] building ticket_gui.exe ...
cl /nologo /std:c++17 /utf-8 /EHsc /W3 /O2 /DUNICODE /D_UNICODE ^
 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /Isrc /Fo:build\ /Fe:build\ticket_gui.exe ^
 %SRC% %UI% src\main.cpp ^
 /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib
if errorlevel 1 (
  echo [ERROR] GUI build failed
  exit /b 1
)

echo [2/2] building ticket_tests.exe ...
cl /nologo /std:c++17 /utf-8 /EHsc /W3 /O2 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS ^
 /Isrc /Fo:build\test\ /Fe:build\ticket_tests.exe ^
 %SRC% src\test\selftest.cpp src\test\test_main.cpp ^
 /link /SUBSYSTEM:CONSOLE user32.lib gdi32.lib
if errorlevel 1 (
  echo [ERROR] test build failed
  exit /b 1
)

echo.
echo Build finished: build\ticket_gui.exe and build\ticket_tests.exe
endlocal