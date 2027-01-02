@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build

g++ -std=c++17 -O2 -Wall -Wextra demo\main.cpp Areas\LaunchPlatform.cpp Objects\Rocket.cpp Systems\LaunchAnimation.cpp Systems\AudioSystem.cpp -o build\launch_demo.exe -lglfw3 -lopengl32 -lglu32 -lwinmm -lgdi32
if errorlevel 1 (
    echo.
    echo Build FAILED. Make sure MSYS2 UCRT64 g++ and glfw3 are installed and on PATH.
    exit /b 1
)

if exist "C:\msys64\ucrt64\bin\glfw3.dll" copy /Y "C:\msys64\ucrt64\bin\glfw3.dll" build\ >nul
echo Build OK. Run run_demo.bat to start the interactive demo.
endlocal
