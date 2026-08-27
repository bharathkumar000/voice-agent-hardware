#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include <driver/i2s.h>
#include "secrets.h"

// ==================== CONFIGURATION ====================
// All secrets loaded from secrets.h (gitignored)
// Generate secrets.h from .env.example or create manually
// ==================== CONFIGURATION ====================
// SECURITY: Put your rotated API keys here only for local testing.
// Do NOT commit this file with real keys. Prefer secrets.h or NVS/Preferences.

const char* WIFI_SSID         = "YOUR SSID";
const char* WIFI_PASS         = "YOUR PASSWORD";

const char* OPENROUTER_API_KEY = "YOUR OPENROUTER KEY";
const char* GROQ_API_KEY       = "YOUR GROQ KEY";
const char* GEMINI_API_KEY     = "YOUR GEMINI KEY";
const char* ELEVEN_KEY         = "YOUR ELEVEN LABS KEY";
// Local Kokoro TTS server running on your LAPTOP SERVER.
// Mac IP: 192.168.0.100, bridge port: 8124.
const char* KOKORO_TTS_URL = "http://YOUR MAC IP/tts";
const char* KOKORO_VOICE       = "am_michael";


// ==================== PIN DEFINITIONS ====================
#define PIN_LED               1
#define PIN_SWITCH            18

#define TFT_CS                8
#define TFT_DC                9
#define TFT_RST               10
#define TFT_MOSI              11
#define TFT_SCLK              12

#define MIC_I2S_PORT          I2S_NUM_0
#define MIC_I2S_SCK           6
#define MIC_I2S_WS            5
#define MIC_I2S_SD            4

#define SPK_I2S_PORT          I2S_NUM_1
#define SPK_I2S_BCLK          16
#define SPK_I2S_LRC           15
#define SPK_I2S_DIN           7

#define SAMPLE_RATE           16000
#define RECORD_TIME_SEC       6
#define BUFFER_SIZE           (SAMPLE_RATE * sizeof(int16_t) * RECORD_TIME_SEC)
#define TTS_VOLUME_GAIN       3.0f

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_MOSI, TFT_SCLK, TFT_RST);
uint8_t* audioBuffer = NULL;

enum AgentState { STATE_IDLE, STATE_LISTENING, STATE_THINKING, STATE_SPEAKING };
volatile AgentState currentState = STATE_IDLE;

// ==================== TFT ANIMATION TASK (CORE 0) ====================
// Smooth face animations with a protected bottom status label.

static const int SCREEN_W = 160;
static const int SCREEN_H = 128;

static const int FACE_X = 8;
static const int FACE_Y = 18;
static const int FACE_W = SCREEN_W - 16;
static const int FACE_H = 92;

static const int STATUS_Y = 108;
static const int STATUS_H = 20;

void drawEye(int cx, int cy, int w, int h, uint16_t color, int pupilX = 0, int pupilY = 0) {
  tft.fillRoundRect(cx - w / 2, cy - h / 2, w, h, min(10, w / 4), color);

  if (h >= 16) {
    int px = cx + pupilX;
    int py = cy + pupilY;
    tft.fillCircle(px, py, max(2, min(w, h) / 6), ST77XX_BLACK);
    tft.fillCircle(px - 1, py - 1, 2, ST77XX_WHITE);
  }
}

void clearFaceArea() {
  tft.fillRect(FACE_X, FACE_Y, FACE_W, FACE_H, ST77XX_BLACK);
}

void drawStatus(const char* label) {
  tft.fillRect(0, STATUS_Y, SCREEN_W, STATUS_H, ST77XX_BLACK);

  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setTextWrap(false);

  int textWidth = strlen(label) * 12;
  int x = (SCREEN_W - textWidth) / 2;
  if (x < 0) x = 0;

  tft.setCursor(x, STATUS_Y + 2);
  tft.print(label);
}

void drawStateStatus(AgentState state) {
  switch (state) {
    case STATE_IDLE:
      drawStatus("READY");
      break;
    case STATE_LISTENING:
      drawStatus("LISTENING...");
      break;
    case STATE_THINKING:
      drawStatus("THINKING...");
      break;
    case STATE_SPEAKING:
      drawStatus("SPEAKING...");
      break;
  }
}

void drawIdleFace(int pupilX, int pupilY, bool blink) {
  clearFaceArea();

  if (blink) {
    tft.fillRoundRect(30, 60, 40, 6, 3, ST77XX_CYAN);
    tft.fillRoundRect(90, 60, 40, 6, 3, ST77XX_CYAN);
    return;
  }

  drawEye(50, 56, 38, 40, ST77XX_CYAN, pupilX, pupilY);
  drawEye(110, 56, 38, 40, ST77XX_CYAN, pupilX, pupilY);
}

void drawListeningFace(int pulse) {
  clearFaceArea();

  int h = 34 + pulse;

  drawEye(50, 54, 40, h, ST77XX_GREEN, 0, 1);
  drawEye(110, 54, 40, h, ST77XX_GREEN, 0, 1);

  int barBaseY = 103;

  for (int i = 0; i < 7; i++) {
    int bh = 5 + ((i * 7 + pulse * 2) % 18);
    int x = 54 + i * 9;

    tft.fillRoundRect(
      x,
      barBaseY - bh,
      5,
      bh,
      2,
      ST77XX_GREEN
    );
  }
}

void drawThinkingFace(int frame) {
  clearFaceArea();

  int drift = (frame % 20) - 10;

  drawEye(50, 55, 38, 34, ST77XX_YELLOW, drift / 4, 0);
  drawEye(110, 55, 38, 34, ST77XX_YELLOW, drift / 4, 0);

  for (int i = 0; i < 3; i++) {
    int phase = (frame + i * 5) % 15;
    int lift = (phase < 8) ? phase : 15 - phase;

    tft.fillCircle(
      68 + i * 12,
      99 - lift / 2,
      3,
      ST77XX_YELLOW
    );
  }
}

void drawSpeakingFace(int frame) {
  clearFaceArea();

  tft.fillCircle(50, 53, 19, ST77XX_MAGENTA);
  tft.fillCircle(110, 53, 19, ST77XX_MAGENTA);

  tft.fillCircle(50, 60, 19, ST77XX_BLACK);
  tft.fillCircle(110, 60, 19, ST77XX_BLACK);

  int phase = frame % 12;

  int mouthH =
    7 + ((phase < 6)
      ? phase * 2
      : (11 - phase) * 2);

  mouthH = constrain(mouthH, 7, 18);

  int mouthW = 24 + ((frame / 3) % 3) * 3;

  tft.fillRoundRect(
    (SCREEN_W - mouthW) / 2,
    88 - mouthH / 2,
    mouthW,
    mouthH,
    7,
    ST77XX_WHITE
  );

  tft.fillRoundRect(
    (SCREEN_W - mouthW + 6) / 2,
    88 - max(2, mouthH - 6) / 2,
    max(8, mouthW - 12),
    max(2, mouthH - 6),
    3,
    ST77XX_RED
  );
}

void animationTask(void* pvParameters) {
  AgentState lastState = STATE_IDLE;
  int frame = 0;

  unsigned long lastBlink = millis();
  unsigned long nextBlink = millis() + 2500;

  bool blink = false;

  tft.fillScreen(ST77XX_BLACK);
  drawIdleFace(0, 0, false);
  drawStatus("READY");

  while (true) {

    AgentState state = currentState;

    // Update the label immediately whenever the agent changes mode.
    if (state != lastState) {
      lastState = state;
      frame = 0;
      blink = false;

      clearFaceArea();
      drawStateStatus(state);

      if (state == STATE_IDLE) {
        drawIdleFace(0, 0, false);
      } else if (state == STATE_LISTENING) {
        drawListeningFace(0);
      } else if (state == STATE_THINKING) {
        drawThinkingFace(0);
      } else {
        drawSpeakingFace(0);
      }
    }

    switch (state) {

      case STATE_IDLE: {

        if (!blink && millis() >= nextBlink) {
          blink = true;
          lastBlink = millis();
        }

        if (blink && millis() - lastBlink > 110) {
          blink = false;
          nextBlink = millis() + random(2200, 5200);
        }

        if (!blink) {
          int lookCycle = frame % 80;
          int pupilX = 0;

          if (lookCycle < 20)
            pupilX = -4;
          else if (lookCycle < 40)
            pupilX = 4;

          drawIdleFace(pupilX, 0, false);
        } else {
          drawIdleFace(0, 0, true);
        }

        frame++;
        vTaskDelay(pdMS_TO_TICKS(90));
        break;
      }

      case STATE_LISTENING: {

        int pulse = frame % 8;
        if (pulse > 4)
          pulse = 8 - pulse;

        drawListeningFace(pulse * 2);

        frame++;
        vTaskDelay(pdMS_TO_TICKS(70));
        break;
      }

      case STATE_THINKING: {

        drawThinkingFace(frame);

        frame++;
        vTaskDelay(pdMS_TO_TICKS(75));
        break;
      }

      case STATE_SPEAKING: {

        drawSpeakingFace(frame);

        frame++;
        vTaskDelay(pdMS_TO_TICKS(70));
        break;
      }
    }

    taskYIELD();
  }
}

// ==================== I2S SETUP ====================
void setupI2SMic() {
  i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 4,
    .dma_buf_len = 512,
    .use_apll = false
  };
  i2s_pin_config_t pin_config = {
    .bck_io_num = MIC_I2S_SCK,
    .ws_io_num = MIC_I2S_WS,
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num = MIC_I2S_SD
  };
  i2s_driver_install(MIC_I2S_PORT, &i2s_config, 0, NULL);
  i2s_set_pin(MIC_I2S_PORT, &pin_config);
}

void setupI2SSpeaker() {
  i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
    .sample_rate = 16000,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 8,
    .dma_buf_len = 512,
    .use_apll = false
  };
  i2s_pin_config_t pin_config = {
    .bck_io_num = SPK_I2S_BCLK,
    .ws_io_num = SPK_I2S_LRC,
    .data_out_num = SPK_I2S_DIN,
    .data_in_num = I2S_PIN_NO_CHANGE
  };
  i2s_driver_install(SPK_I2S_PORT, &i2s_config, 0, NULL);
  i2s_set_pin(SPK_I2S_PORT, &pin_config);
}

// ==================== WAV HEADER ====================
void buildWavHeader(uint8_t* header, int totalDataLen) {
  int totalFileLen = totalDataLen + 36;
  header[0] = 'R'; header[1] = 'I'; header[2] = 'F'; header[3] = 'F';
  header[4] = (uint8_t)(totalFileLen & 0xff);
  header[5] = (uint8_t)((totalFileLen >> 8) & 0xff);
  header[6] = (uint8_t)((totalFileLen >> 16) & 0xff);
  header[7] = (uint8_t)((totalFileLen >> 24) & 0xff);
  header[8] = 'W'; header[9] = 'A'; header[10] = 'V'; header[11] = 'E';
  header[12] = 'f'; header[13] = 'm'; header[14] = 't'; header[15] = ' ';
  header[16] = 16; header[17] = 0; header[18] = 0; header[19] = 0;
  header[20] = 1; header[21] = 0;
  header[22] = 1; header[23] = 0;
  header[24] = (uint8_t)(SAMPLE_RATE & 0xff);
  header[25] = (uint8_t)((SAMPLE_RATE >> 8) & 0xff);
  header[26] = (uint8_t)((SAMPLE_RATE >> 16) & 0xff);
  header[27] = (uint8_t)((SAMPLE_RATE >> 24) & 0xff);
  int byteRate = SAMPLE_RATE * 2;
  header[28] = (uint8_t)(byteRate & 0xff);
  header[29] = (uint8_t)((byteRate >> 8) & 0xff);
  header[30] = (uint8_t)((byteRate >> 16) & 0xff);
  header[31] = (uint8_t)((byteRate >> 24) & 0xff);
  header[32] = 2; header[33] = 0;
  header[34] = 16; header[35] = 0;
  header[36] = 'd'; header[37] = 'a'; header[38] = 't'; header[39] = 'a';
  header[40] = (uint8_t)(totalDataLen & 0xff);
  header[41] = (uint8_t)((totalDataLen >> 8) & 0xff);
  header[42] = (uint8_t)((totalDataLen >> 16) & 0xff);
  header[43] = (uint8_t)((totalDataLen >> 24) & 0xff);
}

// ==================== RECORDING ====================
// FIX: previous gain (sample32 >> 13) * 4  ==  sample32 >> 11, which is far
// too aggressive for INMP441 and constantly clips the signal to +/-32767.
// That railed waveform is what ElevenLabs was hearing as a flat "[beep]"
// audio event instead of speech. Shifted down to >>15 as a safer starting
// gain -- tune this up/down (try >>14 or >>16) based on your mic distance
// and room volume. Watch the clip counter below: it should be near 0 for a
// normal speaking voice.
void recordVoice() {
  size_t bytesRead = 0;
  int32_t sample32 = 0;
  int16_t sample16 = 0;
  int bufIdx = 0;
  int64_t sumAmp = 0;
  int sampleCount = 0;
  int clippedSamples = 0;

  Serial.println("\n------------------------------------------------");
  Serial.println("[PROCESS 1/4] AUDIO RECORDING");
  Serial.println("--> [MIC ACTIVE] Speak clearly into INMP441...");

  unsigned long startRecord = millis();

  while (bufIdx < BUFFER_SIZE) {
    esp_err_t err = i2s_read(MIC_I2S_PORT, &sample32, sizeof(int32_t), &bytesRead, pdMS_TO_TICKS(100));
    if (err == ESP_OK && bytesRead > 0) {
      int32_t amplified = sample32 >> 15;  // reduced gain vs original >>11 equivalent

      bool clipped = false;
      if (amplified > 32767) { amplified = 32767; clipped = true; }
      if (amplified < -32768) { amplified = -32768; clipped = true; }
      if (clipped) clippedSamples++;

      sample16 = (int16_t)amplified;
      sumAmp += abs(sample16);
      sampleCount++;

      audioBuffer[bufIdx++] = (uint8_t)(sample16 & 0xFF);
      audioBuffer[bufIdx++] = (uint8_t)((sample16 >> 8) & 0xFF);
    }

    if (millis() - startRecord > (RECORD_TIME_SEC * 1000 + 250)) break;
  }

  int avgVolume = (sampleCount > 0) ? (sumAmp / sampleCount) : 0;
  float clipPct = (sampleCount > 0) ? (100.0f * clippedSamples / sampleCount) : 0;
  Serial.printf("--> [RECORDED] Energy Level: %d | Clipped: %.1f%% | Total Bytes: %d\n",
                avgVolume, clipPct, bufIdx);
  if (clipPct > 5.0) {
    Serial.println("⚠️ [GAIN WARNING] High clipping detected — lower the gain shift further.");
  }
}

// ==================== ELEVENLABS FORCED-ENGLISH STT ====================
String transcribeElevenLabs() {
  Serial.println("\n------------------------------------------------");
  Serial.println("[PROCESS 2/4] SPEECH-TO-TEXT (ELEVENLABS - FORCED ENGLISH)");
  WiFiClientSecure client;
  client.setInsecure();

  if (!client.connect("api.elevenlabs.io", 443)) {
    Serial.println("❌ [ELEVENLABS TLS ERROR] Socket connection failed!");
    return "";
  }

  String boundary = "----WebKitFormBoundary7MA4YWxkTrZu0gW";
  uint8_t wavHeader[44];
  buildWavHeader(wavHeader, BUFFER_SIZE);

  String modelField = "--" + boundary + "\r\n";
  modelField += "Content-Disposition: form-data; name=\"model_id\"\r\n\r\nscribe_v1\r\n";

  // Force language to English only
  String langField = "--" + boundary + "\r\n";
  langField += "Content-Disposition: form-data; name=\"language_code\"\r\n\r\neng\r\n";

  String fileField = "--" + boundary + "\r\n";
  fileField += "Content-Disposition: form-data; name=\"file\"; filename=\"audio.wav\"\r\n";
  fileField += "Content-Type: audio/wav\r\n\r\n";

  String tail = "\r\n--" + boundary + "--\r\n";
  int totalLen = modelField.length() + langField.length() + fileField.length() + 44 + BUFFER_SIZE + tail.length();

  Serial.printf("--> [HTTP POST] Uploading %d bytes to /v1/speech-to-text...\n", totalLen);
  client.println("POST /v1/speech-to-text HTTP/1.1");
  client.println("Host: api.elevenlabs.io");
  client.println("xi-api-key: " + String(ELEVENLABS_API_KEY));
  client.println("Content-Type: multipart/form-data; boundary=" + boundary);
  client.println("Content-Length: " + String(totalLen));
  client.println("Connection: close\r\n");

  client.print(modelField);
  client.print(langField);
  client.print(fileField);
  client.write(wavHeader, 44);
  client.write(audioBuffer, BUFFER_SIZE);
  client.print(tail);

  while (client.connected()) {
    String line = client.readStringUntil('\n');
    if (line.startsWith("HTTP/1.1")) {
      Serial.println("--> [STT STATUS] " + line);
    }
    if (line == "\r") break;
  }

  String response = client.readString();
  Serial.println("--> [RAW STT PAYLOAD] " + response);

  StaticJsonDocument<2048> doc;
  DeserializationError err = deserializeJson(doc, response);
  if (err) {
    Serial.println("❌ [JSON PARSE ERROR] Failed parsing STT response!");
    return "";
  }

  String text = doc["text"].as<String>();
  text.trim();

  if (text == "null" || text.length() == 0) {
    Serial.println("❌ [STT] No English speech recognized.");
    return "";
  }

  Serial.println("✔ [TRANSCRIPTION] User said: \"" + text + "\"");
  return text;
}

// ==================== PROVIDER: OPENROUTER ====================
// Uses OpenRouter's current free-model router
String tryOpenRouter(String userText) {
  Serial.println("--> [LLM] Querying OpenRouter (openrouter/free)...");

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  if (!http.begin(client, "https://openrouter.ai/api/v1/chat/completions")) {
    Serial.println("❌ [OPENROUTER] HTTP begin failed.");
    return "";
  }

  http.setTimeout(30000);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Authorization", "Bearer " + String(OPENROUTER_API_KEY));
  http.addHeader("HTTP-Referer", "https://esp32-agent.local");
  http.addHeader("X-Title", "ESP32S3-Voice-Agent");

  StaticJsonDocument<1536> reqDoc;
  reqDoc["model"] = "openrouter/free";
  reqDoc["temperature"] = 0.5;
  reqDoc["max_tokens"] = 120;
  JsonObject reasoning = reqDoc.createNestedObject("reasoning");
  reasoning["effort"] = "none";

  JsonArray messages = reqDoc.createNestedArray("messages");

  JsonObject sysMsg = messages.createNestedObject();
  sysMsg["role"] = "system";
  sysMsg["content"] =
      "You are a witty, friendly voice assistant. "
      "Answer in clear English. "
      "Keep answers concise, usually 1 or 2 sentences. "
      "Do not use markdown.";

  JsonObject userMsg = messages.createNestedObject();
  userMsg["role"] = "user";
  userMsg["content"] = userText;

  String reqBody;
  serializeJson(reqDoc, reqBody);

  int httpCode = http.POST(reqBody);
  Serial.printf("--> [OPENROUTER STATUS] HTTP %d\n", httpCode);

  String result = "";

  if (httpCode > 0) {
    String payload = http.getString();
    Serial.println("--> [OPENROUTER RAW RESPONSE] " + payload);

    if (httpCode == 200) {
      DynamicJsonDocument resDoc(8192);
      DeserializationError err = deserializeJson(resDoc, payload);

      if (!err) {
        result = resDoc["choices"][0]["message"]["content"].as<String>();
        result.trim();
        result.replace("\n", " ");

        if (result.length() > 0 && result != "null") {
          Serial.println("✔ [OPENROUTER SUCCESS] \"" + result + "\"");
        } else {
          Serial.println("⚠️ [OPENROUTER] HTTP 200 but no usable text.");
        }
      } else {
        Serial.println("❌ [OPENROUTER JSON ERROR] " + String(err.c_str()));
      }
    } else {
      Serial.println("⚠️ [OPENROUTER FAILED] " + payload);
    }
  } else {
    Serial.printf("⚠️ [OPENROUTER NETWORK ERROR] %s\n", http.errorToString(httpCode).c_str());
  }

  http.end();
  return result;
}

// ==================== UNIFIED LLM (OpenRouter only) ====================
String queryLLM(String userText) {
  Serial.println("\n------------------------------------------------");
  Serial.println("[PROCESS 3/4] LLM THINKING (OpenRouter)");
  Serial.println("--> User query: " + userText);

  String reply = tryOpenRouter(userText);
  if (reply.length() > 0 && reply != "null") {
    Serial.println("✔ [LLM] OpenRouter success.");
    return reply;
  }

  Serial.println("❌ OpenRouter failed!");
  return "";
}

// ==================== LOCAL KOKORO TTS ====================
// Kokoro runs locally on the Mac at 192.168.0.100:8124.
// The bridge returns a WAV file containing 16-bit mono PCM.
// The current bridge generates Kokoro's native 24 kHz audio.

uint16_t readLE16(const uint8_t* p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

uint32_t readLE32(const uint8_t* p) {
  return (uint32_t)p[0] |
         ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

bool readExact(Stream* stream, uint8_t* buffer, size_t length, uint32_t timeoutMs = 10000) {
  size_t received = 0;
  unsigned long start = millis();

  while (received < length && (millis() - start) < timeoutMs) {
    int availableBytes = stream->available();
    if (availableBytes > 0) {
      size_t wanted = length - received;
      size_t chunk = (availableBytes < (int)wanted) ? availableBytes : wanted;
      int n = stream->readBytes(buffer + received, chunk);
      if (n > 0) {
        received += n;
        start = millis();
      }
    } else {
      delay(2);
    }
  }

  return received == length;
}

void playTTS(String text) {
  Serial.println("\n------------------------------------------------");
  Serial.println("[PROCESS 4/4] TEXT-TO-SPEECH (LOCAL KOKORO)");
  Serial.println("--> [KOKORO] Sending text to Mac: " + text);

  WiFiClient client;
  HTTPClient http;

  if (!http.begin(client, KOKORO_TTS_URL)) {
    Serial.println("❌ [KOKORO] HTTP begin failed.");
    return;
  }

  http.setTimeout(30000);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Accept", "audio/wav");

  StaticJsonDocument<768> doc;
  doc["text"] = text;
  doc["voice"] = KOKORO_VOICE;
  doc["speed"] = 1.0;

  String body;
  serializeJson(doc, body);

  int httpCode = http.POST(body);
  Serial.printf("--> [KOKORO STATUS] HTTP %d\n", httpCode);

  if (httpCode != HTTP_CODE_OK) {
    Serial.println("❌ [KOKORO FAILED] " + http.getString());
    http.end();
    return;
  }

  WiFiClient* stream = http.getStreamPtr();
  stream->setTimeout(10000);

  uint8_t wavHeader[44];

  if (!readExact(stream, wavHeader, sizeof(wavHeader), 15000)) {
    Serial.println("❌ [KOKORO] Failed to read WAV header.");
    http.end();
    return;
  }

  if (memcmp(wavHeader, "RIFF", 4) != 0 ||
      memcmp(wavHeader + 8, "WAVE", 4) != 0) {
    Serial.println("❌ [KOKORO] Invalid WAV header.");
    http.end();
    return;
  }

  uint16_t audioFormat = readLE16(wavHeader + 20);
  uint16_t channels = readLE16(wavHeader + 22);
  uint32_t sampleRate = readLE32(wavHeader + 24);
  uint16_t bitsPerSample = readLE16(wavHeader + 34);
  uint32_t dataSize = readLE32(wavHeader + 40);

  Serial.printf(
    "--> [KOKORO WAV] %lu Hz | %u-bit | %u channel(s) | %lu bytes\n",
    (unsigned long)sampleRate,
    bitsPerSample,
    channels,
    (unsigned long)dataSize
  );

  if (audioFormat != 1 || channels != 1 || bitsPerSample != 16) {
    Serial.println("❌ [KOKORO] Expected PCM 16-bit mono WAV.");
    http.end();
    return;
  }

  if (sampleRate == 0 || sampleRate > 48000) {
    Serial.println("❌ [KOKORO] Unsupported sample rate.");
    http.end();
    return;
  }

  Serial.println("--> [I2S] Reconfiguring MAX98357A...");

  i2s_stop(SPK_I2S_PORT);
  i2s_zero_dma_buffer(SPK_I2S_PORT);

  esp_err_t clkResult = i2s_set_clk(
    SPK_I2S_PORT,
    sampleRate,
    I2S_BITS_PER_SAMPLE_16BIT,
    I2S_CHANNEL_STEREO
  );

  if (clkResult != ESP_OK) {
    Serial.printf(
      "❌ [I2S] Clock configuration failed: %d\n",
      clkResult
    );
    http.end();
    return;
  }

  i2s_start(SPK_I2S_PORT);

  Serial.printf(
    "✔ [I2S] Speaker configured: %lu Hz / 16-bit / stereo\n",
    (unsigned long)sampleRate
  );

  uint8_t pcmChunk[1024];
  int16_t stereoBuffer[1024];

  uint32_t remaining = dataSize;
  uint32_t totalPcmBytes = 0;

  while (remaining > 0) {
    size_t wanted =
      (remaining > sizeof(pcmChunk))
      ? sizeof(pcmChunk)
      : remaining;

    wanted &= ~1;

    if (wanted == 0) {
      break;
    }

    if (!readExact(stream, pcmChunk, wanted, 15000)) {
      Serial.println(
        "❌ [KOKORO] Audio stream ended unexpectedly."
      );
      break;
    }

    size_t samples = wanted / 2;

    for (size_t i = 0; i < samples; i++) {
      int16_t sample = (int16_t)(
  (uint16_t)pcmChunk[i * 2] |
  ((uint16_t)pcmChunk[i * 2 + 1] << 8)
   );

   // Increase digital volume
   int32_t amplified = (int32_t)(sample * TTS_VOLUME_GAIN);

  if (amplified > 32767)
   amplified = 32767;

  if (amplified < -32768)
  amplified = -32768;

sample = (int16_t)amplified;

      stereoBuffer[i * 2] = sample;
      stereoBuffer[i * 2 + 1] = sample;
    }

    size_t stereoBytes =
      samples * 2 * sizeof(int16_t);

    size_t bytesWritten = 0;

    esp_err_t result = i2s_write(
      SPK_I2S_PORT,
      stereoBuffer,
      stereoBytes,
      &bytesWritten,
      portMAX_DELAY
    );

    if (result != ESP_OK) {
      Serial.printf(
        "❌ [I2S WRITE ERROR] %d\n",
        result
      );
      break;
    }

    if (bytesWritten != stereoBytes) {
      Serial.printf(
        "⚠️ [I2S] Partial write: %u / %u bytes\n",
        (unsigned int)bytesWritten,
        (unsigned int)stereoBytes
      );
    }

    remaining -= wanted;
    totalPcmBytes += wanted;
  }

  delay(300);

  i2s_zero_dma_buffer(SPK_I2S_PORT);

  http.end();

  if (totalPcmBytes == dataSize) {
    Serial.printf(
      "✔ [KOKORO AUDIO FINISHED] Played %lu PCM bytes.\n\n",
      (unsigned long)totalPcmBytes
    );
  } else {
    Serial.printf(
      "⚠️ [KOKORO AUDIO INCOMPLETE] Played %lu / %lu PCM bytes.\n\n",
      (unsigned long)totalPcmBytes,
      (unsigned long)dataSize
    );
  }
}

// ==================== SETUP & MAIN LOOP ====================
void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n=======================================================");
  Serial.println("  ESP32-S3 AGENT (OPENROUTER LLM + ENGLISH STT)   ");
  Serial.println("=======================================================");

  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  pinMode(PIN_SWITCH, INPUT_PULLUP);

  // 1.8" ST7735 128x160: use BLACKTAB and landscape rotation.
  // REDTAB can apply the wrong RAM offsets on many 1.8" modules,
  // producing the clipped/noisy strip seen on the right side.
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tft.setSPISpeed(27000000);
  tft.fillScreen(ST77XX_BLACK);
  Serial.println("✔ [INIT] ST7735 TFT Screen Ready (BLACKTAB, 160x128)");

  audioBuffer = (uint8_t*)ps_malloc(BUFFER_SIZE);
  if (!audioBuffer) {
    Serial.println("❌ [FATAL] PSRAM Allocation Failed!");
    while (1);
  }
  Serial.println("✔ [INIT] 8MB PSRAM Buffer Ready");

  setupI2SMic();
  setupI2SSpeaker();

  xTaskCreatePinnedToCore(
    animationTask,
    "AnimationTask",
    6144,
    NULL,
    1,
    NULL,
    0
  );
  Serial.println("✔ [INIT] Face Animation Task Active on Core 0");

  Serial.print("Connecting to Wi-Fi SSID: ");
  Serial.println(WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
    Serial.print(".");
  }
  Serial.println("\n✔ [INIT] Wi-Fi Connected! IP: " + WiFi.localIP().toString());
  Serial.println("\n>>> FLIP SWITCH (GPIO 18 -> GND) TO SPEAK <<<");
}

void loop() {
  if (digitalRead(PIN_SWITCH) == LOW) {
    Serial.println("\n[SWITCH ON] Voice capture triggered.");

    digitalWrite(PIN_LED, HIGH);
    currentState = STATE_LISTENING;
    recordVoice();

    digitalWrite(PIN_LED, LOW);
    currentState = STATE_THINKING;

    String userPrompt = transcribeElevenLabs();

    if (userPrompt.length() > 0 && userPrompt != "null") {
      String aiReply = queryLLM(userPrompt);

      if (aiReply.length() > 0) {
        currentState = STATE_SPEAKING;
        playTTS(aiReply);
      }
    } else {
      Serial.println("⚠️ No valid speech transcribed; skipping LLM & TTS.");
    }

    currentState = STATE_IDLE;
    Serial.println("--> Returned to IDLE state.");
  }
  delay(100);
}