@echo off
setlocal
cd /d "%~dp0"

set "CONFIG=Release"
if /i "%~1"=="debug" set "CONFIG=Debug"
if /i "%~1"=="clean" (
    if exist build rmdir /s /q build
    echo Cleaned.
    exit /b 0
)

where cmake >nul 2>&1 || (
    echo [!] cmake not found in PATH. https://cmake.org/download/
    goto :fail
)

cmake -S . -B build -A x64 || goto :fail
cmake --build build --config %CONFIG% --parallel || goto :fail

echo.
echo [+] Done: %CD%\build ^(%CONFIG%^)
exit /b 0

:fail
echo.
echo [-] Build failed.
pause
exit /b 1
