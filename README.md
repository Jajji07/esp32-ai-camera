# ESP32 AI camera

A handheld camera that tells you what it sees. Press the button and it takes a photo, sends it through my own server to Google Gemini, and shows the answer on an e-paper screen.

**Status: in progress.** The first full run, from button to answer, worked on December 23, 2026 over USB power. Battery, power switch, and enclosure are next.

## How it works

Button → XIAO ESP32S3 Sense takes an 800 × 600 JPEG → Wi-Fi → Cloudflare tunnel → my Ubuntu server → Gemini → text on the e-paper screen

The Gemini API key stays on the server, never on the board. The server code is not in this repo yet.

## Parts and pins

Seeed Studio XIAO ESP32S3 Sense, 2.13" e-paper display (250 × 122), push button, potentiometer.

| Part | Signal | GPIO |
|---|---|---|
| E-paper | CS / DC / RST / BUSY | 2 / 3 / 4 / 5 |
| E-paper | SCK / MOSI | 7 / 9 |
| Button | to ground, internal pull-up | 6 |
| Potentiometer | middle leg | 1 |

## Build it

1. Arduino IDE with the `esp32` board package. Select **XIAO_ESP32S3** and turn on **OPI PSRAM**.
2. Install the `GxEPD2` library and its dependencies.
3. Copy `secrets.example.h` to `secrets.h` and fill it in.
4. Upload, then open the serial monitor at 115200.

You need your own server that accepts a JPEG by POST with an `X-Token` header and replies in plain text.

## Problems I fixed

- **Blank screen:** three signals never left the board. A multimeter at the header pins found bad solder joints on D8, D1, and D3. Reflowing them fixed it.
- **Late answers:** replies missed a 30-second limit. A smaller photo and a 60-second limit fixed it.
- **Full signal, no internet:** the board joined my hotspot at −57 dBm but reached nothing. Resetting the phone's connection fixed it.

## Known limits

- The knob for scrolling reads zero because its middle leg is stuck at ground. A replacement is planned.
- The board does not check the server's TLS certificate yet (`setInsecure()`).
