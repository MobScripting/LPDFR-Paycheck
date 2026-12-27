@echo off
rem Builds and runs Paycheck's tests: no game needed. Exit code 1 when any fails.
setlocal EnableExtensions
cd /d "%~dp0"
call ..\msvc.bat || exit /b 1
if not exist ..\build\tests mkdir ..\build\tests
set "FAILED="
for %%T in (*_test.cpp) do (
  cl /nologo /std:c++17 /EHsc /W4 /WX /utf-8 /D_CRT_SECURE_NO_WARNINGS /I..\sdk\vicehook\inc /Fo..\build\tests\ /Fe..\build\tests\%%~nT.exe %%T >..\build\tests\%%~nT.log 2>&1
  if errorlevel 1 (type ..\build\tests\%%~nT.log & set "FAILED=1") else (..\build\tests\%%~nT.exe || set "FAILED=1")
)
if defined FAILED echo FAILED& exit /b 1
echo All tests passed
