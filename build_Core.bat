@echo off
cd /d "%~dp0"
if not exist build mkdir build
cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . --config Release --parallel
if errorlevel 1 (echo BUILD FAILED & pause & exit /b 1)
ctest -C Release --output-on-failure
pause