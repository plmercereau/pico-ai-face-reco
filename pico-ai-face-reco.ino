#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "DFRobot_AI10.h"

// ---------------- AI10 ----------------
#define AI10_TX 0
#define AI10_RX 1
DFRobot_AI10_UART recognize(&Serial1, 115200);

// ---------------- Pico Display Pack (ST7789 240x135) ----------------
#define TFT_SCK   18
#define TFT_MOSI  19
#define TFT_CS    17
#define TFT_DC    16
#define TFT_RST   20
#define TFT_BL    21

// Buttons (active LOW)
#define BTN_Y 15   // Enrol Face
#define BTN_X 14   // Clear/Idle

#ifndef LED_BUILTIN
  #define LED_BUILTIN 25
#endif

Adafruit_ST7789 tft(TFT_CS, TFT_DC, TFT_RST);

// Working orientation for your panel
static const uint8_t ROT = 2;

// Recognition slice (seconds). Library takes integer seconds.
static const uint8_t RECO_SLICE_S = 1;

// Hysteresis (intermittent misses)
static const uint8_t FAILS_TO_CLEAR = 6;

// Time-based clear (fast “cover camera” behaviour)
static const uint32_t CLEAR_AFTER_MS = 2000;

// UI refresh pacing (ms)
static const uint32_t IDLE_REFRESH_MS = 800;

// ---------------- UI state ----------------
String lastTitle, lastLine1, lastLine2;
uint32_t lastIdleDrawMs = 0;

// Face recognition state
String lastRecoName = "";
bool hasReco = false;
uint8_t consecutiveFails = 0;
uint32_t lastFaceSuccessMs = 0;

// ---------------- Serial helper (non-blocking boot) ----------------
void waitForSerial(uint32_t maxWaitMs) {
  uint32_t t0 = millis();
  while (!Serial && (millis() - t0) < maxWaitMs) {
    delay(10);
  }
}
bool serialReady() {
  return (bool)Serial;
}

// ---------------- Helpers ----------------
void ledPulse(uint8_t times, uint16_t onMs = 60, uint16_t offMs = 120) {
  for (uint8_t i = 0; i < times; i++) {
    digitalWrite(LED_BUILTIN, HIGH); delay(onMs);
    digitalWrite(LED_BUILTIN, LOW);  delay(offMs);
  }
}

void drawIfChanged(const String &title, const String &line1, const String &line2, bool force = false) {
  if (!force && title == lastTitle && line1 == lastLine1 && line2 == lastLine2) return;
  lastTitle = title; lastLine1 = line1; lastLine2 = line2;

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextWrap(false);

  tft.setTextSize(2);
  tft.setTextColor(ST77XX_GREEN);
  tft.setCursor(8, 8);
  tft.println(title);

  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 42);
  if (line1.length()) tft.println(line1);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 76);
  if (line2.length()) tft.println(line2);

  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(8, 112);
  tft.println("Y: Enrol Face");
  tft.setCursor(8, 124);
  tft.println("X: Clear/Idle");
}

void forceIdle() {
  hasReco = false;
  consecutiveFails = 0;
  lastRecoName = "";
  lastFaceSuccessMs = 0;
  drawIfChanged("RECO", "No match", "", true);
}

// ---------------- Enrol naming ----------------
uint16_t faceIdx = 1;

String makeFaceName(uint16_t idx) {
  String s("Face");
  s += idx;
  return s;
}

// ---------------- Enrol Face ----------------
sUserData_t enrolFaceNew() {
  String userName = makeFaceName(faceIdx++);
  const char* hint = "Face: ~60cm, centred";

  if (serialReady()) {
    Serial.println();
    Serial.print("[ENROL] "); Serial.println(userName);
  }

  drawIfChanged("ENROL", userName, hint, true);
  sUserData_t u = recognize.enrollUser(eNormal, userName.c_str(), 20);

  if (u.result == eSuccess) {
    ledPulse(2);
    drawIfChanged("ENROL OK", u.userName, "Type: Face", true);
  } else {
    ledPulse(1, 40, 80);
    drawIfChanged("ENROL FAIL", userName, "See Serial", true);
    if (serialReady()) {
      Serial.print("[ENROL] FAIL code="); Serial.println(u.result);
    }
  }
  return u;
}

// ---------------- Setup/Loop ----------------
void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  pinMode(BTN_Y, INPUT_PULLUP);
  pinMode(BTN_X, INPUT_PULLUP);

  // Serial: start it, but never block forever
  Serial.begin(115200);
  waitForSerial(1200);
  if (serialReady()) {
    Serial.println();
    Serial.println("=== Pico Display + SEN0677 (AI10) FACE ONLY ===");
  }

  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);

  SPI.setSCK(TFT_SCK);
  SPI.setTX(TFT_MOSI);
  SPI.begin();

  // Critical fix for your panel
  tft.init(135, 240);
  tft.setRotation(ROT);

  drawIfChanged("BOOT", "Display OK", "", true);

  // AI10 UART
  Serial1.setTX(AI10_TX);
  Serial1.setRX(AI10_RX);
  Serial1.begin(115200);
  delay(50);

  while (!recognize.begin()) {
    if (serialReady()) Serial.println("NO Devices!");
    drawIfChanged("AI10", "NO DEVICE", "Power / TX-RX / GND", true);
    delay(1000);
  }

  recognize.enableFaceFrame();
  drawIfChanged("READY", "Y=Enrol Face", "Show face to recognise", true);
}

void loop() {
  // Buttons (hold works)
  if (digitalRead(BTN_Y) == LOW) { enrolFaceNew(); delay(300); return; }
  if (digitalRead(BTN_X) == LOW) { forceIdle(); delay(250); return; }

  uint32_t now = millis();

  // Recognition slice
  sRecognitionData_t r = recognize.startContinuousFaceRecognition(RECO_SLICE_S);

  // Success: FACE only
  if (r.result == eSuccess && r.type == eFace) {
    ledPulse(1);
    lastRecoName = r.userData.userName;
    hasReco = true;
    consecutiveFails = 0;
    lastFaceSuccessMs = millis();

    drawIfChanged("RECO FACE", lastRecoName, "", false);
    return;
  }

  // If we were recognised previously, decide whether to clear
  if (hasReco) {
    // Hard clear if camera error is reported
    if (r.result == eFailedCamera) {
      hasReco = false;
      consecutiveFails = 0;
      lastRecoName = "";
      lastFaceSuccessMs = 0;
      drawIfChanged("RECO", "No match", "Camera error", false);
      return;
    }

    if (consecutiveFails < 255) consecutiveFails++;

    // Time-based clear
    if (lastFaceSuccessMs != 0 && (millis() - lastFaceSuccessMs) >= CLEAR_AFTER_MS) {
      hasReco = false;
      consecutiveFails = 0;
      lastRecoName = "";
      lastFaceSuccessMs = 0;
      drawIfChanged("RECO", "No match", "", false);
      return;
    }

    // Fallback clear
    if (consecutiveFails >= FAILS_TO_CLEAR) {
      hasReco = false;
      consecutiveFails = 0;
      lastRecoName = "";
      lastFaceSuccessMs = 0;
      drawIfChanged("RECO", "No match", "", false);
      return;
    }

    // Keep showing RECO
    return;
  }

  // Not in recognised state: show idle occasionally
  if (now - lastIdleDrawMs > IDLE_REFRESH_MS) {
    lastIdleDrawMs = now;
    drawIfChanged("RECO", "No match", "", false);
  }
}