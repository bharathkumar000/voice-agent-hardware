# ESP32-S3 Voice Assistant

An intelligent, low-latency hybrid edge-cloud voice AI assistant built on the ESP32-S3 microcontroller. It captures voice input using an I2S MEMS microphone, streams audio to cloud services for Speech-to-Text (STT) and Large Language Model (LLM) processing, synthesizes high-quality speech using a locally hosted open-source Kokoro TTS server, and plays back audio through an I2S Class-D amplifier. Dynamic expressive face animations and status feedback are displayed in real-time on an ST7735 TFT display.

---

## Overview

The ESP32-S3 Voice Assistant bridges edge hardware and modern AI infrastructure to create a physical voice-activated conversational bot. By combining cloud-based speech recognition and LLM inference with a zero-cost, locally hosted TTS engine running on a local host machine (Mac/Linux/Windows), the system achieves fast response times, high audio quality, and optimized API cost efficiency.

```
┌─────────────┐     ┌──────────────┐     ┌─────────────┐     ┌──────────────┐
│   INMP441   │────▶│   ESP32-S3   │────▶│  ElevenLabs │────▶│   OpenRouter │
│  Microphone │     │  (Orchestr.) │     │    STT      │     │     LLM      │
└─────────────┘     └──────┬───────┘     └─────────────┘     └──────┬───────┘
                           │                                         │
                           │              ┌────────────────────────┘
                           ▼              ▼
                    ┌─────────────┐ ┌──────────────┐
                    │  Kokoro     │ │   Mac Host   │
                    │  TTS (local)│◀│  HTTP Server │
                    └──────┬──────┘ └──────────────┘
                           │
                           ▼
                    ┌─────────────┐
                    │  MAX98357A  │
                    │  Amplifier  │
                    └──────┬──────┘
                           │
                           ▼
                      ┌─────────┐
                      │ SPEAKER │
                      └─────────┘
```

---

## Features

- **Dual-Core Asynchronous Processing:**
  - **Core 0:** Dedicated UI thread running fluid 60 FPS face animations and state updates on the ST7735 TFT display.
  - **Core 1:** Main loop managing I2S audio capture, Wi-Fi networking, REST API requests, and I2S audio playback.
- **PSRAM Audio Buffering:** Dynamically allocates memory in 8MB PSRAM to capture up to 6 seconds of 16kHz 16-bit mono PCM audio.
- **Hybrid AI Architecture:**
  - Cloud-powered Speech-to-Text via ElevenLabs STT API.
  - Cloud-powered LLM reasoning via OpenRouter API.
  - Local open-source Text-to-Speech synthesis via Kokoro-82M (running on local Mac/PC HTTP server).
- **Rich Visual Feedback:** Expressive robot face animations (eye blinking, looking around, status banners) mapped to system state (`IDLE`, `LISTENING`, `THINKING`, `SPEAKING`).
- **Physical Controls & Indicators:** Hardware push-to-talk toggle switch (GPIO 18) and system status LED indicator (GPIO 1).
- **Digital I2S Audio Pipeline:** Clean 16kHz digital recording with INMP441 and clear audio playback through MAX98357A Class-D amplifier with software gain scaling.

---

## Project Structure

```
voice-agent-hardware/
├── src/
│   └── main.cpp                        # Main firmware code (ESP32-S3 FreeRTOS tasks, I2S, WiFi, HTTP)
├── include/
│   └── secrets.h.example               # Header template for WiFi & API credentials (copy to secrets.h)
├── docs/
│   ├── setup.md                        # Comprehensive setup guide (macOS & Windows instructions)
│   ├── system_flow.md                  # State machine & audio processing pipeline documentation
│   ├── tech_stack.md                   # Technology stack breakdown & technical decisions
│   ├── explain_flow.mp4                # Architectural video walkthrough
│   └── system_architecture.png         # High-level system architecture diagram
├── hardware/
│   ├── pin_config.md                   # Pin mapping & wiring tables (ST7735, INMP441, MAX98357A, switch, LED)
│   ├── hardware_architecture.png       # Schematic wiring diagram
│   └── real_hardware.jpg               # Hardware build photo
├── media/
│   └── working.mp4                     # Video demonstration of the hardware in action
├── platformio.ini                      # PlatformIO build configuration (ESP32-S3, PSRAM, libraries)
├── .env.example                        # Environment variable template
├── .env                                # Local environment credentials (gitignored)
├── .gitignore                          # Git exclusion rules
├── CHANGELOG.md                        # Release history & version changelog
├── LICENSE                             # MIT License
└── README.md                           # Main project documentation & overview
```

---

## System Architecture

```text
                                  ┌──────────────────────────┐
                                  │        USER VOICE        │
                                  └────────────┬─────────────┘
                                               │
                                               ▼
                                  ┌──────────────────────────┐
                                  │       INMP441 MIC        │
                                  │       Digital I2S        │
                                  └────────────┬─────────────┘
                                               │
                                               ▼
                                  ┌──────────────────────────┐
                                  │        ESP32-S3          │
                                  │    System Orchestrator   │
                                  │                          │
                                  │ • Core 0: TFT UI & Anims │
                                  │ • Core 1: Audio & Network│
                                  └──────┬──────────┬────────┘
                                         │          │
                                   Audio │          │ Network
                                         │          ▼
                                         │   ┌─────────────────┐
                                         │   │  ElevenLabs STT │
                                         │   │ Cloud Speech-Text│
                                         │   └────────┬────────┘
                                         │            │
                                         │       Text Query
                                         │            │
                                         │   ┌─────────────────┐
                                         │   │   OpenRouter    │
                                         │   │    Cloud LLM    │
                                         │   └────────┬────────┘
                                         │            │
                                         │       AI Response
                                         │            │
                                         │   ┌─────────────────┐
                                         │   │  Kokoro TTS     │
                                         │   │ Local Mac Server│
                                         │   └────────┬────────┘
                                         │            │
                                         │        WAV Audio
                                         │            │
                                         └────────────┘
                                               │
                                               ▼
                                       ┌───────────────┐
                                       │   MAX98357A   │
                                       │ I2S Amplifier │
                                       └───────┬───────┘
                                               │
                                               ▼
                                           🔊 SPEAKER
```

---

## Technology Stack

| Layer | Technology / Component | Details |
|---|---|---|
| **Firmware** | Arduino C++ on ESP32-S3 | Multi-threaded design using FreeRTOS tasks |
| **Microcontroller** | ESP32-S3 Dev Module | Dual-Core Xtensa LX7 @ 240MHz, 8MB PSRAM |
| **Audio Capture** | INMP441 MEMS Microphone | I2S0 protocol, 16kHz 16-bit Mono PCM |
| **Audio Playback** | MAX98357A Class-D Amp | I2S1 protocol, software gain scaling (`3.0x`) |
| **Display** | ST7735 1.8" SPI TFT | 128×160 resolution, Adafruit GFX library |
| **Network** | Wi-Fi + HTTP/REST + JSON | `WiFiClientSecure` for cloud APIs, standard HTTP for local TTS |
| **Speech-to-Text (STT)** | ElevenLabs STT | Multipart HTTP POST payload containing audio buffer |
| **LLM Gateway** | OpenRouter REST API | Unified gateway querying models (e.g. OpenAI/Claude/Mistral) |
| **Text-to-Speech (TTS)**| Kokoro-82M | Locally hosted open-source model running on Mac host |
| **JSON Parser** | ArduinoJson v6/v7 | Memory-efficient streaming parser |

---

## Hardware Components

| Component | Specification / Model | Quantity | Notes |
|---|---|---|---|
| **Development Board** | ESP32-S3 (DevKitC-1 / WROOM-1) | 1 | Must include OPI/Quad PSRAM (8MB recommended) |
| **Display** | ST7735 1.8" SPI TFT (128x160) | 1 | SPI interface for face UI animations |
| **Microphone** | INMP441 I2S MEMS Module | 1 | Digital audio input |
| **Amplifier** | MAX98357A I2S Class-D Module | 1 | Digital audio output |
| **Speaker** | 4Ω / 3W Passive Speaker | 1 | Connected to MAX98357A output terminals |
| **Toggle Switch** | SPST / SPDT Toggle Switch | 1 | Connected between GPIO 18 and GND |
| **Status LED** | 3mm / 5mm LED | 1 | Connected to GPIO 1 with 220Ω resistor |
| **Resistor** | 220 Ω | 1 | Current limiting for Status LED |
| **Power Supply** | 5V / 2A Micro-USB / USB-C | 1 | Clean power supply recommended for audio clarity |

---

## Pin Configuration

### 1. ST7735 TFT Display (SPI)

| ST7735 Pin | ESP32-S3 | Function |
|---|---|---|
| **VCC** | 3.3V | Power supply |
| **GND** | GND | Ground |
| **CS** | GPIO 8 | SPI Chip Select |
| **RST / RESET** | GPIO 10 | Display Reset |
| **A0 / DC** | GPIO 9 | Data / Command Control |
| **SDA / MOSI** | GPIO 11 | SPI Data Line |
| **SCK / SCLK** | GPIO 12 | SPI Clock Line |
| **LED / BLK** | 3.3V | Backlight Power |

### 2. INMP441 I2S Microphone (I2S0)

| INMP441 Pin | ESP32-S3 | Function |
|---|---|---|
| **VDD** | 3.3V | Power supply |
| **GND** | GND | Ground |
| **SD** | GPIO 4 | Serial Data Output |
| **WS** | GPIO 5 | Word Select (Left/Right Clock) |
| **SCK** | GPIO 6 | Serial Clock |
| **L/R** | GND | Left Channel Select |

### 3. MAX98357A I2S Amplifier (I2S1)

| MAX98357A Pin | ESP32-S3 / Power | Function |
|---|---|---|
| **VIN / VCC** | 5V / VBUS | 5V Power for amplifier |
| **GND** | GND | Ground |
| **DIN** | GPIO 7 | Digital Data Input |
| **LRC / WS** | GPIO 15 | Left/Right Clock |
| **BCLK** | GPIO 16 | Bit Clock |
| **SD_MODE** | 3.3V | Shutdown / Mode Select |
| **GAIN** | Floating | Default 9dB gain |
| **SPK+ / SPK-** | Speaker + / - | Passive Speaker Terminals |

### 4. Control Switch & Status LED

| Hardware Component | ESP32-S3 Connection |
|---|---|
| **Toggle Switch** | GPIO 18 ↔ GND (Internal Pullup enabled) |
| **Status LED Anode** | GPIO 1 → 220 Ω resistor → LED Anode |
| **Status LED Cathode** | GND |

> Detailed pin documentation can be viewed in [`hardware/pin_config.md`](file:///Users/bharathkumara/Desktop/voice%20agent%20hardware/hardware/pin_config.md).

---

## Software Architecture

The firmware is structured into a state-driven multi-threaded model built in C++ [`src/main.cpp`](file:///Users/bharathkumara/Desktop/voice%20agent%20hardware/src/main.cpp).

### State Machine Definition

```
 ┌──────────┐  Switch ON  ┌──────────────┐
 │   IDLE   │────────────▶│  LISTENING   │
 └──────────┘             └──────┬───────┘
      ▲                          │
      │                          │ Buffer Full (6s) / Switch OFF
      │                          ▼
 ┌──────────┐  Audio Done ┌──────────────┐
 │ SPEAKING │◀────────────│   THINKING   │
 └──────────┘             └──────────────┘
```

1. **`STATE_IDLE`:** Waiting for switch activation. Status LED off. Display shows calm face.
2. **`STATE_LISTENING`:** INMP441 captures audio into PSRAM. Status LED blinks/solid. Display shows active listening eyes.
3. **`STATE_THINKING`:** Recording stopped. Audio payload sent to ElevenLabs STT → OpenRouter LLM → Kokoro TTS. Display shows thinking/processing eyes.
4. **`STATE_SPEAKING`:** WAV payload streamed to MAX98357A speaker. Display shows animated talking mouth/eyes. Returns to `IDLE` upon completion.

### Dual-Core Allocation

- **Core 0 (Display Task):** Created via `xTaskCreatePinnedToCore(tftAnimationTask, "TFTTask", 4096, NULL, 1, NULL, 0)`. Runs independently at ~60 FPS to prevent screen flickering or stuttering during heavy network operations.
- **Core 1 (Main Execution):** Handles `setup()`, state checking, I2S recording, HTTPS SSL negotiations, HTTP streaming, and audio rendering.

---

## Voice Processing Pipeline

The voice interaction lifecycle consists of 5 tightly integrated phases:

```text
 🎙️ Speech (6s @ 16kHz)
      │
      ▼ (INMP441 I2S0 -> PSRAM Heap Buffer)
 [ 1. Audio Capture ]
      │
      ▼ (HTTP Multipart POST -> ElevenLabs STT)
 [ 2. Speech-to-Text ]
      │
      ▼ (JSON Text Prompt -> OpenRouter API)
 [ 3. LLM Reasoning ]
      │
      ▼ (JSON Response -> Kokoro Local HTTP Server)
 [ 4. Text-to-Speech ]
      │
      ▼ (WAV Audio Payload -> I2S1 -> MAX98357A)
 [ 5. Audio Playback ]
```

1. **Audio Capture:** I2S0 reads raw 16-bit 16kHz PCM samples from the INMP441 microphone and populates an 8MB PSRAM buffer (`audioBuffer`).
2. **Speech-to-Text (ElevenLabs STT):** Sends recorded audio binary over SSL HTTPS to ElevenLabs STT endpoint. Receives transcript JSON response.
3. **LLM Query (OpenRouter):** Transcribed text string is packaged into standard OpenAI-compatible JSON format and sent to OpenRouter API endpoint. Receives synthesized AI reply text.
4. **TTS Synthesis (Kokoro-82M):** Sends prompt text to local host Mac server (`http://<MAC_IP>:8124/tts`). Kokoro synthesizes response and returns WAV audio stream.
5. **Audio Playback:** Parsed WAV PCM samples are scaled by software gain multiplier (`3.0f`) and written to I2S1 output connected to MAX98357A amplifier and speaker.

---

## Kokoro TTS Setup

To achieve fast, local text-to-speech generation without cloud API costs:

### 1. Install & Run Server on Host Mac/PC

For detailed OS-specific instructions (macOS & Windows), see [`docs/setup.md`](file:///Users/bharathkumara/Desktop/voice%20agent%20hardware/docs/setup.md).

```bash
# Install dependencies
pip install kokoro-fastapi uvicorn

# Start the server on port 8124
python -m kokoro_fastapi --host 0.0.0.0 --port 8124
```

### 2. Test TTS Endpoint

Verify that the local server is reachable:

```bash
curl -X POST "http://localhost:8124/tts" \
  -H "Content-Type: application/json" \
  -d '{"text": "Hello, world!", "voice": "am_michael"}' \
  --output test.wav
```

Inspect `test.wav` to confirm valid audio output.

---

## Installation

### Prerequisites

- **PlatformIO** (recommended) or **Arduino IDE** (v2.0+).
- **ESP32 Board Package** (v2.0.11 or later).
- **Libraries Required:**
  - `Adafruit_GFX`
  - `Adafruit_ST7735`
  - `ArduinoJson` (v6 or v7)

### Build Configuration

When using PlatformIO, settings are preconfigured in [`platformio.ini`](file:///Users/bharathkumara/Desktop/voice%20agent%20hardware/platformio.ini). If using Arduino IDE:
1. Open Arduino IDE and navigate to **Tools > Board > ESP32 Arduino > ESP32S3 Dev Module**.
2. Configure settings:
   - **PSRAM:** `OPI PSRAM` (or `Enabled` depending on board model)
   - **Flash Size:** `8MB` or `16MB`
   - **CPU Frequency:** `240MHz (WiFi)`
   - **USB CDC On Boot:** `Enabled` (for serial debugging)

---

## Configuration

1. Copy `.env.example` to `.env`:
   ```bash
   cp .env.example .env
   ```

2. Copy `include/secrets.h.example` to `include/secrets.h` and populate credentials:
   ```cpp
   #ifndef SECRETS_H
   #define SECRETS_H

   // Wi-Fi Configuration
   #define WIFI_SSID         "Your_WiFi_SSID"
   #define WIFI_PASS         "Your_WiFi_Password"

   // API Credentials
   #define OPENROUTER_API_KEY "sk-or-v1-xxxxxxxxxxxxxxxx"
   #define ELEVENLABS_API_KEY "sk_xxxxxxxxxxxxxxxx"

   // Local Kokoro TTS Server Configuration
   #define KOKORO_TTS_URL     "http://192.168.1.100:8124/tts"
   #define KOKORO_VOICE       "am_michael"

   #endif
   ```

> **Security Warning:** `secrets.h` and `.env` contain sensitive tokens. Ensure both are included in your `.gitignore` and never committed to public repositories.

---

## Running the Project

1. Connect the ESP32-S3 board to your computer via USB.
2. Upload [`src/main.cpp`](file:///Users/bharathkumara/Desktop/voice%20agent%20hardware/src/main.cpp) using PlatformIO or Arduino IDE.
3. Ensure your host computer and ESP32-S3 are connected to the **same Wi-Fi network**.
4. Start the Kokoro TTS server on your computer (`port 8124`).
5. Open Serial Monitor at `115200` baud to monitor system status logs.
6. **Interaction:**
   - Turn the toggle switch ON (GPIO 18 grounded). The TFT face changes to **LISTENING** and Status LED lights up.
   - Speak your prompt into the INMP441 microphone (up to 6s).
   - Turn switch OFF (or wait for 6s timeout). The TFT face updates to **THINKING**.
   - Upon receiving the response from Kokoro TTS, the TFT face updates to **SPEAKING** and voice plays through the speaker.

---

## Project Demo

The repository includes visual walkthroughs, architecture diagrams, and hardware photos:

- **[`docs/explain_flow.mp4`](file:///Users/bharathkumara/Desktop/voice%20agent%20hardware/docs/explain_flow.mp4):** Complete video explanation of system architecture, data routing, and voice pipeline.
- **[`media/working.mp4`](file:///Users/bharathkumara/Desktop/voice%20agent%20hardware/media/working.mp4):** Video demonstration showing real-time voice interactions, TFT face reactions, and audio playback.
- **[`docs/system_architecture.png`](file:///Users/bharathkumara/Desktop/voice%20agent%20hardware/docs/system_architecture.png):** High-level system architecture diagram.
- **[`hardware/hardware_architecture.png`](file:///Users/bharathkumara/Desktop/voice%20agent%20hardware/hardware/hardware_architecture.png):** Schematic mapping wiring connections across ESP32-S3, TFT, INMP441, and MAX98357A.
- **[`hardware/real_hardware.jpg`](file:///Users/bharathkumara/Desktop/voice%20agent%20hardware/hardware/real_hardware.jpg):** Physical prototype hardware layout photo.

---

## Troubleshooting

| Symptom | Probable Cause | Recommended Fix |
|---|---|---|
| **PSRAM Allocation Failed** | PSRAM not enabled in build flags | Ensure **PSRAM: OPI PSRAM** is selected in PlatformIO/Arduino IDE. |
| **ST7735 Blank / White Screen** | Incorrect SPI pin wiring | Check GPIO 8 (CS), GPIO 9 (DC), GPIO 10 (RST), GPIO 11 (MOSI), GPIO 12 (SCK). |
| **I2S Audio Loud Static / Distortion** | Shared power supply noise or wrong I2S pins | Ensure 5V line powers MAX98357A. Verify GPIO 4, 5, 6 for mic and GPIO 7, 15, 16 for speaker. |
| **Kokoro Server Connection Refused** | Incorrect IP address or firewall block | Verify host local IP with `ifconfig`/`ipconfig`. Ensure port 8124 is open to LAN. |
| **ElevenLabs STT HTTP 401 / 429** | Invalid API key or quota exceeded | Check key validity in `secrets.h` and verify subscription usage limits. |
| **No Sound from Speaker** | SD_MODE pin floating or low volume gain | Check MAX98357A SD_MODE connected to 3.3V. Adjust `TTS_VOLUME_GAIN` in code. |

---

## Future Improvements

- **Edge LLM Inference:** Transition from cloud LLM to quantized local models (e.g. TinyLlama-1.1B, Gemma-2B) running directly on edge hardware or local SBC (Raspberry Pi / Orange Pi).
- **Wake Word & VAD:** Integrate ESP-SR / Porcupine on-device wake-word engine and Voice Activity Detection (VAD) to replace physical toggle switch.
- **Conversational Memory:** Implement rolling window context memory and local vector database (FAISS/Chroma) for semantic recall.
- **Humanoid Robotics Expansion:** Interface ESP32-S3 via ROS 2 as an audio/face I/O node controlling neck/eyelid servos synced with speech output.

---

## License

This project is licensed under the [MIT License](LICENSE) — free to use, modify, and distribute for personal and commercial projects.# voice-agent-hardware
