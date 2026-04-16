# AI IoT Security System 🛡️

An advanced, hybrid intelligent security system utilizing **ESP32** for edge sensing and local interactions, intertwined with **Python** running on a PC for powerful face recognition and machine learning capabilities.

## 🚀 Features

- **PIR Motion Detection**: The ESP32 constantly monitors the environment with a PIR motion sensor.
- **Smart Face Scanning**: When motion is detected, the PC analyzes the webcam feed to scan for known/unknown faces using the `face_recognition` pipeline.
- **Instant Telegram Alerts**: Sends messages and images directly to your designated Telegram chat in case of intruders.
- **Local Dashboard UI**: The ESP32 hosts a real-time web server with a dashboard showing system status, identified targets, and logs.
- **OLED & Hardware Integration**: Features an SSD1306 OLED, status LEDs, and a buzzer directly hooked onto the ESP32 for immediate feedback without reliance on a network connection.

## 📁 System Architecture

1. **`main.py`**: The Python brain. Requires `cv2`, `face_recognition`, `serial`, and `requests`. Place photos of known faces (e.g., `john_doe.jpg`) inside the `known_faces/` folder.
2. **`esp32_firmware.ino`**: The ESP32 logic. Create a soft access point to host the beautiful Local HTML interface, manage physical pins, and communicate with the Python script via Serial.

## ⚙️ Setup Instructions

### Python Side
1. Ensure your ESP32 is plugged in via USB and check its COM port (e.g., COM7). Update this in `main.py`.
2. Add your **Telegram Bot Token** and **Chat ID** to `main.py`. (Do NOT push these to public repositories).
3. Run the python code!

### ESP32 Side
1. You'll need the `U8g2lib` library installed in the Arduino IDE. 
2. Set your custom AP Wi-Fi name and password inside the script.
3. Flash the code to your ESP32 over USB.

## ⚠️ Important Note regarding Privacy & GitHub

**This repository does not contain the original Telegram API keys or Wi-Fi passwords.** 
It is recommended to run your own Telegram Bot using BotFather and set the variables locally in your environment. Never expose your personal keys in public repositories!
