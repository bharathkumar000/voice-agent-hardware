# ESP32-S3 Pin Configuration

## 📦 Components Required

| Component | Part Number | Qty |
| --------- | ----------- | --- |
| ESP32-S3 Development Board | ESP32-S3-DevKitC-1 / ESP32-S3-WROOM-1 | 1 |
| 1.8" SPI TFT Display | ST7735 (128x160) | 1 |
| I2S MEMS Microphone | INMP441 | 1 |
| I2S Class-D Amplifier | MAX98357A | 1 |
| Speaker | 4Ω / 3W (or similar) | 1 |
| Toggle Switch | SPST / SPDT | 1 |
| Status LED | 3mm/5mm (any color) | 1 |
| Current Limiting Resistor | 220 Ω | 1 |
| Breadboard / Perfboard / Custom PCB | - | 1 |
| Jumper Wires | Male-to-Male / Male-to-Female | ~20 |

---

## 🖥️ ST7735 1.8" SPI TFT

| TFT Pin         | ESP32-S3    |
| --------------- | ----------- |
| **VCC**         | 3.3V        |
| **GND**         | GND         |
| **CS**          | GPIO **8**  |
| **RST / RESET** | GPIO **10** |
| **A0 / DC**     | GPIO **9**  |
| **SDA / MOSI**  | GPIO **11** |
| **SCK / SCLK**  | GPIO **12** |
| **LED / BLK**   | 3.3V        |

## 🎙️ INMP441 I2S Microphone

| INMP441 Pin | ESP32-S3   |
| ----------- | ---------- |
| **VDD**     | 3.3V       |
| **GND**     | GND        |
| **SD**      | GPIO **4** |
| **WS**      | GPIO **5** |
| **SCK**     | GPIO **6** |
| **L/R**     | GND        |

## 🔊 MAX98357A I2S Amplifier

| MAX98357A Pin | ESP32-S3 / Power |
| ------------- | ---------------- |
| **VIN / VCC** | **5V / VBUS**    |
| **GND**       | GND              |
| **DIN**       | GPIO **7**       |
| **LRC / WS**  | GPIO **15**      |
| **BCLK**      | GPIO **16**      |
| **SD_MODE**   | 3.3V             |
| **GAIN**      | Floating         |
| **SPK+**      | Speaker +        |
| **SPK-**      | Speaker −        |

## 🎛️ Switch & LED

| Component              | ESP32-S3                 |
| ---------------------- | ------------------------ |
| **Toggle switch**      | GPIO **18** ↔ GND        |
| **Status LED anode**   | GPIO **1** through 220 Ω |
| **Status LED cathode** | GND                      |

## 🔑 I2S Group Summary

### Microphone (I2S0)
- GPIO 4 → SD
- GPIO 5 → WS
- GPIO 6 → SCK

### Speaker (I2S1)
- GPIO 7  → DIN
- GPIO 15 → LRC
- GPIO 16 → BCLK

### TFT (SPI)
- GPIO 8  → CS
- GPIO 9  → DC
- GPIO 10 → RST
- GPIO 11 → MOSI
- GPIO 12 → SCLK

---

**Note:** GPIO 7, 15, 16 are dedicated speaker pins - keep unchanged in any speaker/audio code.