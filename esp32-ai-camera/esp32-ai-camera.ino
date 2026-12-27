#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <SPI.h>
#include <GxEPD2_BW.h>
#include <Fonts/FreeMonoBold9pt7b.h>
#include "esp_camera.h"

#include "secrets.h"

#define EPD_CS 2
#define EPD_DC 3
#define EPD_RST 4
#define EPD_BUSY 5
#define EPD_SCK 7
#define EPD_MOSI 9
#define POT_PIN 1
#define BTN_SHUTTER 6

GxEPD2_BW<GxEPD2_213_GDEY0213B74, GxEPD2_213_GDEY0213B74::HEIGHT> display(GxEPD2_213_GDEY0213B74(EPD_CS, EPD_DC, EPD_RST, EPD_BUSY));

const int CHARS_PER_LINE = 21;
const int LINES_PER_PAGE = 5;
const int LINE_HEIGHT = 20;
const int MAX_LINES = 60;

String lines[MAX_LINES];
int lineCount = 0;
int currentPage = 0;
int partialCount = 0;

void addLine(const String& s) {
  if (lineCount < MAX_LINES) lines[lineCount++] = s;
}

void wrapText(const String& text) {
  lineCount = 0;
  String word = "";
  String line = "";
  String t = text + " ";
  for (unsigned int i = 0; i < t.length(); i++) {
    char c = t[i];
    if (c == ' ' || c == '\n') {
      if (word.length() > 0) {
        while (word.length() > CHARS_PER_LINE) {
          if (line.length() > 0) { addLine(line); line = ""; }
          addLine(word.substring(0, CHARS_PER_LINE));
          word = word.substring(CHARS_PER_LINE);
        }
        if (line.length() == 0) line = word;
        else if (line.length() + 1 + word.length() <= CHARS_PER_LINE) line += " " + word;
        else { addLine(line); line = word; }
        word = "";
      }
      if (c == '\n' && line.length() > 0) { addLine(line); line = ""; }
    } else {
      word += c;
    }
  }
  if (line.length() > 0) addLine(line);
  if (lineCount == 0) addLine("");
}

int totalPages() {
  int p = (lineCount + LINES_PER_PAGE - 1) / LINES_PER_PAGE;
  return p < 1 ? 1 : p;
}

void drawPage(bool full) {
  if (full || partialCount >= 10) {
    display.setFullWindow();
    partialCount = 0;
  } else {
    display.setPartialWindow(0, 0, display.width(), display.height());
    partialCount++;
  }
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    display.setTextColor(GxEPD_BLACK);
    int start = currentPage * LINES_PER_PAGE;
    for (int i = 0; i < LINES_PER_PAGE && start + i < lineCount; i++) {
      display.setCursor(2, 16 + i * LINE_HEIGHT);
      display.print(lines[start + i]);
    }
    if (totalPages() > 1) {
      String ind = String(currentPage + 1) + "/" + String(totalPages());
      display.setCursor(display.width() - ind.length() * 11 - 2, display.height() - 3);
      display.print(ind);
    }
  } while (display.nextPage());
  display.powerOff();
}

void showText(const String& msg) {
  Serial.println("Screen: " + msg);
  wrapText(msg);
  currentPage = 0;
  drawPage(true);
}

int potPage() {
  long sum = 0;
  for (int i = 0; i < 8; i++) sum += analogRead(POT_PIN);
  float f = (sum / 8) / 4095.0;
  int p = (int)(f * totalPages());
  return constrain(p, 0, totalPages() - 1);
}

bool pressed() {
  if (digitalRead(BTN_SHUTTER) == LOW) {
    delay(30);
    if (digitalRead(BTN_SHUTTER) == LOW) {
      while (digitalRead(BTN_SHUTTER) == LOW) delay(10);
      return true;
    }
  }
  return false;
}

bool initCamera() {
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = 15;
  config.pin_d1 = 17;
  config.pin_d2 = 18;
  config.pin_d3 = 16;
  config.pin_d4 = 14;
  config.pin_d5 = 12;
  config.pin_d6 = 11;
  config.pin_d7 = 48;
  config.pin_xclk = 10;
  config.pin_pclk = 13;
  config.pin_vsync = 38;
  config.pin_href = 47;
  config.pin_sccb_sda = 40;
  config.pin_sccb_scl = 39;
  config.pin_pwdn = -1;
  config.pin_reset = -1;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = FRAMESIZE_SVGA;
  config.jpeg_quality = 12;
  config.fb_count = 1;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) Serial.printf("Camera init error 0x%x\n", err);
  return err == ESP_OK;
}

bool connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < 20000) delay(250);
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("WiFi OK, IP: ");
    Serial.print(WiFi.localIP());
    Serial.print("  signal: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
    return true;
  }
  Serial.println("WiFi failed");
  return false;
}

void testConnection() {
  Serial.printf("Signal: %d dBm\n", WiFi.RSSI());
  WiFiClient plain;
  unsigned long t = millis();
  bool ok80 = plain.connect(SERVER_HOST, 80, 10000);
  Serial.printf("Test TCP port 80: %s (%lu ms)\n", ok80 ? "OK" : "FAILED", millis() - t);
  plain.stop();
  WiFiClientSecure sec;
  sec.setInsecure();
  t = millis();
  bool ok443 = sec.connect(SERVER_HOST, 443, 15000);
  Serial.printf("Test TLS port 443: %s (%lu ms)\n", ok443 ? "OK" : "FAILED", millis() - t);
  if (!ok443) {
    char buf[120];
    sec.lastError(buf, sizeof(buf));
    Serial.printf("TLS error: %s\n", buf);
  }
  sec.stop();
}

void takeAndAsk() {
  showText("Connecting...");
  if (!connectWiFi()) {
    showText("No WiFi. Turn on hotspot and try again.");
    return;
  }
  IPAddress ip;
  if (WiFi.hostByName(SERVER_HOST, ip)) {
    Serial.print("Server IP: ");
    Serial.println(ip);
  } else {
    Serial.println("DNS lookup failed");
  }
  testConnection();

  if (!initCamera()) {
    showText("Camera failed. Check camera and PSRAM setting.");
    return;
  }
  camera_fb_t* fb = NULL;
  for (int i = 0; i < 5; i++) {
    fb = esp_camera_fb_get();
    if (fb) esp_camera_fb_return(fb);
    delay(100);
  }
  fb = esp_camera_fb_get();
  if (!fb) {
    esp_camera_deinit();
    showText("Photo failed. Try again.");
    return;
  }
  size_t len = fb->len;
  uint8_t* jpg = (uint8_t*)ps_malloc(len);
  if (!jpg) {
    esp_camera_fb_return(fb);
    esp_camera_deinit();
    showText("Out of memory. Try again.");
    return;
  }
  memcpy(jpg, fb->buf, len);
  esp_camera_fb_return(fb);
  esp_camera_deinit();
  Serial.printf("Photo: %u bytes, free heap: %u\n", (unsigned)len, (unsigned)ESP.getFreeHeap());

  showText("Thinking...");
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setConnectTimeout(15000);
  http.setTimeout(60000);
  http.begin(client, SERVER_URL);
  http.addHeader("Content-Type", "image/jpeg");
  http.addHeader("X-Token", TOKEN);
  int code = http.POST(jpg, len);
  free(jpg);

  String reply;
  if (code == 200) reply = http.getString();
  else if (code == 403) reply = "Server said not allowed. Check token.";
  else if (code < 0) reply = "Can't reach server: " + http.errorToString(code);
  else reply = "Server error " + String(code) + ". Try again.";
  http.end();
  Serial.println("HTTP code: " + String(code));
  showText(reply);
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("Booting...");
  pinMode(BTN_SHUTTER, INPUT_PULLUP);
  analogReadResolution(12);
  SPI.begin(EPD_SCK, -1, EPD_MOSI, EPD_CS);
  display.init(115200, true, 2, false);
  display.setRotation(1);
  display.setFont(&FreeMonoBold9pt7b);
  showText("Starting...");
  if (connectWiFi()) showText("Ready. Point and press the button.");
  else showText("No WiFi yet. Turn on hotspot, then press the button.");
}

void loop() {
  if (pressed()) {
    takeAndAsk();
    return;
  }
  int p = potPage();
  if (p != currentPage) {
    delay(150);
    p = potPage();
    if (p != currentPage) {
      currentPage = p;
      drawPage(false);
    }
  }
  delay(20);
}
