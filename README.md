# DevStation v1.1

An ESP32-powered developer workstation assistant with a 16×2 I2C LCD, live PC metrics, development service checks, internet monitoring, GitHub statistics, Pomodoro timer, personal screen and Spotify Now Playing.

## Features
| Screen | Information |
|---|---|
| 1 | CPU and RAM usage |
| 2 | React/Vite and Express TCP port status |
| 3 | MySQL and backend status |
| 4 | Internet availability and latency |
| 5 | GitHub repository and follower counts |
| 6 | Focus/break timer |
| 7 | Owner name and designation |
| 8 | Spotify song and artist with scrolling text |

The firmware includes threshold alerts, Wi-Fi reconnection and Serial Monitor debugging. Spotify uses Windows desktop media sessions, not the Spotify cloud API.

## Architecture
```mermaid
flowchart TD
 A[Windows laptop] --> B[Node.js Express backend]
 C[Windows Spotify media session] --> D[Python WinRT helper] --> B
 B -->|HTTP JSON over Wi-Fi| E[ESP32]
 E -->|I2C| F[16x2 LCD]
```

## Hardware
ESP32 DevKit V1, 16×2 I2C LCD, jumper wires. SDA GPIO 21, SCL GPIO 22, common ground. ESP32 GPIO is 3.3V; use a suitable bidirectional I2C level shifter with a 5V backpack.

## Setup
1. Install Node.js 20+ and Python on Windows.
2. In backend run `npm install` and `py -m pip install -r requirements.txt`.
3. Set GITHUB_USERNAME in your shell (CMD: `set GITHUB_USERNAME=your-name`).
4. Run `npm start`.
5. Test localhost:5000/api/stats, /api/services, /api/network, /api/github and /api/spotify.
6. Install ESP32 board support, ArduinoJson v7 and LiquidCrystal_I2C in Arduino IDE.
7. Open the firmware sketch and set ssid, password and baseURL to your laptop LAN IPv4 and port 5000.
8. Connect both devices to the same reachable network and upload the sketch.

Never commit real Wi-Fi credentials or tokens. Keep the backend on a trusted local network.

## Notes
- v1.1 prototype including Spotify was confirmed working by the project owner. The repository backend is reconstructed from the earlier API implementation and has not been independently tested on the owner's hardware.
- Focus/break testing durations are 60/30 seconds.
- TCP port probes do not establish application health.
- Spotify must expose a Windows media session on the backend PC.
- Screens rotate every five seconds; active Spotify screen stays for twelve seconds.

## Technologies
ESP32, Arduino C++, Node.js, Express, Python, Windows Media Control, REST APIs, I2C.
