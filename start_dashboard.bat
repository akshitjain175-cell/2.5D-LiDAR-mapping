@echo off
cd /d "%~dp0"

if not exist ".venv\Scripts\python.exe" (
    echo ERROR: .venv\Scripts\python.exe not found
    pause
    exit /b
)
if not exist "python\yolo_vision_server.py" (
    echo ERROR: python\yolo_vision_server.py not found
    pause
    exit /b
)
if not exist "web\ui" (
    echo ERROR: web\ui folder not found
    pause
    exit /b
)

start "ML Server" cmd /k ".venv\Scripts\python.exe python\yolo_vision_server.py --port 8090 --conf 0.30 --weights yolov8s.pt"
start "Website" cmd /k ".venv\Scripts\python.exe -m http.server 8080 --directory web\ui"

timeout /t 8 /nobreak >nul
start "" "http://localhost:8080/?cam=laptop#dashboard"
exit