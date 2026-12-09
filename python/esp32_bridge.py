import cv2, threading, time

import os

def get_esp32_url():
    try:
        with open("esp32_ip.txt") as f:
            ip = f.read().strip()
    except FileNotFoundError:
        ip = "172.27.211.116"
    return f"http://{ip}:81/stream"

ESP32_URL = get_esp32_url()

class LatestFrame:
    def __init__(self, url):
        self.url = url
        self.frame = None
        self.lock = threading.Lock()
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        while True:
            cap = cv2.VideoCapture(self.url)
            cap.set(cv2.CAP_PROP_BUFFERSIZE, 1)
            while cap.isOpened():
                ok, f = cap.read()
                if not ok:
                    break
                with self.lock:
                    self.frame = f
            cap.release()
            time.sleep(1)   # reconnect if the stream drops

    def get(self):
        with self.lock:
            return None if self.frame is None else self.frame.copy()

cam = LatestFrame(ESP32_URL)
import cv2
from flask import Flask, Response

def get_esp_ip():
    try:
        with open("esp32_ip.txt") as f:
            return f.read().strip()
    except FileNotFoundError:
        return "172.27.211.116"   # fallback if the file is missing

ESP_IP = get_esp_ip()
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