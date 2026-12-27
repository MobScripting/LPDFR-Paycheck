@echo off
rem Builds build\Paycheck.dll (for mods\lpdfr\plugins) with Visual Studio or its Build Tools.
rem "build.bat test" builds build\test\Paycheck.dll instead: ten times as fast, for trying it out.
setlocal EnableExtensions
cd /d "%~dp0"
call .\msvc.bat || exit /b 1
set "VH=sdk\vicehook"
set "OUT=build"
set "EXTRA="
if /I "%~1"=="test" (
  set "OUT=build\test"
  set "EXTRA=/DPAYCHECK_TEST"
)
if not exist %OUT% mkdir %OUT%
lib /nologo /machine:x64 /def:"%VH%\ViceHook.def" /out:%OUT%\ViceHook.lib >nul || exit /b 1
cl /nologo /std:c++17 /O2 /EHsc /MT /LD /utf-8 /W3 /D_CRT_SECURE_NO_WARNINGS %EXTRA% /I"%VH%\inc" /Fo%OUT%\ src\paycheck.cpp /link /LIBPATH:%OUT% ViceHook.lib /OUT:%OUT%\Paycheck.dll /IMPLIB:%OUT%\Paycheck.lib || exit /b 1
echo Built %OUT%\Paycheck.dll
