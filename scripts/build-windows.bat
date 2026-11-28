@echo off
setlocal
cmake --preset windows-msvc %*
if errorlevel 1 exit /b 1
cmake --build build/windows-msvc --config Release
if errorlevel 1 exit /b 1
ctest --test-dir build/windows-msvc -C Release --output-on-failure
