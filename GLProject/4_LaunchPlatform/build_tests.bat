@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build

g++ -std=c++17 -O2 -Wall -Wextra tests\test_core.cpp Areas\LaunchPlatform.cpp Objects\Rocket.cpp Systems\LaunchAnimation.cpp Systems\AudioSystem.cpp -o build\test_core.exe -lopengl32 -lglu32 -lwinmm
if errorlevel 1 (
    echo.
    echo Test build FAILED.
    exit /b 1
)
build\test_core.exe
endlocal
