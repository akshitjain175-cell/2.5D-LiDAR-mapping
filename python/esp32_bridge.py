import time
import cv2
from flask import Flask, Response

ESP_IP = "10.253.158.116"   # change to your ESP32-CAM's IP from the Serial Monitor
STREAM_URL = f"http://{ESP_IP}:81/stream"
PORT = 8091

app = Flask(__name__)

def frames():
    cap = None
    while True:
        if cap is None or not cap.isOpened():
            print("Connecting to", STREAM_URL)
            cap = cv2.VideoCapture(STREAM_URL)
            if not cap.isOpened():
                time.sleep(2)
                continue
        ok, frame = cap.read()
        if not ok:
            cap.release()
            cap = None
            time.sleep(1)
            continue
        ok, jpg = cv2.imencode(".jpg", frame)
        if ok:
            yield (b"--frame\r\nContent-Type: image/jpeg\r\n\r\n" + jpg.tobytes() + b"\r\n")

@app.route("/esp32")
def esp32():
    return Response(frames(), mimetype="multipart/x-mixed-replace; boundary=frame")

if __name__ == "__main__":
    app.run(host="0.0.0.0", port=PORT, threaded=True)