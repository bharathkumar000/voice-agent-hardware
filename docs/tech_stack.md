# ESP32-S3 Voice Assistant: Tech Stack

## System Architecture

```text
                         ┌──────────────────────────┐
                         │        USER VOICE        │
                         └────────────┬─────────────┘
                                      ↓
                         ┌──────────────────────────┐
                         │       INMP441 MIC        │
                         │       Digital I2S        │
                         └────────────┬─────────────┘
                                      ↓
                         ┌──────────────────────────┐
                         │        ESP32-S3           │
                         │    Main Controller        │
                         │                           │
                         │ • Audio Capture           │
                         │ • State Management        │
                         │ • Wi-Fi Communication     │
                         │ • API Requests            │
                         │ • Audio Playback          │
                         │ • TFT Animation           │
                         └──────┬──────────┬─────────┘
                                │          │
                         Audio │          │ Network
                                │          ↓
                                │   ┌─────────────────┐
                                │   │  ElevenLabs STT │
                                │   │ Speech → Text   │
                                │   └────────┬────────┘
                                │            ↓
                                │       Text Query
                                │            ↓
                                │   ┌─────────────────┐
                                │   │    OpenRouter   │
                                │   │       LLM       │
                                │   └────────┬────────┘
                                │            ↓
                                │       AI Response
                                │            ↓
                                │   ┌─────────────────┐
                                │   │  Kokoro TTS     │
                                │   │   Local Mac     │
                                │   └────────┬────────┘
                                │            ↓
                                │        WAV Audio
                                │            ↓
                                └────────────┘
                                      ↓
                              ┌───────────────┐
                              │   MAX98357A   │
                              │ I2S Amplifier │
                              └───────┬───────┘
                                      ↓
                                  🔊 SPEAKER
```

---

## ✅ Technologies Actually Used

| Technology              | Function                                                         |
| ----------------------- | ---------------------------------------------------------------- |
| **ESP32-S3**            | Main controller and system orchestrator                          |
| **Arduino C++**         | Firmware running on ESP32                                        |
| **INMP441**             | Captures voice as digital I2S audio                              |
| **I2S**                 | Digital audio communication between ESP32 ↔ microphone/amplifier |
| **Wi-Fi**               | Connects ESP32 to cloud APIs and local Mac                       |
| **ElevenLabs STT**      | Converts recorded speech → text                                  |
| **OpenRouter**          | Sends text to LLM and receives AI response                       |
| **LLM**                 | Understands query and generates response                         |
| **Kokoro-82M**          | Converts AI text → speech locally                                |
| **Kokoro local server** | Runs Kokoro on Mac and provides TTS over HTTP                    |
| **HTTP/REST**           | Communication between ESP32, APIs, and Mac                       |
| **JSON**                | API request/response format                                      |
| **WAV/PCM**             | Audio format transferred back to ESP32                           |
| **ST7735 TFT**          | Displays agent interface and animations                          |
| **SPI**                 | Communication between ESP32 and TFT                              |
| **MAX98357A**           | Amplifies digital audio from ESP32                               |
| **Passive speaker**     | Produces final voice                                             |
| **GPIO switch**         | Activates voice recording                                        |
| **Status LED**          | Physical system/status indicator                                 |
| **State machine**       | Controls Ready → Listening → Thinking → Speaking states          |

---

## Actual Voice Pipeline

```text
🎙️ USER
   ↓
INMP441
   ↓
ESP32-S3
   ↓
Wi-Fi
   ↓
ElevenLabs STT
   ↓
TEXT
   ↓
OpenRouter
   ↓
LLM
   ↓
AI RESPONSE
   ↓
Kokoro-82M
   │
   │ Local Mac Server
   ↓
WAV / PCM
   ↓
ESP32-S3
   ↓
I2S
   ↓
MAX98357A
   ↓
🔊 SPEAKER
```

---

## ❌ Technologies NOT Used

| Technology | Reason |
| ---------- | ------ |
| **ElevenLabs TTS** | Returned `402 Payment Required`; replaced with Kokoro |
| **Google Cloud TTS** | Not used; avoided Google Cloud free-trial credits |
| **Google Gemini API** | Previously configured as fallback; removed in current implementation |
| **Groq** | Previously configured as LLM fallback; removed in current implementation |
| **ElevenLabs TTS voice** | `ELEVEN_VOICE = "21m00Tcm4TlvDq8ikWAM"` (Rachel) — no longer relevant |
| **Google Cloud Speech-to-Text** | Not used; STT is ElevenLabs |
| **Firebase** | Not required by system |
| **MQTT** | Using HTTP/REST instead |
| **Bluetooth** | Not used in voice pipeline |
| **Cloud TTS** | Deliberately local (Kokoro on Mac) |

---

## ElevenLabs: STT vs TTS

```text
ElevenLabs
├── STT  ✅ USED
└── TTS  ❌ NOT USED
```

---

## Hybrid Architecture

```
                 CLOUD
        ┌────────────────────┐
        │ ElevenLabs STT     │
        │ OpenRouter + LLM   │
        └─────────┬──────────┘
                  │
                  ↓
              AI Response
                  │
                  ↓
              LOCAL MAC
        ┌────────────────────┐
        │ Kokoro-82M TTS     │
        │ Local HTTP Server  │
        └─────────┬──────────┘
                  │
                  ↓
               ESP32
                  │
                  ↓
              SPEAKER
```

> **Cloud-based speech recognition and LLM inference combined with locally hosted open-source text-to-speech.**

---

## AI Component Roles

| AI Component         | Input            | Output           | Location  |
| -------------------- | ---------------- | ---------------- | --------- |
| **ElevenLabs STT**   | Voice/audio      | Text             | Cloud     |
| **OpenRouter + LLM** | Text query       | AI response text | Cloud     |
| **Kokoro-82M**       | AI response text | Speech/WAV       | Local Mac |

Three distinct AI stages:

```text
🎙️ SPEECH
     ↓
[ ElevenLabs STT ]
     ↓
📝 TEXT
     ↓
[ OpenRouter + LLM ]
     ↓
💡 ANSWER
     ↓
[ Kokoro-82M ]
     ↓
🔊 SPEECH
```

The ESP32-S3 is the **orchestrator** connecting these stages.

---

## Key Implementation Note

Current code should contain **only credentials/services actually used**. API keys previously exposed in conversation should be **rotated/revoked** before public use or GitHub commits.

---

## Project Description (for presentations)

> **"An ESP32-S3 based hybrid voice AI assistant that combines edge-based audio processing and user interaction with cloud-based speech recognition and LLM inference, while using locally hosted Kokoro TTS for privacy-conscious and cost-free speech synthesis."**

---

## Four Major Software Blocks

```
🎙️ SPEECH
ElevenLabs STT
       ↓
🧠 INTELLIGENCE
OpenRouter + LLM
       ↓
🗣️ VOICE
Local Kokoro TTS
       ↓
🔊 AUDIO
ESP32 + I2S + MAX98357A
```