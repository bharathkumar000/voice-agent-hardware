# System Flow: Complete Voice Pipeline

This document explains the end-to-end data flow from user voice to spoken response.

## Pipeline Overview

```
┌──────────────┐     ┌──────────────┐     ┌──────────────┐     ┌──────────────┐
│   USER       │────▶│  INMP441     │────▶│  ESP32-S3    │────▶│   Wi-Fi      │
│   SPEECH     │     │  I2S MIC     │     │  (Record)    │     │   (Upload)   │
└──────────────┘     └──────────────┘     └──────────────┘     └──────┬───────┘
                                                                      │
                                                                      ▼
┌──────────────┐     ┌──────────────┐     ┌──────────────┐     ┌──────────────┐
│   SPEAKER    │◀────│  MAX98357A   │◀────│  ESP32-S3    │◀────│  Kokoro TTS  │
│   (Audio)    │     │  I2S AMP     │     │  (Playback)  │     │  (Local Mac) │
└──────────────┘     └──────────────┘     └──────────────┘     └──────┬───────┘
                                                                      ▲
                                                                      │
                                                               ┌──────┴───────┐
                                                               │   HTTP       │
                                                               │   (WAV)      │
                                                               └──────┬───────┘
                                                                      │
                                                               ┌──────┴───────┐
                                                               │   LLM        │
                                                               │   Response   │
                                                               └──────┬───────┘
                                                                      │
                                                               ┌──────┴───────┐
                                                               │  OpenRouter  │
                                                               │  (Cloud LLM) │
                                                               └──────┬───────┘
                                                                      │
                                                               ┌──────┴───────┐
                                                               │  TEXT QUERY  │
                                                               └──────┬───────┘
                                                                      │
                                                               ┌──────┴───────┐
                                                               │ ElevenLabs   │
                                                               │    STT       │
                                                               └──────────────┘
```

## Step-by-Step Flow

### 1. Voice Capture (Edge)
| Stage | Component | Details |
|-------|-----------|---------|
| **Transducer** | INMP441 MEMS | Digital I2S output, 24-bit, 16kHz |
| **Interface** | ESP32 I2S0 | GPIO 4 (SD), 5 (WS), 6 (SCK) |
| **Buffer** | PSRAM | 8MB circular buffer, 6 seconds @ 16kHz |
| **Gain** | Firmware | Shift-right 15 bits (adjustable), clipping detection |

**Output:** Raw PCM16 mono samples in RAM buffer

### 2. Speech-to-Text (Cloud)
| Stage | Component | Details |
|-------|-----------|---------|
| **Protocol** | HTTPS POST | Multipart/form-data to `api.elevenlabs.io/v1/speech-to-text` |
| **Auth** | API Key | `xi-api-key` header |
| **Params** | Model + Language | `scribe_v1`, `language_code=eng` (forced English) |
| **Payload** | WAV | 44-byte header + PCM data |
| **Response** | JSON | `{ "text": "transcribed speech" }` |

**Output:** Plain text string

### 3. LLM Inference (Cloud)
| Stage | Component | Details |
|-------|-----------|---------|
| **Gateway** | OpenRouter | `https://openrouter.ai/api/v1/chat/completions` |
| **Auth** | Bearer Token | `Authorization: Bearer <OPENROUTER_API_KEY>` |
| **Model** | Router | `openrouter/free` (auto-selects available free model) |
| **Context** | System + User | System prompt: concise, witty, no markdown |
| **Response** | JSON | `choices[0].message.content` |

**Output:** AI response text (1–2 sentences)

### 4. Text-to-Speech (Local)
| Stage | Component | Details |
|-------|-----------|---------|
| **Server** | Kokoro-82M on Mac | HTTP bridge at `http://<mac_ip>:8124/tts` |
| **Request** | JSON POST | `{ "text": "...", "voice": "am_michael", "speed": 1.0 }` |
| **Response** | WAV stream | 24kHz, 16-bit, mono PCM |
| **Voice** | `am_michael` | Male US English, 82M params |

**Output:** WAV audio stream over HTTP

### 5. Audio Playback (Edge)
| Stage | Component | Details |
|-------|-----------|---------|
| **Parse** | ESP32 | Read WAV header, verify PCM16 mono |
| **Resample** | Firmware | Reconfigure I2S1 to WAV sample rate (24kHz) |
| **Convert** | Firmware | Mono → Stereo (duplicate channels) |
| **Gain** | Firmware | Digital volume ×3.0 with clipping protection |
| **Output** | I2S1 → MAX98357A | GPIO 7 (DIN), 15 (LRC), 16 (BCLK) |
| **Amplify** | MAX98357A | Class-D, 3W into 4Ω |

**Output:** Audible speech from speaker

## State Machine

```
┌─────────┐
│  IDLE   │◀────────────────────────────┐
└────┬────┘                             │
     │ Switch ON (GPIO 18 → GND)        │
     ▼                                  │
┌──────────────┐                        │
│  LISTENING   │  (6s record + VU)      │
└──────┬───────┘                        │
       │ Record done                    │
       ▼                                │
┌──────────────┐                        │
│  THINKING    │  (STT → LLM → TTS)     │
└──────┬───────┘                        │
       │ Audio ready                    │
       ▼                                │
┌──────────────┐                        │
│  SPEAKING    │  (I2S playback)        │
└──────┬───────┘                        │
       │ Playback done                  │
       └────────────────────────────────┘
```

Each state drives TFT animation (Core 0) and LED indicator.

## Latency Breakdown (Typical)

| Stage | Latency |
|-------|---------|
| Record (6s fixed) | 6000 ms |
| STT (ElevenLabs) | 800–1500 ms |
| LLM (OpenRouter) | 500–2000 ms |
| TTS (Kokoro local) | 300–600 ms |
| Transfer WAV (LAN) | 100–300 ms |
| Playback | Audio duration |
| **Total** | **~8–11 seconds** |

*Local LLM + local STT would reduce to ~2–4 seconds.*

## Data Formats

| Boundary | Format | Sample Rate | Channels | Bit Depth |
|----------|--------|-------------|----------|-----------|
| Mic → ESP32 | PCM (I2S) | 16 kHz | 1 (Left) | 24-bit → 16-bit |
| ESP32 → ElevenLabs | WAV | 16 kHz | 1 | 16-bit |
| ElevenLabs → ESP32 | JSON | — | — | — |
| ESP32 → OpenRouter | JSON | — | — | — |
| OpenRouter → ESP32 | JSON | — | — | — |
| ESP32 → Kokoro | JSON | — | — | — |
| Kokoro → ESP32 | WAV | 24 kHz | 1 | 16-bit |
| ESP32 → MAX98357A | PCM (I2S) | 24 kHz | 2 (Stereo) | 16-bit |

## Error Handling

| Failure Point | Behavior |
|---------------|----------|
| Wi-Fi lost | Retry connection, stay in IDLE |
| STT empty/error | Skip LLM/TTS, return to IDLE |
| LLM timeout/empty | Return "I didn't catch that" |
| TTS HTTP error | Play error tone, return to IDLE |
| I2S underrun | Zero DMA buffer, continue |

## Configuration Knobs

| Parameter | Location | Default | Notes |
|-----------|----------|---------|-------|
| `RECORD_TIME_SEC` | `main.cpp` | 6 | Fixed recording window |
| `SAMPLE_RATE` | `main.cpp` | 16000 | Mic capture rate |
| `TTS_VOLUME_GAIN` | `main.cpp` | 3.0 | Digital gain (1.0 = unity) |
| `KOKORO_VOICE` | `secrets.h` | am_michael | See Kokoro voice list |
| Mic gain shift | `recordVoice()` | >>15 | Adjust for clipping |

## Dependencies

| Service | Purpose | Alternative |
|---------|---------|-------------|
| ElevenLabs STT | Speech → Text | Whisper.cpp (local), Google STT |
| OpenRouter | LLM Gateway | Direct Groq, Together, OpenAI |
| Kokoro-82M | Text → Speech | Piper, Coqui, ElevenLabs TTS (paid) |
| Wi-Fi | Transport | Ethernet (wired), Thread/Matter |

## Debugging

Enable serial monitor (115200 baud) for per-stage logs:
```
[PROCESS 1/4] AUDIO RECORDING
--> [RECORDED] Energy Level: 1245 | Clipped: 0.2% | Total Bytes: 192000

[PROCESS 2/4] SPEECH-TO-TEXT
✔ [TRANSCRIPTION] User said: "What is the capital of France?"

[PROCESS 3/4] LLM THINKING
✔ [OPENROUTER SUCCESS] "Paris is the capital of France."

[PROCESS 4/4] TEXT-TO-SPEECH
--> [KOKORO WAV] 24000 Hz | 16-bit | 1 channel(s) | 48000 bytes
✔ [KOKORO AUDIO FINISHED] Played 48000 PCM bytes.
```

---

*This flow is implemented in `src/main.cpp`. Hardware connections in `hardware/pin_config.md`. Technology choices in `docs/tech_stack.md`.*