@echo off
cd /d "%~dp0"
start "ML Server" cmd /k ".venv\Scripts\activate.bat && python python\yolo_vision_server.py --port 8090 --conf 0.45 --weights yolov8n.pt"
start "Website" cmd /k ".venv\Scripts\activate.bat && python -m http.server 8080 --directory web\ui"
timeout /t 8 /nobreak >nul
start "" http://localhost:8080
