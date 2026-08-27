# 🚀 Setup Guide

This project can be run on **macOS or Windows**.

The ESP32-S3 firmware is the same on both platforms. The main difference is how the **local Kokoro TTS server** is installed and how the computer's local IP address is obtained.

---

# 1. Requirements

## Hardware

```text
ESP32-S3
INMP441 I2S Microphone
ST7735 TFT Display
MAX98357A I2S Amplifier
Passive Speaker
Toggle Switch
LED
Breadboard
Jumper Wires
```

## Software

```text
Arduino IDE
ESP32 Arduino Core
Required Arduino Libraries
Python 3.11+
Kokoro TTS Server
```

## API Services

```text
ElevenLabs STT
OpenRouter LLM
```

> **Note:** ElevenLabs is used only for Speech-to-Text. ElevenLabs TTS is not used. TTS is handled locally using Kokoro.

---

# 2. Clone the Repository

## macOS

Open Terminal:

```bash
git clone https://github.com/YOUR-USERNAME/YOUR-REPOSITORY.git
cd YOUR-REPOSITORY
```

## Windows

Open **PowerShell** or **Command Prompt**:

```powershell
git clone https://github.com/YOUR-USERNAME/YOUR-REPOSITORY.git
cd YOUR-REPOSITORY
```

If Git is not installed, install Git for Windows before running these commands.

---

# 3. Install Arduino IDE

Install Arduino IDE on either:

* macOS
* Windows

Then open Arduino IDE.

---

# 4. Install ESP32 Support

In Arduino IDE:

```text
Tools
   ↓
Board
   ↓
Boards Manager
```

Search:

```text
ESP32
```

Install:

```text
ESP32 by Espressif Systems
```

Then select:

```text
ESP32S3 Dev Module
```

---

# 5. Install Required Libraries

Install the libraries required by the project through:

```text
Sketch
   ↓
Include Library
   ↓
Manage Libraries
```

Install the libraries specified in the project's dependency section.

For example:

```text
Adafruit GFX Library
Adafruit ST7735 and ST7789 Library
ArduinoJson
```

> Only install libraries actually required by the current firmware.

---

# 6. Configure Wi-Fi and API Keys

The repository should contain:

```text
.env.example
secrets.h.example
```

Copy the example configuration and create your own local configuration.

### Important

Do **not** upload:

```text
.env
secrets.h
```

to GitHub.

These files contain private credentials.

Your `.gitignore` should contain:

```gitignore
.env
secrets.h
```

---

# 7. Required API Keys

The current system requires:

### ElevenLabs

Used for:

```text
Speech → Text
```

### OpenRouter

Used for:

```text
Text → LLM → AI Response
```

### Kokoro

No cloud API key is required.

Kokoro runs **locally on your computer**.

---

# 8. Install Kokoro

Kokoro is the project's **local, open-source TTS engine**.

The architecture is:

```text
AI Response
     ↓
Kokoro
     ↓
WAV Audio
     ↓
ESP32
```

The computer runs the Kokoro server and the ESP32 communicates with it over the local network.

---

# 🍎 macOS Kokoro Setup

## 8.1 Install Homebrew

If Homebrew is not already installed, install it first.

Then verify:

```bash
brew --version
```

---

## 8.2 Install Kokoro TTS Server

```bash
brew tap dm-chase/kokoro-tts
```

If Homebrew asks you to trust the tap:

```bash
brew trust dm-chase/kokoro-tts
```

Then:

```bash
brew install kokoro-tts-server
```

---

## 8.3 Start Kokoro

```bash
brew services start kokoro-tts-server
```

Check:

```bash
brew services info kokoro-tts-server
```

You should see:

```text
Running: ✔
Loaded: ✔
```

---

## 8.4 Test Kokoro

```bash
curl http://127.0.0.1:8123/health
```

Wait until the Kokoro pipeline finishes loading.

Then test speech:

```bash
curl -X POST http://127.0.0.1:8123/speak \
-H "Content-Type: application/json" \
-d '{"text":"Hello! This is a Kokoro test.","voice":"am_michael","speed":1.0}'
```

---

# 🪟 Windows Kokoro Setup

For Windows, the recommended approach is to run Kokoro through a **Python environment** rather than relying on the macOS Homebrew installation.

First install:

```text
Python 3.11+
Git
```

Verify Python:

```powershell
python --version
```

or:

```powershell
py --version
```

---

## 8.5 Create a Python environment

Open PowerShell:

```powershell
python -m venv kokoro-env
```

Activate it:

```powershell
.\kokoro-env\Scripts\Activate.ps1
```

If PowerShell blocks activation, run:

```powershell
Set-ExecutionPolicy -Scope CurrentUser RemoteSigned
```

Then activate again:

```powershell
.\kokoro-env\Scripts\Activate.ps1
```

---

## 8.6 Install the Kokoro dependencies

Install the dependencies required by the Kokoro server implementation used by the project.

Your Windows setup should ultimately provide the same HTTP interface:

```text
http://WINDOWS-PC-IP:8124/tts
```

The important requirement for the ESP32 is not the operating system. It is that the computer exposes the Kokoro TTS endpoint on the local network.

---

# 9. Find Your Computer's IP Address

This is important because the ESP32 needs to communicate with Kokoro.

## macOS

Run:

```bash
ipconfig getifaddr en0
```

Example:

```text
192.168.0.103
```

Your Wi-Fi interface may differ, so if `en0` doesn't return an address, check the active network interface.

---

## Windows

Open Command Prompt or PowerShell:

```powershell
ipconfig
```

Look for:

```text
Wireless LAN adapter Wi-Fi
```

Then find:

```text
IPv4 Address
```

Example:

```text
192.168.0.105
```

---

# 10. Configure Kokoro IP Address

Your ESP32 configuration should contain something similar to:

```cpp
const char* KOKORO_TTS_URL =
    "http://192.168.0.103:8124/tts";

const char* KOKORO_VOICE =
    "am_michael";
```

Replace:

```text
192.168.0.103
```

with the computer's actual local IP address.

### macOS

```text
Mac IP
 ↓
Kokoro
 ↓
ESP32
```

### Windows

```text
Windows IP
 ↓
Kokoro
 ↓
ESP32
```

---

# 11. Make Sure Both Devices Are on the Same Network

This is critical.

```text
          SAME Wi-Fi
       ┌───────────────┐
       │               │
       ▼               ▼
   ESP32-S3         Computer
                      │
                      ▼
                  Kokoro TTS
```

For example:

```text
ESP32 → 192.168.0.x
Mac/Windows → 192.168.0.x
```

They need to be able to communicate with each other.

---

# 12. Windows Firewall

Windows may block incoming connections to the Kokoro server.

If the ESP32 cannot connect to Kokoro:

```text
Windows Security
      ↓
Windows Defender Firewall
      ↓
Allow an app through firewall
```

Allow the Python/Kokoro server on your **Private network**.

If you're exposing a custom port such as:

```text
8124
```

make sure the Windows firewall permits the required local-network traffic.

---

# 13. Upload the ESP32 Firmware

Connect the ESP32-S3 using USB.

In Arduino IDE:

```text
Tools
 ↓
Board
 ↓
ESP32S3 Dev Module
```

Select the correct port.

### macOS

Usually:

```text
/dev/cu.usbmodemXXXX
```

### Windows

Usually:

```text
COM3
COM4
COM5
...
```

Then click:

```text
Upload
```

---

# 14. Open Serial Monitor

Set:

```text
115200 baud
```

You should see:

```text
ESP32-S3 AGENT

Connecting to WiFi...
WiFi connected

Kokoro server reachable

READY
```

---

# 15. Test the System

Test each stage separately.

### Test 1: TFT

```text
ESP32
 ↓
ST7735
```

Check that the display and animations work.

### Test 2: Microphone

```text
INMP441
 ↓
ESP32
```

Speak and check the recorded audio/energy values.

### Test 3: STT

```text
Voice
 ↓
ElevenLabs STT
 ↓
Text
```

Example:

```text
User said:
"Who is Virat Kohli?"
```

### Test 4: LLM

```text
Text
 ↓
OpenRouter
 ↓
AI Response
```

### Test 5: Kokoro

```text
AI Response
 ↓
Computer
 ↓
Kokoro
 ↓
WAV
```

### Test 6: Speaker

```text
WAV
 ↓
ESP32
 ↓
I2S
 ↓
MAX98357A
 ↓
Speaker
```

### Test 7: Complete system

```text
🎙️ Speak
    ↓
STT
    ↓
LLM
    ↓
Kokoro
    ↓
ESP32
    ↓
🔊 Speaker
```

---

# 16. Troubleshooting

## ESP32 doesn't appear

### macOS

Check:

```bash
ls /dev/cu.*
```

### Windows

Check:

```text
Device Manager
 → Ports (COM & LPT)
```

---

## Kokoro works on computer but ESP32 cannot connect

Check:

```text
✓ Computer and ESP32 are on same Wi-Fi
✓ Computer IP is correct
✓ Kokoro server is running
✓ Correct port is being used
✓ Firewall isn't blocking the connection
```

---

## STT returns 401

Check your:

```text
ELEVENLABS_API_KEY
```

Make sure the key is valid and has the required access.

---

## OpenRouter fails

Check:

```text
OPENROUTER_API_KEY
```

and verify that the selected model is available.

---

## Speaker resets the ESP32

Check the Serial Monitor for:

```text
Brownout
Guru Meditation
Watchdog
rst:
```

A reset during audio playback can indicate a power, memory, I2S, or software issue.

---

# 17. Platform Differences

| Component        | macOS                    | Windows    |
| ---------------- | ------------------------ | ---------- |
| Arduino IDE      | ✅                        | ✅          |
| ESP32 firmware   | Same                     | Same       |
| ESP32-S3         | Same                     | Same       |
| INMP441          | Same                     | Same       |
| ST7735           | Same                     | Same       |
| MAX98357A        | Same                     | Same       |
| ElevenLabs STT   | Same                     | Same       |
| OpenRouter       | Same                     | Same       |
| Kokoro           | Local                    | Local      |
| Computer ↔ ESP32 | Wi-Fi                    | Wi-Fi      |
| Find IP          | `ipconfig getifaddr en0` | `ipconfig` |
| Serial port      | `/dev/cu.usbmodem...`    | `COMx`     |
| Homebrew         | Available                | Not used   |

---

# Complete Setup Flow

```text
                 USER
                   │
                   ▼
             ┌───────────┐
             │ ESP32-S3  │
             └─────┬─────┘
                   │
                   ▼
             ElevenLabs STT
                   │
                   ▼
                 TEXT
                   │
                   ▼
              OpenRouter
                   │
                   ▼
              LLM RESPONSE
                   │
                   ▼
        ┌────────────────────┐
        │   LOCAL COMPUTER   │
        │                    │
        │   Kokoro TTS       │
        │   macOS / Windows  │
        └─────────┬──────────┘
                  │
                WAV
                  │
                  ▼
             ESP32-S3
                  │
                 I2S
                  │
                  ▼
              MAX98357A
                  │
                  ▼
               SPEAKER
```

### The key point for someone cloning your repo

They **don't need your computer setup**.

They need:

```text
Their ESP32
     +
Their Wi-Fi
     +
Their ElevenLabs STT key
     +
Their OpenRouter key
     +
Their Mac OR Windows PC
     +
Local Kokoro
```

Then they change only their configuration:

```text
WIFI_SSID
WIFI_PASS
OPENROUTER_API_KEY
ELEVENLABS_API_KEY
KOKORO_TTS_URL
```

Everything else, including the **ESP32 firmware, pin configuration, audio pipeline, TFT interface, and agent logic**, can remain the same.