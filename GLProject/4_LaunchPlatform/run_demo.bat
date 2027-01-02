@echo off
setlocal
cd /d "%~dp0"
if not exist build\launch_demo.exe (
    echo Demo is not built yet. Run build_demo.bat first.
    exit /b 1
)
build\launch_demo.exe %*
endlocal
