#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <time.h>
#include <sys/time.h>
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>
#include <Preferences.h>

// Geometry Dash Küresel Engel Türleri
enum GeoObsType { GEO_SPIKE, GEO_CEIL_SPIKE, GEO_BLOCK, GEO_PORTAL_FLIP };

Preferences prefs;

// ESP32-C3 Super Mini Donanım Pinleri
#define OLED_SDA 5
#define OLED_SCL 9
#define BUTTON_PIN 6

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_ADDR 0x3C

Adafruit_SSD1306 oled(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// Açılış Ekranı Ayarı
bool showBootScreen = true;

// ==========================================
//               SİSTEM MODLARI
// ==========================================
enum AppMode { 
  MODE_BUDDY, 
  MODE_EMOTION_MENU,
  MODE_GAMES_MENU, 
  MODE_FISH,         // Chill Balık Gölet Modu
  MODE_MAIN_MENU, 
  MODE_CHANCE_MENU,
  MODE_BT_MENU,
  MODE_CLOCK, 
  MODE_CAMERA,
  MODE_REELS,
  MODE_STOPWATCH,
  MODE_FLASHLIGHT,
  // 10 Oyun Modu:
  MODE_DINO, 
  MODE_FLAPPY,
  MODE_PONG,
  MODE_REACTION,
  MODE_STACK,
  MODE_LOCK,
  MODE_LANE,
  MODE_SPACE,
  MODE_SNAKE,
  MODE_GEODASH,
  // Şans Modları:
  MODE_COIN,
  MODE_DICE,
  MODE_8BALL
};
AppMode currentMode = MODE_BUDDY;

// Yeniden Düzenlenen Ana Menü
const char* mainMenuItems[] = {
  "BUDDY MODU",
  "DUYGULAR >",
  "OYUNLAR >",
  "BALIK",
  "SAAT & TARIH",
  "KAMERA",
  "REELS KAYDIR",
  "KRONOMETRE",
  "EKRAN FENERI",
  "SANS MODU >",
  "BLUETOOTH >"
};
const int MAIN_MENU_COUNT = 11;
int selectedMainMenuIndex = 0;

// Oyunlar Menüsü
const char* gamesMenuItems[] = {
  "DINO KOSU",
  "FLAPPY BIRD",
  "REFLEKS TENIS",
  "HIZ TESTI",
  "KULE DIKME",
  "KILIT KIRMA",
  "TRAFIK MAGANDASI",
  "UZAY SAVUNMA",
  "YILAN OYUNU",
  "GEOMETRY DASH",
  "< GERI"
};
const int GAMES_MENU_COUNT = 11;
int selectedGamesMenuIndex = 0;

// Şans Menüsü
const char* chanceMenuItems[] = {
  "YAZI TURA",
  "ZAR AT",
  "SIHIRLI 8 TOP",
  "< GERI"
};
const int CHANCE_MENU_COUNT = 4;
int selectedChanceMenuIndex = 0;

// Bluetooth Menüsü
const int BT_MENU_COUNT = 3;
int selectedBtMenuIndex = 0;

// Buton Kontrolleri
const uint32_t DEBOUNCE_TIME = 35;
const uint32_t LONG_PRESS_TIME = 550;
int lastRawState = HIGH;
int stableState = HIGH;
uint32_t lastDebounceTime = 0;
uint32_t pressStartTime = 0;
bool isLongPressHandled = false;

uint32_t lastShortPressReleaseTime = 0;

// Oyun Buton Tetikleyicileri
bool dinoJumpRequested = false;
bool flappyFlapRequested = false;
bool stackDropRequested = false;
bool lockTapRequested = false;
bool laneToggleRequested = false;
bool spaceShootRequested = false;
bool snakeTurnRequested = false;
bool geoJumpRequested = false;
bool actionTriggered = false;
bool fishFeedRequested = false;

// ==========================================
//    BLUETOOTH GENEL DEĞİŞKENLERİ
// ==========================================
bool btEnabled = true;
bool notifEnabled = true;
bool bleConnected = false;
bool ancsSubscribed = false;

static const uint8_t hidReportMap[] = {
  0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x01,
  0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x01,
  0x09, 0xE9, 0x81, 0x02, 0x95, 0x07, 0x81, 0x03, 0xC0,
  0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x02,
  0x09, 0x01, 0xA1, 0x00, 0x05, 0x09, 0x19, 0x01,
  0x29, 0x03, 0x15, 0x00, 0x25, 0x01, 0x95, 0x03,
  0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x05,
  0x81, 0x03, 0x05, 0x01, 0x09, 0x30, 0x09, 0x31,
  0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08,
  0x95, 0x03, 0x81, 0x06, 0xC0, 0xC0
};

NimBLEHIDDevice* pHid = nullptr;
NimBLECharacteristic* pHidInput = nullptr;
NimBLECharacteristic* pHidMouse = nullptr;

bool cameraShooting = false;
uint32_t shootStartTime = 0;

void triggerCameraShot() {
  cameraShooting = true;
  shootStartTime = millis();

  if (pHidInput && bleConnected) {
    uint8_t press[1] = { 0x01 };
    pHidInput->setValue(press, 1);
    pHidInput->notify();
    delay(50);
    uint8_t release[1] = { 0x00 };
    pHidInput->setValue(release, 1);
    pHidInput->notify();
  }

  oled.invertDisplay(true);
  delay(40);
  oled.invertDisplay(false);
}

bool reelsScrolling = false;
uint32_t reelsScrollStartTime = 0;

void triggerReelsScroll() {
  reelsScrolling = true;
  reelsScrollStartTime = millis();

  if (pHidMouse && bleConnected) {
    int8_t scrollStep = -10;
    uint8_t mouseScroll[4] = { 0x00, 0x00, 0x00, (uint8_t)scrollStep };
    pHidMouse->setValue(mouseScroll, 4);
    pHidMouse->notify();
    delay(25);
    uint8_t mouseRelease[4] = { 0x00, 0x00, 0x00, 0x00 };
    pHidMouse->setValue(mouseRelease, 4);
    pHidMouse->notify();
  }
}

// ==========================================
//    BLUETOOTH & BİLDİRİM AYARLARI
// ==========================================
static BLEUUID ANCS_SERVICE_UUID("7905F431-B5CE-4E99-A40F-4B1E122D00D0");
static BLEUUID NOTIF_SOURCE_UUID("9FBF120D-6301-42D9-8C58-25E699A21DBD");
static BLEUUID CONTROL_POINT_UUID("69D1D8F3-45E1-49A8-9821-9BBDF552D87F");
static BLEUUID DATA_SOURCE_UUID("22EAC6E9-24D6-4BB5-BE44-446AE75CE6A6");
static BLEUUID CTS_SERVICE_UUID((uint16_t)0x1805);
static BLEUUID CTS_CHAR_UUID((uint16_t)0x2A2B);

#define UART_SERVICE_UUID      "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define UART_CHAR_RX           "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"

BLERemoteCharacteristic* pNotificationSource = nullptr;
BLERemoteCharacteristic* pControlPoint = nullptr;
BLERemoteCharacteristic* pDataSource = nullptr;

bool notifActive = false;
String notifHeader = "";
String notifMessage = "";
uint32_t notifStartTime = 0;

void triggerNotificationPopup(const String& header, const String& msg) {
  if (!btEnabled || !notifEnabled) return;
  notifHeader = header;
  notifMessage = msg;
  notifActive = true;
  notifStartTime = millis();
}

void ancsDataSourceCallback(BLERemoteCharacteristic* pChar, uint8_t* pData, size_t length, bool isNotify) {
  if (length > 8) {
    String msg = "";
    for (size_t i = 8; i < length && i < 28; i++) {
      if (pData[i] >= 32 && pData[i] <= 126) msg += (char)pData[i];
    }
    if (msg.length() > 0) {
      notifMessage = msg;
    }
  }
}

void ancsNotificationCallback(BLERemoteCharacteristic* pChar, uint8_t* pData, size_t length, bool isNotify) {
  if (length < 8) return;

  uint8_t eventID = pData[0];
  uint8_t categoryID = pData[2];

  if (eventID == 0) {
    if (categoryID == 1) {
      triggerNotificationPopup("GELEN ARAMA!", "Cagri Var...");
    } else if (categoryID == 4) {
      triggerNotificationPopup("WHATSAPP", "Yeni Mesaj");
    } else if (categoryID == 6) {
      triggerNotificationPopup("SMS MESAJI", "Yeni Ileti");
    } else {
      triggerNotificationPopup("BILDIRIM", "Yeni Uyari");
    }

    uint8_t req[] = {
      0x00, 
      pData[4], pData[5], pData[6], pData[7],
      0x01, 0x14, 0x00,
      0x03, 0x20, 0x00
    };
    if (pControlPoint) {
      pControlPoint->writeValue(req, sizeof(req), false);
    }
  }
}

void syncTimeFromAppleCTS(NimBLEClient* pClient) {
  BLERemoteService* pCts = pClient->getService(CTS_SERVICE_UUID);
  if (pCts) {
    BLERemoteCharacteristic* pTimeChar = pCts->getCharacteristic(CTS_CHAR_UUID);
    if (pTimeChar && pTimeChar->canRead()) {
      std::string val = pTimeChar->readValue();
      if (val.length() >= 7) {
        const uint8_t* d = (const uint8_t*)val.data();
        struct tm t;
        t.tm_year = (d[0] | (d[1] << 8)) - 1900;
        t.tm_mon  = d[2] - 1;
        t.tm_mday = d[3];
        t.tm_hour = d[4];
        t.tm_min  = d[5];
        t.tm_sec  = d[6];
        t.tm_isdst = -1;

        time_t epoch = mktime(&t);
        struct timeval tv = { .tv_sec = epoch, .tv_usec = 0 };
        settimeofday(&tv, NULL);
      }
    }
  }
}

void parseAndroidBLE(String cmd) {
  cmd.trim();
  if (cmd.startsWith("SETTIME:")) {
    int h, m, s, day, mon, yr;
    if (sscanf(cmd.c_str(), "SETTIME:%d:%d:%d:%d:%d:%d", &h, &m, &s, &day, &mon, &yr) == 6) {
      struct tm t;
      t.tm_hour = h; t.tm_min = m; t.tm_sec = s;
      t.tm_mday = day; t.tm_mon = mon - 1; t.tm_year = yr - 1900;
      t.tm_isdst = -1;
      time_t epoch = mktime(&t);
      struct timeval tv = { .tv_sec = epoch, .tv_usec = 0 };
      settimeofday(&tv, NULL);

      triggerNotificationPopup("SAAT GUNCEL!", String(h) + ":" + (m < 10 ? "0" : "") + String(m));
    }
  } else if (cmd.startsWith("EPOCH:")) {
    time_t epoch = atol(cmd.substring(6).c_str());
    if (epoch > 100000) {
      struct timeval tv = { .tv_sec = epoch, .tv_usec = 0 };
      settimeofday(&tv, NULL);
      struct tm* t = localtime(&epoch);
      triggerNotificationPopup("SAAT GUNCEL!", String(t->tm_hour) + ":" + (t->tm_min < 10 ? "0" : "") + String(t->tm_min));
    }
  } else if (cmd.startsWith("CALL:")) {
    triggerNotificationPopup("GELEN ARAMA!", cmd.substring(5));
  } else if (cmd.startsWith("NOTIF:")) {
    int firstColon = cmd.indexOf(':', 6);
    if (firstColon != -1) {
      triggerNotificationPopup(cmd.substring(6, firstColon), cmd.substring(firstColon + 1));
    } else {
      triggerNotificationPopup("BILDIRIM", cmd.substring(6));
    }
  }
}

class AndroidUARTCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* pChar, NimBLEConnInfo& connInfo) override {
    std::string rxVal = pChar->getValue();
    if (rxVal.length() > 0) {
      String received = "";
      for (size_t i = 0; i < rxVal.length(); i++) received += (char)rxVal[i];
      parseAndroidBLE(received);
    }
  }
};

class ServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo) override {
    bleConnected = true;
  }
  void onDisconnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo, int reason) override {
    bleConnected = false;
    ancsSubscribed = false;
    if (btEnabled) {
      NimBLEDevice::startAdvertising();
    }
  }
  void onAuthenticationComplete(NimBLEConnInfo& connInfo) override {
    if (connInfo.isBonded()) {
      NimBLEClient* pClient = NimBLEDevice::getClientByHandle(connInfo.getConnHandle());
      if (pClient) {
        syncTimeFromAppleCTS(pClient);

        BLERemoteService* pAncs = pClient->getService(ANCS_SERVICE_UUID);
        if (pAncs) {
          pNotificationSource = pAncs->getCharacteristic(NOTIF_SOURCE_UUID);
          pControlPoint       = pAncs->getCharacteristic(CONTROL_POINT_UUID);
          pDataSource         = pAncs->getCharacteristic(DATA_SOURCE_UUID);

          if (pNotificationSource && pControlPoint && pDataSource) {
            pNotificationSource->subscribe(true, ancsNotificationCallback);
            pDataSource->subscribe(true, ancsDataSourceCallback);
            ancsSubscribed = true;
          }
        }
      }
    }
  }
};

void setBluetoothPower(bool enable) {
  btEnabled = enable;
  prefs.putBool("bt_en", btEnabled);
  if (!btEnabled) {
    bleConnected = false;
    ancsSubscribed = false;
    notifActive = false;
    NimBLEDevice::getAdvertising()->stop();
    NimBLEDevice::getServer()->disconnect(0);
  } else {
    NimBLEDevice::startAdvertising();
  }
}

// ==========================================
//    DUYGU SİSTEMİ (12 DUYGU MOTORU)
// ==========================================
enum Emotion { 
  EMO_NORMAL, 
  EMO_HAPPY, 
  EMO_ANGRY, 
  EMO_CURIOUS, 
  EMO_SUSPICIOUS, 
  EMO_SAD, 
  EMO_COOL,
  EMO_SHOCKED,    
  EMO_SWEAT,      
  EMO_FREEZE,     
  EMO_SCARED,     
  EMO_SLEEPY,     
  EMO_IN_LOVE     
};
Emotion currentEmotion = EMO_NORMAL;
uint32_t inLoveEndTime = 0;

const uint32_t EMOTION_DURATION = 8000;

const int REGULAR_EMOTION_COUNT = 12;
const char* emotionNames[REGULAR_EMOTION_COUNT] = {
  "NORMAL", "MUTLU", "KIZGIN", "MERAKLI", "SUPHECI", 
  "UZGUN", "HAVALI", "SASKIN", "TERLEME", "DONMA",
  "KORKMUS", "UYKULU"
};
const Emotion allRegularEmotions[REGULAR_EMOTION_COUNT] = {
  EMO_NORMAL, EMO_HAPPY, EMO_ANGRY, EMO_CURIOUS, EMO_SUSPICIOUS, 
  EMO_SAD, EMO_COOL, EMO_SHOCKED, EMO_SWEAT, EMO_FREEZE,
  EMO_SCARED, EMO_SLEEPY
};

bool emotionEnabled[REGULAR_EMOTION_COUNT] = { 
  true, true, true, true, true, 
  true, true, true, true, true,
  true, true
};

Emotion activeBag[REGULAR_EMOTION_COUNT];
int activeBagCount = 12;
int currentBagIndex = 0;

void rebuildAndShuffleEmotionBag() {
  activeBagCount = 0;
  for (int i = 0; i < REGULAR_EMOTION_COUNT; i++) {
    if (emotionEnabled[i]) {
      activeBag[activeBagCount++] = allRegularEmotions[i];
    }
  }
  
  if (activeBagCount == 0) {
    emotionEnabled[0] = true;
    activeBag[0] = EMO_NORMAL;
    activeBagCount = 1;
  }

  if (activeBagCount > 1) {
    Emotion lastEmotion = activeBag[activeBagCount - 1];
    for (int i = activeBagCount - 1; i > 0; i--) {
      int j = random(0, i + 1);
      Emotion temp = activeBag[i];
      activeBag[i] = activeBag[j];
      activeBag[j] = temp;
    }
    if (activeBag[0] == lastEmotion && activeBagCount > 1) {
      Emotion temp = activeBag[0];
      activeBag[0] = activeBag[1];
      activeBag[1] = temp;
    }
  }
  currentBagIndex = 0;
  currentEmotion = activeBag[0];
}

const int EMOTION_MENU_COUNT = 14;
int selectedEmotionMenuIndex = 0;

const int EYE_W = 28;
const int EYE_H = 32;
const int EYE_R = 7;
const int EYE_GAP = 14;
const int BASE_LEFT_X = (SCREEN_WIDTH / 2) - (EYE_GAP / 2) - EYE_W;
const int BASE_RIGHT_X = (SCREEN_WIDTH / 2) + (EYE_GAP / 2);
const int BASE_Y = 16;

float eyeX = 0, eyeY = 0;
float eyeVelX = 0, eyeVelY = 0;
float targetEyeX = 0, targetEyeY = 0;
uint32_t nextLookTime = 0;
uint32_t nextEmotionChange = 0;

bool isBlinking = false;
uint32_t blinkStart = 0;
uint32_t nextBlinkTime = 0;

void drawSolidHeartEye(int x, int y, int w, int h) {
  int r = w / 4;
  int cy = y + r + 2;
  oled.fillCircle(x + r, cy, r, SSD1306_WHITE);
  oled.fillCircle(x + w - r - 1, cy, r, SSD1306_WHITE);
  oled.fillTriangle(x, cy, x + w - 1, cy, x + w / 2, y + h - 1, SSD1306_WHITE);
  oled.fillRect(x, cy, w, r, SSD1306_WHITE);
}

void drawXEye(int x, int y, int w, int h) {
  for (int t = -2; t <= 2; t++) {
    oled.drawLine(x + 3 + t, y + 3, x + w - 4 + t, y + h - 4, SSD1306_WHITE);
    oled.drawLine(x + 3, y + 3 + t, x + w - 4, y + h - 4 + t, SSD1306_WHITE);
    oled.drawLine(x + 3 + t, y + h - 4, x + w - 4 + t, y + 3, SSD1306_WHITE);
    oled.drawLine(x + 3, y + h - 4 + t, x + w - 4, y + 3 + t, SSD1306_WHITE);
  }
}

void drawTearDrop(int x, int y) {
  if (y < 1 || y > 61) return;
  oled.drawPixel(x, y, SSD1306_WHITE);
  oled.drawFastHLine(x - 1, y + 1, 3, SSD1306_WHITE);
  oled.drawFastHLine(x - 1, y + 2, 3, SSD1306_WHITE);
  oled.drawPixel(x, y + 3, SSD1306_WHITE);
}

void drawZLetter(int x, int y, int size) {
  if (y < 0 || y > 60 || x < 0 || x > 124) return;
  if (size == 1) {
    oled.drawFastHLine(x, y, 3, SSD1306_WHITE);
    oled.drawPixel(x + 1, y + 1, SSD1306_WHITE);
    oled.drawFastHLine(x, y + 2, 3, SSD1306_WHITE);
  } else if (size == 2) {
    oled.drawFastHLine(x, y, 4, SSD1306_WHITE);
    oled.drawPixel(x + 2, y + 1, SSD1306_WHITE);
    oled.drawPixel(x + 1, y + 2, SSD1306_WHITE);
    oled.drawFastHLine(x, y + 3, 4, SSD1306_WHITE);
  } else {
    oled.drawFastHLine(x, y, 5, SSD1306_WHITE);
    oled.drawPixel(x + 3, y + 1, SSD1306_WHITE);
    oled.drawPixel(x + 2, y + 2, SSD1306_WHITE);
    oled.drawPixel(x + 1, y + 3, SSD1306_WHITE);
    oled.drawFastHLine(x, y + 4, 5, SSD1306_WHITE);
  }
}

void drawDizzyKOAnimation(uint32_t elapsed) {
  int shakeX = (int)(sin(elapsed * 0.025f) * 2.5f);
  int shakeY = (int)(cos(elapsed * 0.02f) * 1.5f);

  int lx = BASE_LEFT_X + shakeX;
  int rx = BASE_RIGHT_X + shakeX;
  int ly = BASE_Y + shakeY;

  drawXEye(lx, ly, EYE_W, EYE_H);
  drawXEye(rx, ly, EYE_W, EYE_H);

  float starAngle = elapsed * 0.007f;
  int s1X = 64 + (int)(cos(starAngle) * 26);
  int s1Y = 7 + (int)(sin(starAngle) * 4);
  int s2X = 64 + (int)(cos(starAngle + PI) * 26);
  int s2Y = 7 + (int)(sin(starAngle + PI) * 4);

  oled.drawPixel(s1X, s1Y, SSD1306_WHITE);
  oled.drawPixel(s1X - 1, s1Y, SSD1306_WHITE);
  oled.drawPixel(s1X + 1, s1Y, SSD1306_WHITE);
  oled.drawPixel(s1X, s1Y - 1, SSD1306_WHITE);
  oled.drawPixel(s1X, s1Y + 1, SSD1306_WHITE);

  oled.drawPixel(s2X, s2Y, SSD1306_WHITE);
  oled.drawPixel(s2X - 1, s2Y, SSD1306_WHITE);
  oled.drawPixel(s2X + 1, s2Y, SSD1306_WHITE);
  oled.drawPixel(s2X, s2Y - 1, SSD1306_WHITE);
  oled.drawPixel(s2X, s2Y + 1, SSD1306_WHITE);

  oled.drawFastHLine(56, 54, 16, SSD1306_WHITE);
  oled.drawPixel(55, 53, SSD1306_WHITE);
  oled.drawPixel(72, 55, SSD1306_WHITE);
}

// ==========================================
//          AÇILIŞ KARŞILAMA EKRANI
// ==========================================
void displayBootScreen() {
  uint32_t start = millis();
  while (millis() - start < 3200) {
    if (digitalRead(BUTTON_PIN) == LOW) {
      delay(40);
      break;
    }

    uint32_t elapsed = millis() - start;
    oled.clearDisplay();
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);

    int16_t x1, y1; uint16_t w, h;
    oled.getTextBounds("BUDDY Vol 1.0", 0, 3, &x1, &y1, &w, &h);
    oled.setCursor((SCREEN_WIDTH - w) / 2, 3);
    oled.print("BUDDY Vol 1.0");

    oled.drawFastHLine(14, 14, 100, SSD1306_WHITE);

    oled.getTextBounds("ESRA ICIN", 0, 20, &x1, &y1, &w, &h);
    oled.setCursor((SCREEN_WIDTH - w) / 2, 20);
    oled.print("ESRA ICIN");

    oled.getTextBounds("OZEL OLARAK URETILDI", 0, 32, &x1, &y1, &w, &h);
    oled.setCursor((SCREEN_WIDTH - w) / 2, 32);
    oled.print("OZEL OLARAK URETILDI");

    int heartPulse = (int)(sin(elapsed * 0.012f) * 1.6f);
    drawSolidHeartEye(64 - 5 - (heartPulse / 2), 44 - (heartPulse / 2), 10 + heartPulse, 9 + heartPulse);

    int barW = map(elapsed, 0, 3000, 0, 88);
    if (barW > 88) barW = 88;
    oled.drawRoundRect(20, 56, 88, 5, 2, SSD1306_WHITE);
    if (barW > 2) {
      oled.fillRect(22, 57, barW - 4, 3, SSD1306_WHITE);
    }

    oled.display();
    delay(20);
  }

  oled.clearDisplay();
  oled.display();
  delay(100);
}

void updateEyesBehavior() {
  uint32_t now = millis();

  if (currentEmotion == EMO_IN_LOVE && now > inLoveEndTime) {
    currentEmotion = (activeBagCount > 0) ? activeBag[currentBagIndex] : EMO_NORMAL;
    nextEmotionChange = now + EMOTION_DURATION;
  }

  if (currentEmotion == EMO_FREEZE) {
    targetEyeX = 0; targetEyeY = 0;
    eyeX *= 0.82f; eyeY *= 0.82f;
    eyeVelX = 0; eyeVelY = 0;
  } 
  else if (currentEmotion == EMO_SCARED) {
    if (now > nextLookTime) {
      nextLookTime = now + random(140, 360);
      targetEyeX = random(-26, 27);
      targetEyeY = random(-14, 15);
    }
    float forceX = (targetEyeX - eyeX) * 0.35f;
    float forceY = (targetEyeY - eyeY) * 0.35f;
    eyeVelX = (eyeVelX + forceX) * 0.60f;
    eyeVelY = (eyeVelY + forceY) * 0.72f;
    eyeX += eyeVelX; eyeY += eyeVelY;
  }
  else if (currentEmotion == EMO_SWEAT) {
    if (now > nextLookTime) {
      nextLookTime = now + random(750, 1600);
      targetEyeX = random(-18, 19);
      targetEyeY = 4.0f;
    }
    float forceX = (targetEyeX - eyeX) * 0.14f;
    float forceY = (targetEyeY - eyeY) * 0.14f;
    eyeVelX = (eyeVelX + forceX) * 0.72f;
    eyeVelY = (eyeVelY + forceY) * 0.72f;
    eyeX += eyeVelX; eyeY += eyeVelY;
  }
  else if (currentEmotion == EMO_SAD) {
    if (now > nextLookTime) {
      nextLookTime = now + random(1800, 3200);
      targetEyeX = random(-12, 13);
      targetEyeY = random(2, 9);
    }
    float forceX = (targetEyeX - eyeX) * 0.055f;
    float forceY = (targetEyeY - eyeY) * 0.055f;
    eyeVelX = (eyeVelX + forceX) * 0.68f;
    eyeVelY = (eyeVelY + forceY) * 0.68f;
    eyeX += eyeVelX; eyeY += eyeVelY;
  }
  else if (currentEmotion == EMO_SLEEPY) {
    if (now > nextLookTime) {
      nextLookTime = now + random(2800, 4500);
      targetEyeX = random(-16, 17);
      targetEyeY = random(4, 14);
    }
    float forceX = (targetEyeX - eyeX) * 0.035f;
    float forceY = (targetEyeY - eyeY) * 0.035f;
    eyeVelX = (eyeVelX + forceX) * 0.65f;
    eyeVelY = (eyeVelY + forceY) * 0.65f;
    eyeX += eyeVelX; eyeY += eyeVelY;
  }
  else {
    if (now > nextLookTime) {
      nextLookTime = now + random(1000, 2001);
      float oldTargetX = targetEyeX;
      int pattern = random(0, 100);

      if (pattern < 40) {
        targetEyeX = (random(0, 2) == 0) ? -29 : 29;
        targetEyeY = (random(0, 2) == 0) ? -16 : 16;
      } else if (pattern < 70) {
        if (random(0, 2) == 0) {
          targetEyeX = (random(0, 2) == 0) ? -29 : 29;
          targetEyeY = random(-16, 17);
        } else {
          targetEyeX = random(-29, 30);
          targetEyeY = (random(0, 2) == 0) ? -16 : 16;
        }
      } else {
        targetEyeX = random(-29, 30);
        targetEyeY = random(-16, 17);
      }

      if (abs(targetEyeX - oldTargetX) > 28 && !isBlinking && random(0, 10) > 3) {
        isBlinking = true;
        blinkStart = now;
      }
    }

    float forceX = (targetEyeX - eyeX) * 0.12f;
    float forceY = (targetEyeY - eyeY) * 0.12f;
    eyeVelX = (eyeVelX + forceX) * 0.72f;
    eyeVelY = (eyeVelY + forceY) * 0.72f;
    eyeX += eyeVelX;
    eyeY += eyeVelY;
  }

  if (!isBlinking && now > nextBlinkTime && currentEmotion != EMO_COOL) {
    isBlinking = true;
    blinkStart = now;
    nextBlinkTime = now + random(2000, 4800);
  }

  if (now > nextEmotionChange && currentEmotion != EMO_IN_LOVE) {
    nextEmotionChange = now + EMOTION_DURATION;
    if (activeBagCount > 0) {
      currentBagIndex++;
      if (currentBagIndex >= activeBagCount) {
        rebuildAndShuffleEmotionBag();
      } else {
        currentEmotion = activeBag[currentBagIndex];
      }
    }
  }
}

void drawBuddyEyes() {
  updateEyesBehavior();

  float microDriftX = (currentEmotion == EMO_FREEZE) ? 0 : sin(millis() * 0.003f) * 0.75f;
  float microDriftY = (currentEmotion == EMO_FREEZE || currentEmotion == EMO_SWEAT) ? 0 : cos(millis() * 0.0035f) * 0.55f;

  int lx = BASE_LEFT_X + (int)(eyeX + microDriftX);
  int rx = BASE_RIGHT_X + (int)(eyeX + microDriftX);
  int ly = BASE_Y + (int)(eyeY + microDriftY);

  lx = constrain(lx, 0, SCREEN_WIDTH - (EYE_W * 2 + EYE_GAP));
  rx = lx + EYE_W + EYE_GAP;
  ly = constrain(ly, 0, SCREEN_HEIGHT - EYE_H);

  if (currentEmotion == EMO_COOL) {
    int gY = ly + 4;
    int gH = 22;

    oled.fillRect(lx - 5, gY, (rx + EYE_W + 5) - (lx - 5), 4, SSD1306_WHITE);
    oled.fillRoundRect(lx - 2, gY + 2, EYE_W + 4, gH, 3, SSD1306_WHITE);
    oled.fillRoundRect(rx - 2, gY + 2, EYE_W + 4, gH, 3, SSD1306_WHITE);
    oled.fillRect(lx + EYE_W + 2, gY + 6, EYE_GAP - 4, 3, SSD1306_WHITE);
    oled.fillRect(lx - 6, gY + 3, 4, 2, SSD1306_WHITE);
    oled.fillRect(rx + EYE_W + 2, gY + 3, 4, 2, SSD1306_WHITE);

    oled.fillRoundRect(lx, gY + 5, EYE_W, gH - 5, 2, SSD1306_BLACK);
    oled.fillRoundRect(rx, gY + 5, EYE_W, gH - 5, 2, SSD1306_BLACK);

    oled.drawLine(lx + 5, gY + gH - 3, lx + 12, gY + 6, SSD1306_WHITE);
    oled.drawLine(lx + 6, gY + gH - 3, lx + 13, gY + 6, SSD1306_WHITE);
    oled.drawLine(lx + 15, gY + gH - 3, lx + 19, gY + 11, SSD1306_WHITE);

    oled.drawLine(rx + 5, gY + gH - 3, rx + 12, gY + 6, SSD1306_WHITE);
    oled.drawLine(rx + 6, gY + gH - 3, rx + 13, gY + 6, SSD1306_WHITE);
    oled.drawLine(rx + 15, gY + gH - 3, rx + 19, gY + 11, SSD1306_WHITE);

    int mouthY = constrain(gY + gH + 4, 0, 60);
    int mouthX = rx - 5;
    oled.drawFastHLine(mouthX, mouthY + 2, 6, SSD1306_WHITE);
    oled.drawPixel(mouthX + 6, mouthY + 1, SSD1306_WHITE);
    oled.drawPixel(mouthX + 7, mouthY, SSD1306_WHITE);
    return;
  }

  if (currentEmotion == EMO_SHOCKED) {
    int shockH = 34;
    int shockW = 24;
    int curYShock = constrain(ly, 0, SCREEN_HEIGHT - shockH);

    oled.fillRoundRect(lx + 2, curYShock, shockW, shockH, 7, SSD1306_WHITE);
    oled.fillRoundRect(rx + 2, curYShock, shockW, shockH, 7, SSD1306_WHITE);

    int mouthX = (lx + 2 + shockW + rx + 2) / 2;
    int mouthY = constrain(curYShock + shockH - 3, 10, 59);

    oled.drawCircle(mouthX, mouthY, 3, SSD1306_WHITE);
    oled.fillCircle(mouthX, mouthY, 2, SSD1306_BLACK);
    return;
  }

  if (currentEmotion == EMO_SCARED) {
    int jX = random(-2, 3);
    int jY = random(-2, 3);
    int scH = 22;
    int scW = 20;
    int scY = constrain(ly + (EYE_H - scH) / 2 + jY, 0, SCREEN_HEIGHT - scH);

    oled.fillRoundRect(lx + 4 + jX, scY, scW, scH, 5, SSD1306_WHITE);
    oled.fillRoundRect(rx + 4 + jX, scY, scW, scH, 5, SSD1306_WHITE);
    return;
  }

  if (currentEmotion == EMO_SLEEPY) {
    int slH = 8;
    int slY = ly + (EYE_H - slH) / 2 + 3;
    oled.fillRoundRect(lx, slY, EYE_W, slH, 3, SSD1306_WHITE);
    oled.fillRoundRect(rx, slY, EYE_W, slH, 3, SSD1306_WHITE);

    int yawnW = 8 + ((millis() / 400) % 4) * 2;
    int yawnH = 4 + ((millis() / 400) % 4);
    int mX = (lx + rx + EYE_W) / 2;
    int mY = constrain(slY + slH + 4, 0, 58);
    oled.drawRoundRect(mX - yawnW / 2, mY, yawnW, yawnH, 2, SSD1306_WHITE);

    int zCycle = (millis() / 80) % 36;
    int z1X = rx + EYE_W + 3 + (zCycle / 4);
    int z1Y = constrain(slY - 2 - zCycle, 0, 60);
    drawZLetter(z1X, z1Y, 1);

    int z2Cycle = (zCycle + 12) % 36;
    int z2X = rx + EYE_W + 6 + (z2Cycle / 3);
    int z2Y = constrain(slY - 6 - z2Cycle, 0, 60);
    drawZLetter(z2X, z2Y, 2);

    int z3Cycle = (zCycle + 24) % 36;
    int z3X = rx + EYE_W + 9 + (z3Cycle / 2);
    int z3Y = constrain(slY - 10 - z3Cycle, 0, 60);
    drawZLetter(z3X, z3Y, 3);
    return;
  }

  if (currentEmotion == EMO_SUSPICIOUS) {
    int suspH_L = 9;
    int suspH_R = 6;
    int suspY_L = ly + (EYE_H - suspH_L) / 2;
    int suspY_R = ly + (EYE_H - suspH_R) / 2;

    oled.fillRoundRect(lx, suspY_L, EYE_W, suspH_L, 2, SSD1306_WHITE);
    oled.fillRoundRect(rx, suspY_R, EYE_W, suspH_R, 2, SSD1306_WHITE);
    return;
  }

  if (currentEmotion == EMO_SWEAT) {
    int swH = 25;
    int swY = constrain(ly + 4, 3, SCREEN_HEIGHT - swH - 2);

    oled.fillRoundRect(lx, swY, EYE_W, swH, 4, SSD1306_WHITE);
    oled.fillRoundRect(rx, swY, EYE_W, swH, 4, SSD1306_WHITE);

    oled.fillTriangle(lx - 1, swY - 1, lx + EYE_W - 3, swY - 1, lx - 1, swY + 15, SSD1306_BLACK);
    oled.fillTriangle(rx + 3, swY - 1, rx + EYE_W + 1, swY - 1, rx + EYE_W + 1, swY + 15, SSD1306_BLACK);

    const int sweatChannels[7] = { 12, 30, 48, 64, 80, 98, 116 };
    const int maxDepths[7]     = { 26, 30, 24, 31, 27, 29, 25 };

    for (int i = 0; i < 7; i++) {
      int speed = 16 + (i % 3) * 4; 
      int cycleRange = maxDepths[i] + 7;
      int dY = ((millis() + i * 210) / speed) % cycleRange;

      if (dY <= maxDepths[i]) {
        drawTearDrop(sweatChannels[i], dY);
      }
    }
    return;
  }

  if (currentEmotion == EMO_FREEZE) {
    int shivX = (int)(sin(millis() * 0.09f) * 1.6f);
    int shivY = (int)(cos(millis() * 0.08f) * 0.8f);

    int flx = lx + shivX;
    int frx = rx + shivX;
    int fly = ly + shivY;

    int fH = 24;
    oled.fillRoundRect(flx, fly, EYE_W, fH, 4, SSD1306_WHITE);
    oled.fillRoundRect(frx, fly, EYE_W, fH, 4, SSD1306_WHITE);

    oled.fillTriangle(flx + 3, fly + fH, flx + 7, fly + fH, flx + 5, fly + fH + 6, SSD1306_WHITE);
    oled.fillTriangle(flx + 10, fly + fH, flx + 16, fly + fH, flx + 13, fly + fH + 8, SSD1306_WHITE);
    oled.fillTriangle(flx + 19, fly + fH, flx + 24, fly + fH, flx + 21, fly + fH + 5, SSD1306_WHITE);

    oled.fillTriangle(frx + 3, fly + fH, frx + 7, fly + fH, frx + 5, fly + fH + 6, SSD1306_WHITE);
    oled.fillTriangle(frx + 10, fly + fH, frx + 16, fly + fH, frx + 13, fly + fH + 8, SSD1306_WHITE);
    oled.fillTriangle(frx + 19, fly + fH, frx + 24, fly + fH, frx + 21, fly + fH + 5, SSD1306_WHITE);

    const int snowCols[7] = { 8, 26, 46, 64, 82, 102, 120 };
    for (int i = 0; i < 7; i++) {
      int speedDiv = 28 + (i % 3) * 8;
      int sy = (millis() / speedDiv + i * 23) % 64;
      int sx = snowCols[i] + (int)(sin((millis() + i * 350) * 0.005f) * 3);

      if (i % 2 == 0) {
        oled.drawPixel(sx, sy, SSD1306_WHITE);
        oled.drawPixel(sx - 1, sy, SSD1306_WHITE);
        oled.drawPixel(sx + 1, sy, SSD1306_WHITE);
        oled.drawPixel(sx - 1, sy, SSD1306_WHITE);
        oled.drawPixel(sx + 1, sy, SSD1306_WHITE);
      } else {
        oled.drawPixel(sx, sy, SSD1306_WHITE);
      }
    }
    return;
  }

  if (currentEmotion == EMO_SAD) {
    int sadH = 22;
    int sadY = constrain(ly + 4, 0, SCREEN_HEIGHT - sadH - 12);

    oled.fillRoundRect(lx, sadY, EYE_W, sadH, 4, SSD1306_WHITE);
    oled.fillRoundRect(rx, sadY, EYE_W, sadH, 4, SSD1306_WHITE);

    oled.fillTriangle(lx - 1, sadY - 1, lx + EYE_W - 5, sadY - 1, lx - 1, sadY + 11, SSD1306_BLACK);
    oled.fillTriangle(rx + 5, sadY - 1, rx + EYE_W + 1, sadY - 1, rx + EYE_W + 1, sadY + 11, SSD1306_BLACK);

    uint32_t tearCycle = millis() % 2400;
    int tearStartY = sadY + sadH + 1;
    int maxDist = SCREEN_HEIGHT - tearStartY + 2;
    if (maxDist > 4) {
      int dropY = tearStartY + (int)((tearCycle / 2400.0f) * maxDist);
      if (dropY < 62) {
        drawTearDrop(rx + EYE_W - 7, dropY);
      }
    }
    return;
  }

  float blinkProgress = 0.0f;
  if (isBlinking && currentEmotion != EMO_IN_LOVE) {
    uint32_t elapsed = millis() - blinkStart;
    const uint32_t dur = 130;
    if (elapsed < dur) {
      blinkProgress = sin((elapsed / (float)dur) * PI);
    } else {
      isBlinking = false;
    }
  }

  int curH = max(2, (int)(EYE_H * (1.0f - blinkProgress)));
  int curY = ly + (EYE_H - curH) / 2;

  if (curH <= 3 && currentEmotion != EMO_IN_LOVE) {
    oled.fillRoundRect(lx, curY, EYE_W, 3, 1, SSD1306_WHITE);
    oled.fillRoundRect(rx, curY, EYE_W, 3, 1, SSD1306_WHITE);
    return;
  }

  if (currentEmotion == EMO_IN_LOVE) {
    int beat = (int)(sin(millis() * 0.012f) * 2.5f);
    int hw = EYE_W + beat;
    int hh = EYE_H + beat;
    int hlx = lx - beat / 2;
    int hrx = rx - beat / 2;
    int hly = ly - beat / 2;

    drawSolidHeartEye(hlx, hly, hw, hh);
    drawSolidHeartEye(hrx, hly, hw, hh);

    int floatY1 = (ly - ((millis() / 50) % 18));
    int floatY2 = (ly - (((millis() + 400) / 50) % 18));
    if (floatY1 >= 0) {
      oled.drawPixel(lx - 4, floatY1, SSD1306_WHITE);
      oled.drawPixel(lx - 2, floatY1, SSD1306_WHITE);
      oled.drawPixel(lx - 3, floatY1 + 1, SSD1306_WHITE);
    }
    if (floatY2 >= 0) {
      oled.drawPixel(rx + EYE_W + 3, floatY2, SSD1306_WHITE);
      oled.drawPixel(rx + EYE_W + 5, floatY2, SSD1306_WHITE);
      oled.drawPixel(rx + EYE_W + 4, floatY2 + 1, SSD1306_WHITE);
    }
    return;
  }

  int rH = curH;
  if (currentEmotion == EMO_CURIOUS) {
    rH = max(4, (int)(curH * 0.68f));
  }

  oled.fillRoundRect(lx, curY, EYE_W, curH, min(EYE_R, curH / 2), SSD1306_WHITE);
  oled.fillRoundRect(rx, curY + (curH - rH), EYE_W, rH, min(EYE_R, rH / 2), SSD1306_WHITE);

  if (currentEmotion == EMO_HAPPY) {
    oled.fillCircle(lx + EYE_W / 2, curY + curH + 8, EYE_W / 2 + 4, SSD1306_BLACK);
    oled.fillCircle(rx + EYE_W / 2, curY + curH + 8, EYE_W / 2 + 4, SSD1306_BLACK);
  } 
  else if (currentEmotion == EMO_ANGRY) {
    oled.fillTriangle(lx + 8, curY - 1, lx + EYE_W + 1, curY - 1, lx + EYE_W + 1, curY + 13, SSD1306_BLACK);
    oled.fillTriangle(rx - 1, curY - 1, rx + EYE_W - 8, curY - 1, rx - 1, curY + 13, SSD1306_BLACK);
  }
}

// ==========================================
//          DUYGU SEÇİM MENÜSÜ ÇİZİMİ
// ==========================================
void drawEmotionMenu() {
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(22, 2);
  oled.print("DUYGU SECIMI");
  oled.drawFastHLine(14, 11, 100, SSD1306_WHITE);

  const int VISIBLE_ITEMS = 4;
  int topIndex = 0;
  if (selectedEmotionMenuIndex >= VISIBLE_ITEMS) {
    topIndex = selectedEmotionMenuIndex - VISIBLE_ITEMS + 1;
  }

  for (int i = 0; i < VISIBLE_ITEMS && (topIndex + i) < EMOTION_MENU_COUNT; i++) {
    int idx = topIndex + i;
    int itemY = 15 + (i * 12);

    if (idx == selectedEmotionMenuIndex) {
      oled.fillRect(10, itemY - 1, 108, 11, SSD1306_WHITE);
      oled.setTextColor(SSD1306_BLACK);
    } else {
      oled.setTextColor(SSD1306_WHITE);
    }

    oled.setCursor(14, itemY + 1);
    if (idx < REGULAR_EMOTION_COUNT) {
      oled.print(emotionNames[idx]);
      oled.setCursor(94, itemY + 1);
      if (emotionEnabled[idx]) {
        oled.print("[X]");
      } else {
        oled.print("[ ]");
      }
    } else if (idx == 12) {
      oled.print("ACILIS EKRANI");
      oled.setCursor(98, itemY + 1);
      if (showBootScreen) {
        oled.print("[X]");
      } else {
        oled.print("[ ]");
      }
    } else {
      oled.print("< GERI");
    }
  }

  oled.setTextColor(SSD1306_WHITE);
  if (topIndex > 0) oled.setCursor(120, 14), oled.print("^");
  if (topIndex + VISIBLE_ITEMS < EMOTION_MENU_COUNT) oled.setCursor(120, 52), oled.print("v");
}
// ==========================================================
//   BİREBİR JAPON KOİ BALIK & DOĞAL GÖLET SİMÜLASYONU
//   - 2 Rastgele Nilüfer / Sıfır UI / 12 Boğumlu Organik Koi
// ==========================================================
const int FISH_SEG_COUNT = 12;

// Doğal V3 Gövde Profili (Geniş Göğüs, İnce Tül Kuyruk)
const float fishRadii[FISH_SEG_COUNT] = { 
  2.0f, // 0: Burun ucu
  3.2f, // 1: Kafa & Göz hizası
  4.4f, // 2: Solungaç
  5.2f, // 3: Göğüs & Yüzgeç kökü (En geniş yer)
  5.0f, // 4: Ön gövde
  4.5f, // 5: Sırt ortası
  3.9f, // 6: Karın bölgesi
  3.2f, // 7: Karın yüzgeci kökü
  2.5f, // 8: Arka gövde
  1.9f, // 9: Kuyruk başlangıcı
  1.3f, // 10: İnce kuyruk sapı
  0.8f  // 11: Kuyruk ucu
};

struct Fish {
  float x, y;            // Kafa koordinatları
  float angle;          // Kafa yönü
  float targetAngle;    // Hedef açı
  float speed;          // Anlık hız
  float targetSpeed;    // Ulaşmak istediği hız
  float swimPhase;      // Yüzme omurga fazı
  uint32_t nextDecision;// Karar zamanlayıcısı

  float segX[FISH_SEG_COUNT];
  float segY[FISH_SEG_COUNT];
  float segAngle[FISH_SEG_COUNT];
};

const int FISH_COUNT = 2; // Gölette yüzen 2 adet Koi (İsteğe göre 3 yapılabilir)
Fish fishes[FISH_COUNT];

// --- 2 ADET NİLÜFER YAPRAĞI ---
struct LilyPad {
  float baseX, baseY;
  float x, y;
  float vx, vy;
  int r;
  float slitAngle;
};

const int LILY_COUNT = 2;
LilyPad lilies[LILY_COUNT];

struct WaterRipple {
  float x, y;
  float r;
  float maxR;
  bool active;
};

#define MAX_RIPPLES 5
WaterRipple ripples[MAX_RIPPLES];

struct FishFood {
  float x, y;
  bool active;
};
FishFood pondFood = { 0, 0, false };
float lastFoodX = 64.0f, lastFoodY = 32.0f;

float fishHunger = 80.0f;
uint32_t lastHungerDrop = 0;

void triggerWaterRipple(float x, float y, float maxR = 15.0f) {
  for (int i = 0; i < MAX_RIPPLES; i++) {
    if (!ripples[i].active) {
      ripples[i].x = x;
      ripples[i].y = y;
      ripples[i].r = 1.0f;
      ripples[i].maxR = maxR;
      ripples[i].active = true;
      break;
    }
  }

  for (int i = 0; i < LILY_COUNT; i++) {
    float dx = lilies[i].x - x;
    float dy = lilies[i].y - y;
    float dist = sqrt(dx * dx + dy * dy);
    if (dist < maxR + 9.0f && dist > 1.0f) {
      lilies[i].vx += (dx / dist) * 0.35f;
      lilies[i].vy += (dy / dist) * 0.35f;
    }
  }
}

// Gölet ve Varlıkların Başlatılması
void initFishPond() {
  // 1. Nilüferleri Her Açılışta Göletin Farklı Yerlerine Rastgele Dağıt
  for (int i = 0; i < LILY_COUNT; i++) {
    if (i == 0) {
      // 1. Nilüfer sol/orta bölgede
      lilies[i].baseX = random(18, 55);
      lilies[i].baseY = random(16, 50);
    } else {
      // 2. Nilüfer sağ/orta bölgede (üst üste binmelerini engeller)
      lilies[i].baseX = random(72, 110);
      lilies[i].baseY = random(16, 50);
    }
    lilies[i].x = lilies[i].baseX;
    lilies[i].y = lilies[i].baseY;
    lilies[i].vx = 0.0f;
    lilies[i].vy = 0.0f;
    lilies[i].r = random(6, 9); // Doğal boyut çeşitliliği (6-8px)
    lilies[i].slitAngle = (random(0, 628) / 100.0f); // Rastgele yarık açısı
  }

  // 2. Balıkları Başlat
  for (int i = 0; i < FISH_COUNT; i++) {
    if (i == 0) {
      fishes[i].x = 24.0f;  fishes[i].y = 22.0f; fishes[i].angle = 0.3f;
    } else if (i == 1) {
      fishes[i].x = 104.0f; fishes[i].y = 46.0f; fishes[i].angle = 3.3f;
    } else {
      fishes[i].x = 64.0f;  fishes[i].y = 30.0f; fishes[i].angle = 1.8f;
    }

    fishes[i].targetAngle = fishes[i].angle;
    fishes[i].speed = 0.20f + (i * 0.02f);
    fishes[i].targetSpeed = fishes[i].speed;
    fishes[i].swimPhase = random(0, 628) / 100.0f;
    fishes[i].nextDecision = millis() + random(3000, 7000);

    const float segDist = 2.4f;
    for (int s = 0; s < FISH_SEG_COUNT; s++) {
      fishes[i].segAngle[s] = fishes[i].angle;
      fishes[i].segX[s] = fishes[i].x - cos(fishes[i].angle) * (s * segDist);
      fishes[i].segY[s] = fishes[i].y - sin(fishes[i].angle) * (s * segDist);
    }
  }

  for (int i = 0; i < MAX_RIPPLES; i++) ripples[i].active = false;
  pondFood.active = false;
  fishFeedRequested = false;
}

// Yemlerin Sürekli Farklı ve Uzak Bölgelere Düşmesi
void feedFishInPond() {
  float newX, newY;
  int tries = 0;
  do {
    newX = random(18, 110);
    newY = random(12, 52);
    tries++;
  } while (tries < 16 && sqrt(sq(newX - lastFoodX) + sq(newY - lastFoodY)) < 45.0f);

  lastFoodX = newX;
  lastFoodY = newY;
  pondFood.x = newX;
  pondFood.y = newY;
  pondFood.active = true;
  triggerWaterRipple(pondFood.x, pondFood.y, 16.0f);
}

// Pullu, Kavisli Burunlu & Zarif Yüzgeçli Koi Çizimi
void drawFish(int idx) {
  Fish& f = fishes[idx];

  float Lx[FISH_SEG_COUNT];
  float Ly[FISH_SEG_COUNT];
  float Rx[FISH_SEG_COUNT];
  float Ry[FISH_SEG_COUNT];

  for (int s = 0; s < FISH_SEG_COUNT; s++) {
    float a = f.segAngle[s];
    float nx = -sin(a);
    float ny = cos(a);
    float r = fishRadii[s];

    Lx[s] = f.segX[s] + nx * r;
    Ly[s] = f.segY[s] + ny * r;
    Rx[s] = f.segX[s] - nx * r;
    Ry[s] = f.segY[s] - ny * r;
  }

  // 1. 12 Boğumlu Dış Gövde Konturları
  for (int s = 0; s < FISH_SEG_COUNT - 1; s++) {
    oled.drawLine((int)round(Lx[s]), (int)round(Ly[s]), (int)round(Lx[s + 1]), (int)round(Ly[s + 1]), SSD1306_WHITE);
    oled.drawLine((int)round(Rx[s]), (int)round(Ry[s]), (int)round(Rx[s + 1]), (int)round(Ry[s + 1]), SSD1306_WHITE);
  }

  // 2. Kavisli Doğal Burun (Oval Kubbe Formu)
  float fwdX = cos(f.segAngle[0]);
  float fwdY = sin(f.segAngle[0]);
  float nL_X = Lx[0] + fwdX * 1.6f;
  float nL_Y = Ly[0] + fwdY * 1.6f;
  float tipNoseX = f.segX[0] + fwdX * 2.6f;
  float tipNoseY = f.segY[0] + fwdY * 2.6f;
  float nR_X = Rx[0] + fwdX * 1.6f;
  float nR_Y = Ry[0] + fwdY * 1.6f;

  oled.drawLine((int)round(Lx[0]), (int)round(Ly[0]), (int)round(nL_X), (int)round(nL_Y), SSD1306_WHITE);
  oled.drawLine((int)round(nL_X), (int)round(nL_Y), (int)round(tipNoseX), (int)round(tipNoseY), SSD1306_WHITE);
  oled.drawLine((int)round(tipNoseX), (int)round(tipNoseY), (int)round(nR_X), (int)round(nR_Y), SSD1306_WHITE);
  oled.drawLine((int)round(nR_X), (int)round(nR_Y), (int)round(Rx[0]), (int)round(Ry[0]), SSD1306_WHITE);

  // Gözler (Boğum 1)
  float eyeNx = -sin(f.segAngle[1]) * 1.9f;
  float eyeNy = cos(f.segAngle[1]) * 1.9f;
  oled.drawPixel((int)round(f.segX[1] + eyeNx), (int)round(f.segY[1] + eyeNy), SSD1306_WHITE);
  oled.drawPixel((int)round(f.segX[1] - eyeNx), (int)round(f.segY[1] - eyeNy), SSD1306_WHITE);

  // 3. Sırt Omurga Hattı
  for (int s = 1; s < FISH_SEG_COUNT - 2; s++) {
    oled.drawLine((int)round(f.segX[s]), (int)round(f.segY[s]), (int)round(f.segX[s + 1]), (int)round(f.segY[s + 1]), SSD1306_WHITE);
  }

  // 4. Doğal Balıksırtı Pulları (Matsuba Scales - Boğum 2 - 6)
  for (int s = 2; s <= 6; s++) {
    float a = f.segAngle[s];
    float nx = -sin(a);
    float ny = cos(a);
    float bx = -cos(a);
    float by = -sin(a);

    float scaleDist = fishRadii[s] * 0.48f;

    // Sol Pul
    float sLx = f.segX[s] + nx * scaleDist;
    float sLy = f.segY[s] + ny * scaleDist;
    oled.drawPixel((int)round(sLx), (int)round(sLy), SSD1306_WHITE);
    oled.drawPixel((int)round(sLx + bx * 1.1f + nx * 0.4f), (int)round(sLy + by * 1.1f + ny * 0.4f), SSD1306_WHITE);

    // Sağ Pul
    float sRx = f.segX[s] - nx * scaleDist;
    float sRy = f.segY[s] - ny * scaleDist;
    oled.drawPixel((int)round(sRx), (int)round(sRy), SSD1306_WHITE);
    oled.drawPixel((int)round(sRx + bx * 1.1f - nx * 0.4f), (int)round(sRy + by * 1.1f - ny * 0.4f), SSD1306_WHITE);

    // Boğum 3 ve 4 ek pul
    if (s == 3 || s == 4) {
      oled.drawPixel((int)round(f.segX[s] + nx * 1.3f + bx * 0.8f), (int)round(f.segY[s] + ny * 1.3f + by * 0.8f), SSD1306_WHITE);
      oled.drawPixel((int)round(f.segX[s] - nx * 1.3f + bx * 0.8f), (int)round(f.segY[s] - ny * 1.3f + by * 0.8f), SSD1306_WHITE);
    }
  }

  // 5. Küçültülmüş & Hıza Göre Kapanan Göğüs Yüzgeçleri (Pectoral Fins)
  float speedRatio = constrain((f.speed - 0.20f) / 0.16f, 0.0f, 1.0f);
  float finSpread = 2.05f + speedRatio * 0.72f; 
  float finWave = sin(f.swimPhase) * (0.18f * (1.0f - speedRatio * 0.70f));
  float finLen = 5.4f - speedRatio * 1.3f;

  float finA_L = f.segAngle[3] + finSpread + finWave;
  float finA_R = f.segAngle[3] - finSpread - finWave;
  float tipLx = Lx[3] + cos(finA_L) * finLen;
  float tipLy = Ly[3] + sin(finA_L) * finLen;
  float tipRx = Rx[3] + cos(finA_R) * finLen;
  float tipRy = Ry[3] + sin(finA_R) * finLen;

  oled.drawLine((int)round(Lx[3]), (int)round(Ly[3]), (int)round(tipLx), (int)round(tipLy), SSD1306_WHITE);
  oled.drawLine((int)round(tipLx), (int)round(tipLy), (int)round(Lx[4]), (int)round(Ly[4]), SSD1306_WHITE);
  oled.drawLine((int)round(Rx[3]), (int)round(Ry[3]), (int)round(tipRx), (int)round(tipRy), SSD1306_WHITE);
  oled.drawLine((int)round(tipRx), (int)round(tipRy), (int)round(Rx[4]), (int)round(Ry[4]), SSD1306_WHITE);

  // 6. Küçültülmüş Karın Yüzgeçleri (Pelvic Fins - Boğum 7)
  float pSpread = 2.30f + speedRatio * 0.55f;
  float pLen = 2.9f - speedRatio * 0.8f;
  float pTipLx = Lx[7] + cos(f.segAngle[7] + pSpread) * pLen;
  float pTipLy = Ly[7] + sin(f.segAngle[7] + pSpread) * pLen;
  float pTipRx = Rx[7] + cos(f.segAngle[7] - pSpread) * pLen;
  float pTipRy = Ry[7] + sin(f.segAngle[7] - pSpread) * pLen;

  oled.drawLine((int)round(Lx[7]), (int)round(Ly[7]), (int)round(pTipLx), (int)round(pTipLy), SSD1306_WHITE);
  oled.drawLine((int)round(pTipLx), (int)round(pTipLy), (int)round(Lx[8]), (int)round(Ly[8]), SSD1306_WHITE);
  oled.drawLine((int)round(Rx[7]), (int)round(Ry[7]), (int)round(pTipRx), (int)round(pTipRy), SSD1306_WHITE);
  oled.drawLine((int)round(pTipRx), (int)round(pTipRy), (int)round(Rx[8]), (int)round(Ry[8]), SSD1306_WHITE);

  // 7. Zarif Çatal Kuyruk (Caudal Fin - Boğum 11)
  int tailIdx = FISH_SEG_COUNT - 1;
  float tailA = f.segAngle[tailIdx];
  float tBaseX = f.segX[tailIdx];
  float tBaseY = f.segY[tailIdx];

  float tL_X = tBaseX - cos(tailA - 0.50f) * 7.5f;
  float tL_Y = tBaseY - sin(tailA - 0.50f) * 7.5f;
  float tR_X = tBaseX - cos(tailA + 0.50f) * 7.5f;
  float tR_Y = tBaseY - sin(tailA + 0.50f) * 7.5f;
  float tCenter_X = tBaseX - cos(tailA) * 4.2f;
  float tCenter_Y = tBaseY - sin(tailA) * 4.2f;

  oled.drawLine((int)round(Lx[tailIdx]), (int)round(Ly[tailIdx]), (int)round(tL_X), (int)round(tL_Y), SSD1306_WHITE);
  oled.drawLine((int)round(tL_X), (int)round(tL_Y), (int)round(tCenter_X), (int)round(tCenter_Y), SSD1306_WHITE);
  oled.drawLine((int)round(tCenter_X), (int)round(tCenter_Y), (int)round(tR_X), (int)round(tR_Y), SSD1306_WHITE);
  oled.drawLine((int)round(tR_X), (int)round(tR_Y), (int)round(Rx[tailIdx]), (int)round(Ry[tailIdx]), SSD1306_WHITE);
}

// Gölet Döngüsü ve Fizik Güncellemesi
void updateFishPond() {
  uint32_t now = millis();

  // Arka Plan Açlık Takibi (Ekranda bar çizilmez, minimal ve temizdir)
  if (now - lastHungerDrop > 2800) {
    lastHungerDrop = now;
    if (fishHunger > 0) fishHunger -= 0.5f;
  }

  if (fishFeedRequested) {
    fishFeedRequested = false;
    feedFishInPond();
  }

  // Su Dalgaları
  for (int i = 0; i < MAX_RIPPLES; i++) {
    if (ripples[i].active) {
      ripples[i].r += 0.38f;
      int rx = (int)ripples[i].x;
      int ry = (int)ripples[i].y;
      int rrad = (int)ripples[i].r;

      if (rrad > 1) {
        oled.drawCircle(rx, ry, rrad, SSD1306_WHITE);
      }

      if (ripples[i].r >= ripples[i].maxR) {
        ripples[i].active = false;
      }
    }
  }

  // Balık Yemi
  if (pondFood.active) {
    int fx = (int)pondFood.x;
    int fy = (int)pondFood.y;
    oled.fillCircle(fx, fy, 1, SSD1306_WHITE);
    oled.drawCircle(fx, fy, 3, SSD1306_WHITE);
  }

  // 2 Adet Nilüfer Yaprağının Süzülmesi & Çizimi
  for (int i = 0; i < LILY_COUNT; i++) {
    lilies[i].vx += (lilies[i].baseX - lilies[i].x) * 0.035f;
    lilies[i].vy += (lilies[i].baseY - lilies[i].y) * 0.035f;
    lilies[i].vx *= 0.88f;
    lilies[i].vy *= 0.88f;

    float gentleDrift = sin((now + i * 500) * 0.0016f) * 0.06f;
    lilies[i].x += lilies[i].vx + gentleDrift;
    lilies[i].y += lilies[i].vy;

    int lx = (int)round(lilies[i].x);
    int ly = (int)round(lilies[i].y);
    int r  = lilies[i].r;

    oled.fillCircle(lx, ly, r, SSD1306_WHITE);

    int slitTipX1 = lx + (int)(cos(lilies[i].slitAngle) * (r + 2));
    int slitTipY1 = ly + (int)(sin(lilies[i].slitAngle) * (r + 2));
    int slitTipX2 = lx + (int)(cos(lilies[i].slitAngle + 0.45f) * (r + 2));
    int slitTipY2 = ly + (int)(sin(lilies[i].slitAngle + 0.45f) * (r + 2));
    oled.fillTriangle(lx, ly, slitTipX1, slitTipY1, slitTipX2, slitTipY2, SSD1306_BLACK);
  }

  // Balıkların Kinematiği, Yüzüşü ve Etkileşimi
  for (int i = 0; i < FISH_COUNT; i++) {
    Fish& f = fishes[i];

    // Rota Belirleme: Yeme Yüzerken de Doğal Kavis Çizme
    if (pondFood.active) {
      float dx = pondFood.x - f.x;
      float dy = pondFood.y - f.y;
      float organicWander = sin(f.swimPhase * 0.55f) * 0.09f;
      f.targetAngle = atan2(dy, dx) + organicWander;
      f.targetSpeed = 0.33f;
    } else {
      if (now > f.nextDecision) {
        f.nextDecision = now + random(3000, 7000);
        f.targetAngle += random(-65, 66) * 0.01745f;
        f.targetSpeed = 0.19f + random(0, 10) * 0.010f;
      }
      f.targetAngle += sin(now * 0.0012f + i * 2.5f) * 0.005f;
    }

    // Balıkların Birbirini Algılayıp Sakınması (Separation)
    for (int j = 0; j < FISH_COUNT; j++) {
      if (i == j) continue;
      float fdx = f.x - fishes[j].x;
      float fdy = f.y - fishes[j].y;
      float distFish = sqrt(fdx * fdx + fdy * fdy);

      if (distFish < 18.0f && distFish > 0.1f) {
        float avoidAngle = atan2(fdy, fdx);
        float avoidDiff = avoidAngle - f.angle;
        while (avoidDiff < -PI) avoidDiff += TWO_PI;
        while (avoidDiff > PI)  avoidDiff -= TWO_PI;
        f.targetAngle += avoidDiff * 0.12f;
      }
    }

    // Daraltılmış Ekran Sınırları (Hafifçe çıkıp hemen gölete dönerler)
    if (f.x < -8.0f)  f.targetAngle = 0.0f;
    if (f.x > 136.0f) f.targetAngle = PI;
    if (f.y < -6.0f)  f.targetAngle = HALF_PI;
    if (f.y > 70.0f)  f.targetAngle = -HALF_PI;

    // Asil ve Geniş Kavisle Dönüş (Kuyruğa çarpmayı engeller)
    float diff = f.targetAngle - f.angle;
    while (diff < -PI) diff += TWO_PI;
    while (diff > PI)  diff -= TWO_PI;

    float maxTurn = pondFood.active ? 0.026f : 0.022f;
    diff = constrain(diff, -maxTurn, maxTurn);
    f.angle += diff;

    float turnDrag = 1.0f - (fabs(diff) / maxTurn) * 0.28f;
    f.speed += (f.targetSpeed * turnDrag - f.speed) * 0.045f;

    // 1. Kafa İlerlemesi & Canlı Kafa Salınımı
    f.swimPhase += f.speed * 0.42f + 0.020f;
    float headWiggle = sin(f.swimPhase) * (0.11f + (f.speed > 0.26f ? 0.04f : 0.0f));
    float moveA = f.angle + headWiggle;

    f.x += cos(moveA) * f.speed;
    f.y += sin(moveA) * f.speed;

    f.segX[0] = f.x;
    f.segY[0] = f.y;
    f.segAngle[0] = moveA;

    // 2. 12 Boğumlu Ters Kinematik Omurga + Eklem Bükülme Limiti
    const float segDist = 2.4f;
    const float maxJointAngle = 0.20f; // Boğum başına maks ~11.5 derece bükülme limiti

    for (int s = 1; s < FISH_SEG_COUNT; s++) {
      float dx = f.segX[s - 1] - f.segX[s];
      float dy = f.segY[s - 1] - f.segY[s];
      float d = sqrt(dx * dx + dy * dy);
      if (d > 0.0001f) {
        float a = atan2(dy, dx);

        // Omurganın kendi üzerine aşırı katlanmasını engelleyen kilit:
        float relAngle = a - f.segAngle[s - 1];
        while (relAngle < -PI) relAngle += TWO_PI;
        while (relAngle > PI)  relAngle -= TWO_PI;
        relAngle = constrain(relAngle, -maxJointAngle, maxJointAngle);
        a = f.segAngle[s - 1] + relAngle;

        f.segAngle[s] = a;
        f.segX[s] = f.segX[s - 1] - cos(a) * segDist;
        f.segY[s] = f.segY[s - 1] - sin(a) * segDist;
      }
    }

    // Yeme Ulaşma & Beslenme
    if (pondFood.active) {
      float distToFood = sqrt(sq(pondFood.x - f.x) + sq(pondFood.y - f.y));
      if (distToFood < 5.5f) {
        pondFood.active = false;
        triggerWaterRipple(f.x, f.y, 15.0f);
        fishHunger = min(100.0f, fishHunger + 20.0f);
        f.nextDecision = now + 1800;
        f.targetAngle += (random(0, 2) == 0 ? 1 : -1) * 1.5f;
      }
    }

    // Nilüfer Yaprağı İtme & Dalgalanma Etkileşimi
    for (int l = 0; l < LILY_COUNT; l++) {
      float dx = lilies[l].x - f.x;
      float dy = lilies[l].y - f.y;
      float dist = sqrt(dx * dx + dy * dy);
      if (dist < lilies[l].r + 6.0f && dist > 0.5f) {
        lilies[l].vx += (dx / dist) * 0.16f;
        lilies[l].vy += (dy / dist) * 0.16f;
        if (random(0, 45) == 0) triggerWaterRipple(f.x, f.y, 8.0f);
      }
    }

    drawFish(i);
  }
}
// ==========================================
//          KAMERA MODU ÇİZİMİ
// ==========================================
void drawCameraPage() {
  uint32_t now = millis();
  bool isFlashing = (cameraShooting && (now - shootStartTime < 250));
  if (cameraShooting && (now - shootStartTime >= 250)) {
    cameraShooting = false;
  }

  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(6, 2);
  oled.print("KAMERA");

  if (bleConnected) {
    oled.setCursor(80, 2);
    oled.print("BAGLI");
  } else {
    oled.setCursor(64, 2);
    oled.print("BAGLANTI..");
  }
  oled.drawFastHLine(6, 11, 116, SSD1306_WHITE);

  int eyeYPos = 17;
  if (isFlashing) {
    oled.drawLine(14, eyeYPos + 12, 34, eyeYPos + 12, SSD1306_WHITE);
    oled.drawLine(16, eyeYPos + 13, 32, eyeYPos + 13, SSD1306_WHITE);
    oled.fillRoundRect(42, eyeYPos + 2, 22, 22, 5, SSD1306_WHITE);
  } else {
    oled.fillRoundRect(14, eyeYPos, 22, 25, 5, SSD1306_WHITE);
    oled.fillRoundRect(42, eyeYPos, 22, 25, 5, SSD1306_WHITE);
  }

  oled.fillRoundRect(76, 26, 44, 26, 4, SSD1306_WHITE);
  oled.fillRoundRect(78, 28, 40, 22, 2, SSD1306_BLACK);

  oled.drawCircle(98, 39, 8, SSD1306_WHITE);
  oled.fillCircle(98, 39, 4, SSD1306_WHITE);
  oled.drawPixel(97, 38, SSD1306_BLACK);

  oled.fillRect(82, 23, 7, 3, SSD1306_WHITE);
  oled.fillRect(107, 29, 8, 5, SSD1306_WHITE);

  oled.fillRoundRect(72, 33, 6, 12, 2, SSD1306_WHITE);
  oled.fillRoundRect(118, 33, 6, 12, 2, SSD1306_WHITE);
  oled.drawFastHLine(72, 37, 5, SSD1306_BLACK);
  oled.drawFastHLine(119, 37, 5, SSD1306_BLACK);

  if (isFlashing) {
    oled.drawLine(111, 22, 111, 16, SSD1306_WHITE);
    oled.drawLine(118, 25, 124, 19, SSD1306_WHITE);
    oled.drawLine(121, 31, 127, 31, SSD1306_WHITE);
    oled.setCursor(20, 54);
    oled.print("[* CEKILDI! *]");
  } else {
    if ((now / 400) % 2 == 0) {
      oled.setCursor(18, 54);
      oled.print("BAS: FOTO CEK");
    }
  }
}

// ==========================================
//      REELS / SHORTS / TIKTOK KAYDIRICI
// ==========================================
void drawReelsPage() {
  uint32_t now = millis();
  bool isSwiping = (reelsScrolling && (now - reelsScrollStartTime < 350));
  if (reelsScrolling && (now - reelsScrollStartTime >= 350)) {
    reelsScrolling = false;
  }

  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(6, 2);
  oled.print("REELS KAYDIR");

  if (bleConnected) {
    oled.setCursor(84, 2);
    oled.print("BAGLI");
  } else {
    oled.setCursor(64, 2);
    oled.print("BAGLANTI..");
  }
  oled.drawFastHLine(6, 11, 116, SSD1306_WHITE);

  int eyeY = isSwiping ? 22 : 18;
  int eyeH = isSwiping ? 18 : 24;

  oled.drawRoundRect(8, eyeY, 24, eyeH, 5, SSD1306_WHITE);
  oled.drawRoundRect(38, eyeY, 24, eyeH, 5, SSD1306_WHITE);

  int pupilX_L = 20;
  int pupilX_R = 50;
  int pupilY = isSwiping ? (eyeY + 7) : (eyeY + 4);

  oled.fillRoundRect(pupilX_L, pupilY, 10, eyeH - 8, 3, SSD1306_WHITE);
  oled.fillRoundRect(pupilX_R, pupilY, 10, eyeH - 8, 3, SSD1306_WHITE);

  oled.drawRoundRect(82, 14, 34, 40, 4, SSD1306_WHITE);
  oled.drawFastHLine(92, 16, 14, SSD1306_WHITE);
  oled.drawRect(85, 19, 28, 31, SSD1306_WHITE);

  if (isSwiping) {
    oled.fillTriangle(98, 25, 93, 33, 103, 33, SSD1306_WHITE);
    oled.drawFastVLine(98, 33, 8, SSD1306_WHITE);
    oled.drawFastVLine(89, 23, 16, SSD1306_WHITE);
    oled.drawFastVLine(107, 23, 16, SSD1306_WHITE);
  } else {
    oled.fillTriangle(96, 30, 96, 38, 103, 34, SSD1306_WHITE);
    oled.drawPixel(108, 24, SSD1306_WHITE);
    oled.drawPixel(110, 24, SSD1306_WHITE);
    oled.drawPixel(109, 25, SSD1306_WHITE);
  }

  if (isSwiping) {
    oled.setCursor(12, 56);
    oled.print("[>> KAYDIRILDI! <<]");
  } else {
    if ((now / 400) % 2 == 0) {
      oled.setCursor(8, 56);
      oled.print("BAS: SONRAKI VIDEO");
    }
  }
}

// ==========================================
//               KRONOMETRE MODU
// ==========================================
enum StopwatchState { SW_STOPPED, SW_RUNNING, SW_PAUSED };
StopwatchState swState = SW_STOPPED;
uint32_t swStartMillis = 0;
uint32_t swElapsedMillis = 0;

void drawStopwatchPage() {
  uint32_t totalMs = swElapsedMillis;
  if (swState == SW_RUNNING) {
    totalMs += (millis() - swStartMillis);
  }

  uint32_t totalSec = totalMs / 1000;
  uint32_t minutes = (totalSec / 60) % 100;
  uint32_t seconds = totalSec % 60;
  uint32_t centis = (totalMs % 1000) / 10;

  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(30, 2);
  oled.print("KRONOMETRE");
  oled.drawFastHLine(14, 12, 100, SSD1306_WHITE);

  char timeBuf[12];
  snprintf(timeBuf, sizeof(timeBuf), "%02u:%02u", minutes, seconds);
  oled.setTextSize(2);
  oled.setCursor(16, 22);
  oled.print(timeBuf);

  char centiBuf[6];
  snprintf(centiBuf, sizeof(centiBuf), ".%02u", centis);
  oled.setTextSize(1);
  oled.setCursor(80, 28);
  oled.print(centiBuf);

  oled.drawRoundRect(10, 44, 108, 16, 3, SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setCursor(16, 48);

  if (swState == SW_STOPPED) {
    oled.print("BAS: BASLAT");
  } else if (swState == SW_RUNNING) {
    oled.print("BAS: DURDUR");
  } else {
    oled.print("BAS: SIFIRLA");
  }
}

// ==========================================
//          EKRAN FENERİ MODU
// ==========================================
void drawFlashlightPage() {
  oled.fillRect(0, 0, 128, 64, SSD1306_WHITE);
}

// ==========================================
//             DINO OYUNU
// ==========================================
static const unsigned char PROGMEM dino_run1[] = {
  0x00, 0x3E, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x2F, 0x00, 0x00, 0x3F, 0x00,
  0x00, 0x38, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x78, 0x00, 0x80, 0x7C, 0x00,
  0xC0, 0xFF, 0x00, 0xE1, 0xFF, 0x80, 0x7F, 0xFE, 0x00, 0x3F, 0xFC, 0x00,
  0x1F, 0xF8, 0x00, 0x0F, 0xE0, 0x00, 0x07, 0x60, 0x00, 0x06, 0x20, 0x00
};

static const unsigned char PROGMEM dino_run2[] = {
  0x00, 0x3E, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x2F, 0x00, 0x00, 0x3F, 0x00,
  0x00, 0x38, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x78, 0x00, 0x80, 0x7C, 0x00,
  0xC0, 0xFF, 0x00, 0xE1, 0xFF, 0x80, 0x7F, 0xFE, 0x00, 0x3F, 0xFC, 0x00,
  0x1F, 0xF8, 0x00, 0x0F, 0xE0, 0x00, 0x06, 0xE0, 0x00, 0x02, 0x60, 0x00
};

static const unsigned char PROGMEM dino_jump[] = {
  0x00, 0x3E, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x2F, 0x00, 0x00, 0x3F, 0x00,
  0x00, 0x38, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x78, 0x00, 0x80, 0x7C, 0x00,
  0xC0, 0xFF, 0x00, 0xE1, 0xFF, 0x80, 0x7F, 0xFE, 0x00, 0x3F, 0xFC, 0x00,
  0x1F, 0xF8, 0x00, 0x0F, 0xE0, 0x00, 0x06, 0x60, 0x00, 0x06, 0x60, 0x00
};

static const unsigned char PROGMEM cloud_bmp[] = {
  0x07, 0x00, 0x1F, 0x80, 0x3F, 0xC0, 0x7F, 0xE0, 0x7F, 0xE0, 0x3F, 0xC0
};

static const unsigned char PROGMEM cactus_bmp[] = {
  0x18, 0x18, 0x5A, 0x5A, 0x5A, 0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18
};

enum DinoState { DINO_PLAYING, DINO_KO, DINO_GAME_OVER };
DinoState dinoGameState = DINO_PLAYING;

const int DINO_GROUND_Y_LINE = 56;
const int DINO_POS_X = 14;
const float DINO_ON_GROUND_Y = 40.0;

float dinoCurrentY = DINO_ON_GROUND_Y;
float dinoVelocity = 0.0;
const float DINO_GRAVITY = 0.58;
const float DINO_JUMP_FORCE = -5.6;

float cactusX = 130.0;
const int CACTUS_POS_Y = 42;
float dinoGameSpeed = 3.2;

float cloud1X = 40.0, cloud1Y = 8.0;
float cloud2X = 110.0, cloud2Y = 16.0;

int dinoScore = 0;
int dinoHighScore = 0;
uint32_t dinoGameOverTime = 0;
int dinoGroundScroll = 0;

void resetDinoGame() {
  dinoCurrentY = DINO_ON_GROUND_Y;
  dinoVelocity = 0;
  cactusX = 130 + random(0, 30);
  dinoGameSpeed = 3.2;
  dinoScore = 0;
  dinoGameState = DINO_PLAYING;
  dinoJumpRequested = false;
  cloud1X = 40; cloud2X = 110;
}

void updateDinoGame() {
  if (dinoGameState == DINO_PLAYING) {
    if (dinoJumpRequested && dinoCurrentY >= DINO_ON_GROUND_Y - 0.5) {
      dinoVelocity = DINO_JUMP_FORCE;
    }
    dinoJumpRequested = false;

    dinoVelocity += DINO_GRAVITY;
    dinoCurrentY += dinoVelocity;
    if (dinoCurrentY >= DINO_ON_GROUND_Y) {
      dinoCurrentY = DINO_ON_GROUND_Y;
      dinoVelocity = 0;
    }

    cactusX -= dinoGameSpeed;
    if (cactusX < -10) {
      cactusX = 130 + random(0, 45);
      dinoScore++;
      if (dinoScore > dinoHighScore) {
        dinoHighScore = dinoScore;
        prefs.putInt("dino_hi", dinoHighScore);
      }
      if (dinoGameSpeed < 7.0) dinoGameSpeed += 0.08;
    }

    cloud1X -= 0.5f;
    if (cloud1X < -16) { cloud1X = 130 + random(0, 20); cloud1Y = random(5, 14); }
    cloud2X -= 0.4f;
    if (cloud2X < -16) { cloud2X = 130 + random(20, 50); cloud2Y = random(12, 22); }

    bool hitX = (DINO_POS_X + 15 > cactusX + 1) && (DINO_POS_X + 4 < cactusX + 7);
    bool hitY = (dinoCurrentY + 16 > CACTUS_POS_Y + 2);

    if (hitX && hitY) {
      dinoGameState = DINO_KO;
      dinoGameOverTime = millis();
    }

    oled.drawBitmap((int)cloud1X, (int)cloud1Y, cloud_bmp, 14, 6, SSD1306_WHITE);
    oled.drawBitmap((int)cloud2X, (int)cloud2Y, cloud_bmp, 14, 6, SSD1306_WHITE);

    oled.drawLine(0, DINO_GROUND_Y_LINE, 127, DINO_GROUND_Y_LINE, SSD1306_WHITE);
    dinoGroundScroll = (dinoGroundScroll + (int)dinoGameSpeed) % 24;
    for (int i = -dinoGroundScroll; i < 128; i += 24) {
      if (i >= 0 && i < 125) oled.drawPixel(i, DINO_GROUND_Y_LINE + 3, SSD1306_WHITE);
      if (i + 10 >= 0 && i + 10 < 125) oled.drawPixel(i + 10, DINO_GROUND_Y_LINE + 5, SSD1306_WHITE);
    }

    if (dinoCurrentY < DINO_ON_GROUND_Y - 0.5) {
      oled.drawBitmap(DINO_POS_X, (int)dinoCurrentY, dino_jump, 18, 16, SSD1306_WHITE);
    } else {
      if ((millis() / 90) % 2 == 0) {
        oled.drawBitmap(DINO_POS_X, (int)dinoCurrentY, dino_run1, 18, 16, SSD1306_WHITE);
      } else {
        oled.drawBitmap(DINO_POS_X, (int)dinoCurrentY, dino_run2, 18, 16, SSD1306_WHITE);
      }
    }

    oled.drawBitmap((int)cactusX, CACTUS_POS_Y, cactus_bmp, 8, 14, SSD1306_WHITE);

    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(75, 4);
    oled.print("HI ");
    if (dinoHighScore < 10) oled.print("0");
    oled.print(dinoHighScore);
    oled.setCursor(110, 4);
    oled.print(dinoScore);

  } else if (dinoGameState == DINO_KO) {
    uint32_t elapsed = millis() - dinoGameOverTime;
    drawDizzyKOAnimation(elapsed);
    if (elapsed > 1300) {
      dinoGameState = DINO_GAME_OVER;
    }
  } else {
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(35, 14);
    oled.print("OYUN BITTI");
    oled.setCursor(42, 28);
    oled.print("SKOR: ");
    oled.print(dinoScore);

    if ((millis() / 400) % 2 == 0) {
      oled.setCursor(28, 44);
      oled.print("ZIPLA: DEVAM");
    }

    if (dinoJumpRequested && (millis() - dinoGameOverTime > 300)) {
      resetDinoGame();
    }
    dinoJumpRequested = false;
  }
}

// ==========================================
//               FLAPPY BIRD
// ==========================================
static const unsigned char PROGMEM flappy_bird_bmp[] = {
  0x1E, 0x00, 0x7F, 0x00, 0x6B, 0x80, 0xFF, 0xC0, 
  0xCF, 0xC0, 0x7F, 0x80, 0x3F, 0x00, 0x0E, 0x00
};

enum FlappyState { FLAPPY_READY, FLAPPY_PLAYING, FLAPPY_KO, FLAPPY_GAME_OVER };
FlappyState flappyState = FLAPPY_READY;

const int FLAPPY_GROUND_Y = 58;
const int BIRD_X = 20;
float birdY = 24.0;
float birdVelocity = 0.0;
const float FLAPPY_GRAVITY = 0.22;
const float FLAPPY_FLAP_FORCE = -2.3;
const float MAX_FALL_SPEED = 2.4;

struct FlappyPipe {
  float x;
  int gapY;
  bool passed;
};

FlappyPipe pipes[2];
const int PIPE_GAP = 28;
float flappySpeed = 1.1;
int flappyScore = 0;
int flappyHighScore = 0;
uint32_t flappyGameOverTime = 0;

void resetFlappyGame() {
  birdY = 24.0;
  birdVelocity = 0.0;
  flappyScore = 0;
  flappyState = FLAPPY_READY;
  flappyFlapRequested = false;

  pipes[0].x = 130.0;
  pipes[0].gapY = random(8, 22);
  pipes[0].passed = false;

  pipes[1].x = 130.0 + 74.0;
  pipes[1].gapY = random(8, 22);
  pipes[1].passed = false;
}

void updateFlappyGame() {
  oled.drawLine(0, FLAPPY_GROUND_Y, 127, FLAPPY_GROUND_Y, SSD1306_WHITE);
  for (int i = (-(int)(millis() / 35) % 12); i < 128; i += 12) {
    if (i >= 0 && i < 126) oled.drawLine(i, FLAPPY_GROUND_Y + 1, i + 3, 63, SSD1306_WHITE);
  }

  if (flappyState == FLAPPY_READY) {
    birdY = 24.0 + sin(millis() / 200.0) * 3.0;
    oled.drawBitmap(BIRD_X, (int)birdY, flappy_bird_bmp, 10, 8, SSD1306_WHITE);

    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(30, 10);
    oled.print("FLAPPY BIRD");

    if ((millis() / 400) % 2 == 0) {
      oled.setCursor(24, 40);
      oled.print("ZIPLA: BASLA");
    }

    if (flappyFlapRequested) {
      flappyState = FLAPPY_PLAYING;
      birdVelocity = FLAPPY_FLAP_FORCE;
      flappyFlapRequested = false;
    }
  } 
  else if (flappyState == FLAPPY_PLAYING) {
    if (flappyFlapRequested) {
      birdVelocity = FLAPPY_FLAP_FORCE;
      flappyFlapRequested = false;
    }

    birdVelocity += FLAPPY_GRAVITY;
    if (birdVelocity > MAX_FALL_SPEED) birdVelocity = MAX_FALL_SPEED;
    birdY += birdVelocity;

    if (birdY < 0.0) {
      birdY = 0.0;
      if (birdVelocity < 0) birdVelocity = 0;
    }

    for (int i = 0; i < 2; i++) {
      pipes[i].x -= flappySpeed;

      if (pipes[i].x < -14) {
        pipes[i].x = 128 + 18;
        pipes[i].gapY = random(7, 23);
        pipes[i].passed = false;
      }

      int px = (int)pipes[i].x;
      int gy = pipes[i].gapY;

      oled.fillRect(px + 1, 0, 8, gy, SSD1306_WHITE);
      oled.fillRect(px, gy - 3, 10, 3, SSD1306_WHITE);

      int bottomPipeY = gy + PIPE_GAP;
      oled.fillRect(px, bottomPipeY, 10, 3, SSD1306_WHITE);
      oled.fillRect(px + 1, bottomPipeY + 3, 8, FLAPPY_GROUND_Y - (bottomPipeY + 3), SSD1306_WHITE);

      if (!pipes[i].passed && (BIRD_X > px + 8)) {
        flappyScore++;
        pipes[i].passed = true;
        if (flappyScore > flappyHighScore) {
          flappyHighScore = flappyScore;
          prefs.putInt("flappy_hi", flappyHighScore);
        }
      }

      if ((BIRD_X + 7 > px) && (BIRD_X + 2 < px + 10)) {
        if ((birdY + 2 < gy) || (birdY + 6 > bottomPipeY)) {
          flappyState = FLAPPY_KO;
          flappyGameOverTime = millis();
        }
      }
    }

    if (birdY + 7 >= FLAPPY_GROUND_Y) {
      flappyState = FLAPPY_KO;
      flappyGameOverTime = millis();
    }

    oled.drawBitmap(BIRD_X, (int)birdY, flappy_bird_bmp, 10, 8, SSD1306_WHITE);

    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(60, 4);
    oled.print(flappyScore);
  } 
  else if (flappyState == FLAPPY_KO) {
    uint32_t elapsed = millis() - flappyGameOverTime;
    drawDizzyKOAnimation(elapsed);
    if (elapsed > 1300) {
      flappyState = FLAPPY_GAME_OVER;
    }
  }
  else {
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(35, 14);
    oled.print("OYUN BITTI");
    oled.setCursor(42, 28);
    oled.print("SKOR: ");
    oled.print(flappyScore);

    if ((millis() / 400) % 2 == 0) {
      oled.setCursor(28, 44);
      oled.print("ZIPLA: DEVAM");
    }

    if (flappyFlapRequested && (millis() - flappyGameOverTime > 300)) {
      resetFlappyGame();
    }
    flappyFlapRequested = false;
  }
}

// ==========================================
//    REFLEKS TENİSİ (PONG)
// ==========================================
enum PongState { PONG_PLAYING, PONG_KO, PONG_GAME_OVER };
PongState pongState = PONG_PLAYING;

float pongPaddleY = 24.0;
float pongPaddleVy = 1.2;
float pongBallX = 70.0, pongBallY = 30.0;
float pongBallVx = -1.5, pongBallVy = 0.9;
int pongScore = 0;
int pongHighScore = 0;
uint32_t pongGameOverTime = 0;

void resetPongGame() {
  pongPaddleY = 24.0;
  pongPaddleVy = 1.2;
  pongBallX = 70.0;
  pongBallY = random(15, 45);
  pongBallVx = -1.5;
  pongBallVy = (random(0, 2) == 0) ? 0.9 : -0.9;
  pongScore = 0;
  pongState = PONG_PLAYING;
}

void updatePongGame() {
  if (pongState == PONG_PLAYING) {
    pongPaddleY += pongPaddleVy;
    if (pongPaddleY <= 1) {
      pongPaddleY = 1;
      pongPaddleVy = fabs(pongPaddleVy);
    } else if (pongPaddleY + 16 >= 62) {
      pongPaddleY = 62 - 16;
      pongPaddleVy = -fabs(pongPaddleVy);
    }

    pongBallX += pongBallVx;
    pongBallY += pongBallVy;

    if (pongBallY <= 2) {
      pongBallY = 2;
      pongBallVy = fabs(pongBallVy);
    } else if (pongBallY >= 61) {
      pongBallY = 61;
      pongBallVy = -fabs(pongBallVy);
    }

    if (pongBallX >= 123) {
      pongBallX = 123;
      pongBallVx = -fabs(pongBallVx);
    }

    if (pongBallX <= 7 && pongBallX >= 3) {
      if (pongBallY + 2 >= pongPaddleY && pongBallY <= pongPaddleY + 16) {
        pongBallX = 8;
        pongBallVx = fabs(pongBallVx);
        float hitOffset = (pongBallY - (pongPaddleY + 8)) / 8.0f;
        pongBallVy += hitOffset * 0.6f;

        if (fabs(pongBallVx) < 2.8f) pongBallVx *= 1.03f;

        pongScore++;
        if (pongScore > pongHighScore) {
          pongHighScore = pongScore;
          prefs.putInt("pong_hi", pongHighScore);
        }
      }
    }

    if (pongBallX < 1) {
      pongState = PONG_KO;
      pongGameOverTime = millis();
    }

    oled.drawFastHLine(0, 0, 128, SSD1306_WHITE);
    oled.drawFastHLine(0, 63, 128, SSD1306_WHITE);
    oled.drawFastVLine(127, 0, 64, SSD1306_WHITE);

    oled.fillRoundRect(4, (int)pongPaddleY, 3, 16, 1, SSD1306_WHITE);
    oled.fillRect((int)pongBallX, (int)pongBallY, 3, 3, SSD1306_WHITE);

    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(60, 4);
    oled.print(pongScore);

  } else if (pongState == PONG_KO) {
    uint32_t elapsed = millis() - pongGameOverTime;
    drawDizzyKOAnimation(elapsed);
    if (elapsed > 1300) {
      pongState = PONG_GAME_OVER;
    }
  } else {
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(35, 12);
    oled.print("OYUN BITTI");
    oled.setCursor(38, 26);
    oled.print("SKOR: ");
    oled.print(pongScore);
    oled.setCursor(35, 38);
    oled.print("REKOR: ");
    oled.print(pongHighScore);

    if ((millis() / 400) % 2 == 0) {
      oled.setCursor(24, 52);
      oled.print("BAS: TEKRAR ET");
    }
  }
}

// ==========================================
//        REFLEKS / HIZ TESTİ MODU
// ==========================================
enum ReactState { REACT_IDLE, REACT_WAITING, REACT_READY, REACT_EARLY, REACT_RESULT };
ReactState reactState = REACT_IDLE;
uint32_t reactTargetTime = 0;
uint32_t reactStartTime = 0;
uint32_t reactionResultMs = 0;

void startReactionTest() {
  reactState = REACT_WAITING;
  reactTargetTime = millis() + random(1800, 4200);
}

void updateReactionTest() {
  uint32_t now = millis();

  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);

  if (reactState == REACT_IDLE) {
    oled.setCursor(38, 2);
    oled.print("HIZ TESTI");
    oled.drawFastHLine(14, 12, 100, SSD1306_WHITE);

    oled.setCursor(14, 24);
    oled.print("Ekranda 'BAS!'");
    oled.setCursor(14, 36);
    oled.print("cikinca hemen bas!");

    if ((now / 400) % 2 == 0) {
      oled.setCursor(24, 52);
      oled.print("BAS: BASLAT");
    }
  } 
  else if (reactState == REACT_WAITING) {
    oled.setCursor(44, 2);
    oled.print("DIKKAT!");
    oled.drawFastHLine(14, 12, 100, SSD1306_WHITE);

    oled.drawRoundRect(20, 20, 88, 36, 4, SSD1306_WHITE);
    oled.setCursor(40, 32);
    oled.print("BEKLE...");

    if (now >= reactTargetTime) {
      reactState = REACT_READY;
      reactStartTime = now;
      oled.invertDisplay(true);
      delay(30);
      oled.invertDisplay(false);
    }
  } 
  else if (reactState == REACT_READY) {
    oled.fillRect(10, 10, 108, 44, SSD1306_WHITE);
    oled.setTextColor(SSD1306_BLACK);
    oled.setTextSize(2);
    oled.setCursor(34, 24);
    oled.print("BAS!!");
  } 
  else if (reactState == REACT_EARLY) {
    oled.setCursor(32, 2);
    oled.print("ERKEN BASTIN!");
    oled.drawFastHLine(14, 12, 100, SSD1306_WHITE);

    oled.setCursor(16, 26);
    oled.print("'BAS!' yazmadan");
    oled.setCursor(20, 38);
    oled.print("basmamalisin.");

    if ((now / 400) % 2 == 0) {
      oled.setCursor(22, 54);
      oled.print("BAS: TEKRAR ET");
    }
  } 
  else if (reactState == REACT_RESULT) {
    oled.setCursor(32, 2);
    oled.print("SONUCUNUZ");
    oled.drawFastHLine(14, 12, 100, SSD1306_WHITE);

    char msBuf[16];
    snprintf(msBuf, sizeof(msBuf), "%u ms", reactionResultMs);
    oled.setTextSize(2);
    int16_t x1, y1; uint16_t w, h;
    oled.getTextBounds(msBuf, 0, 20, &x1, &y1, &w, &h);
    oled.setCursor((SCREEN_WIDTH - w) / 2, 20);
    oled.print(msBuf);

    oled.setTextSize(1);
    const char* rating = "";
    if (reactionResultMs < 210) rating = "EFSANE! (PRO)";
    else if (reactionResultMs < 280) rating = "HARIKA REFLEKS!";
    else if (reactionResultMs < 380) rating = "ORTALAMA HIZ";
    else rating = "YAVAS KALDIN!";

    oled.getTextBounds(rating, 0, 40, &x1, &y1, &w, &h);
    oled.setCursor((SCREEN_WIDTH - w) / 2, 40);
    oled.print(rating);

    if ((now / 400) % 2 == 0) {
      oled.setCursor(24, 54);
      oled.print("BAS: TEKRAR ET");
    }
  }
}

// ==========================================
//    OYUN 1: KULE DİKME
// ==========================================
enum StackState { STACK_PLAYING, STACK_KO, STACK_OVER };
StackState stackState = STACK_PLAYING;

int stackScore = 0;
int stackHighScore = 0;
uint32_t stackGameOverTime = 0;

float stackBlockX = 10.0f;
float stackBlockSpeed = 2.4f;
int stackBlockDir = 1;
int stackBlockW = 48;

#define STACK_HIST_COUNT 6
int stackHistX[STACK_HIST_COUNT];
int stackHistW[STACK_HIST_COUNT];

void resetStackGame() {
  stackScore = 0;
  stackBlockW = 48;
  stackBlockX = 4.0f;
  stackBlockSpeed = 2.4f;
  stackBlockDir = 1;

  for (int i = 0; i < STACK_HIST_COUNT; i++) {
    stackHistX[i] = 40;
    stackHistW[i] = 48;
  }

  stackState = STACK_PLAYING;
  stackDropRequested = false;
}

void updateStackGame() {
  if (stackState == STACK_PLAYING) {
    stackBlockX += stackBlockSpeed * stackBlockDir;
    if (stackBlockX <= 2) {
      stackBlockX = 2;
      stackBlockDir = 1;
    } else if (stackBlockX + stackBlockW >= 126) {
      stackBlockX = 126 - stackBlockW;
      stackBlockDir = -1;
    }

    if (stackDropRequested) {
      stackDropRequested = false;
      int curLeft = (int)stackBlockX;
      int curRight = curLeft + stackBlockW;
      int baseLeft = stackHistX[0];
      int baseRight = baseLeft + stackHistW[0];

      int overLeft = max(curLeft, baseLeft);
      int overRight = min(curRight, baseRight);
      int overlap = overRight - overLeft;

      if (overlap <= 0) {
        stackState = STACK_KO;
        stackGameOverTime = millis();
      } else {
        stackScore++;
        if (stackScore > stackHighScore) {
          stackHighScore = stackScore;
          prefs.putInt("stack_hi", stackHighScore);
        }

        for (int i = STACK_HIST_COUNT - 1; i > 0; i--) {
          stackHistX[i] = stackHistX[i - 1];
          stackHistW[i] = stackHistW[i - 1];
        }
        stackHistX[0] = overLeft;
        stackHistW[0] = overlap;

        stackBlockW = overlap;
        stackBlockX = (stackBlockDir == 1) ? 2.0f : (126.0f - stackBlockW);
        if (stackBlockSpeed < 5.8f) stackBlockSpeed += 0.10f;
      }
    }

    oled.drawFastHLine(0, 63, 128, SSD1306_WHITE);

    for (int i = STACK_HIST_COUNT - 1; i >= 0; i--) {
      int by = 57 - ((STACK_HIST_COUNT - 1 - i) * 6);
      oled.fillRect(stackHistX[i], by, stackHistW[i], 5, SSD1306_WHITE);
      oled.drawRect(stackHistX[i], by, stackHistW[i], 5, SSD1306_BLACK);
    }

    oled.fillRect((int)stackBlockX, 21, stackBlockW, 5, SSD1306_WHITE);
    oled.drawRect((int)stackBlockX, 21, stackBlockW, 5, SSD1306_BLACK);

    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(6, 4);
    oled.print("KULE: "); oled.print(stackScore);
    oled.setCursor(80, 4);
    oled.print("HI: "); oled.print(stackHighScore);

  } else if (stackState == STACK_KO) {
    uint32_t elapsed = millis() - stackGameOverTime;
    drawDizzyKOAnimation(elapsed);
    if (elapsed > 1300) stackState = STACK_OVER;
  } else {
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(35, 12);
    oled.print("OYUN BITTI");
    oled.setCursor(38, 26);
    oled.print("KAT: "); oled.print(stackScore);
    oled.setCursor(35, 38);
    oled.print("REKOR: "); oled.print(stackHighScore);

    if ((millis() / 400) % 2 == 0) {
      oled.setCursor(24, 52);
      oled.print("BAS: TEKRAR ET");
    }
    if (stackDropRequested && (millis() - stackGameOverTime > 300)) {
      resetStackGame();
    }
    stackDropRequested = false;
  }
}

// ==========================================
//    OYUN 2: KİLİT KIRMA
// ==========================================
enum LockState { LOCK_PLAYING, LOCK_KO, LOCK_OVER };
LockState lockState = LOCK_PLAYING;

int lockScore = 0;
int lockHighScore = 0;
uint32_t lockGameOverTime = 0;

float lockAngle = 0.0f;
float lockSpeed = 0.065f;
int lockDir = 1;
float lockTargetAngle = 1.5f;

void spawnNewLockTarget() {
  float diff = 0.0f;
  do {
    lockTargetAngle = random(0, 628) / 100.0f;
    diff = fabs(atan2(sin(lockTargetAngle - lockAngle), cos(lockTargetAngle - lockAngle)));
  } while (diff < 1.0f);
}

void resetLockGame() {
  lockScore = 0;
  lockAngle = 0.0f;
  lockSpeed = 0.065f;
  lockDir = 1;
  spawnNewLockTarget();
  lockState = LOCK_PLAYING;
  lockTapRequested = false;
}

void updateLockGame() {
  const int cx = 64, cy = 34, r = 20;

  if (lockState == LOCK_PLAYING) {
    lockAngle += lockSpeed * lockDir;
    if (lockAngle >= TWO_PI) lockAngle -= TWO_PI;
    if (lockAngle < 0) lockAngle += TWO_PI;

    if (lockTapRequested) {
      lockTapRequested = false;
      float angDiff = fabs(atan2(sin(lockAngle - lockTargetAngle), cos(lockAngle - lockTargetAngle)));
      
      if (angDiff < 0.28f) {
        lockScore++;
        if (lockScore > lockHighScore) {
          lockHighScore = lockScore;
          prefs.putInt("lock_hi", lockHighScore);
        }
        lockDir = -lockDir;
        if (lockSpeed < 0.12f) lockSpeed += 0.003f;
        spawnNewLockTarget();
      } else {
        lockState = LOCK_KO;
        lockGameOverTime = millis();
      }
    }

    oled.drawCircle(cx, cy, r, SSD1306_WHITE);
    oled.drawCircle(cx, cy, r - 1, SSD1306_WHITE);

    int tx = cx + (int)(cos(lockTargetAngle) * r);
    int ty = cy + (int)(sin(lockTargetAngle) * r);
    oled.fillCircle(tx, ty, 3, SSD1306_WHITE);

    int ix = cx + (int)(cos(lockAngle) * r);
    int iy = cy + (int)(sin(lockAngle) * r);
    oled.drawLine(cx, cy, ix, iy, SSD1306_WHITE);

    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(cx - 3, cy - 3);
    oled.print(lockScore);

    oled.setCursor(80, 4);
    oled.print("HI: "); oled.print(lockHighScore);

  } else if (lockState == LOCK_KO) {
    uint32_t elapsed = millis() - lockGameOverTime;
    drawDizzyKOAnimation(elapsed);
    if (elapsed > 1300) lockState = LOCK_OVER;
  } else {
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(35, 12);
    oled.print("KILIT KIRILDI");
    oled.setCursor(38, 26);
    oled.print("SKOR: "); oled.print(lockScore);
    oled.setCursor(35, 38);
    oled.print("REKOR: "); oled.print(lockHighScore);

    if ((millis() / 400) % 2 == 0) {
      oled.setCursor(24, 52);
      oled.print("BAS: TEKRAR ET");
    }
    if (lockTapRequested && (millis() - lockGameOverTime > 300)) {
      resetLockGame();
    }
    lockTapRequested = false;
  }
}

// ==========================================
//    OYUN 3: TRAFİK MAGANDASI
// ==========================================
static const unsigned char PROGMEM moto_run1[] = {
  0x0F, 0x00, 0x1F, 0x80, 0x0F, 0x00, 0x1F, 0xC0, 0x3F, 0xE0, 
  0x7F, 0xF0, 0xFF, 0xF8, 0xC3, 0x78, 0xC3, 0x78, 0x3C, 0x30  
};

static const unsigned char PROGMEM moto_run2[] = {
  0x0F, 0x00, 0x1F, 0x80, 0x0F, 0x00, 0x1F, 0xC0, 0x3F, 0xE0, 
  0x7F, 0xF0, 0xFF, 0xF8, 0xA5, 0x58, 0xA5, 0x58, 0x3C, 0x30  
};

static const unsigned char PROGMEM car_bmp[] = {
  0x07, 0xE0, 0x1F, 0xF0, 0x3B, 0x38, 0x7F, 0xFC, 0xFF, 0xFE, 
  0xFF, 0xFE, 0xDB, 0xB6, 0x49, 0x24, 0x30, 0x0C  
};

enum LaneState { LANE_PLAYING, LANE_KO, LANE_OVER };
LaneState laneState = LANE_PLAYING;

int laneScore = 0;
int laneHighScore = 0;
uint32_t laneGameOverTime = 0;

int playerLane = 0;
float laneObsX[2];
int laneObsLane[2];
float laneSpeed = 2.6f;

void resetLaneGame() {
  laneScore = 0;
  playerLane = 0;
  laneSpeed = 2.6f;
  laneObsX[0] = 130.0f;
  laneObsLane[0] = random(0, 2);
  laneObsX[1] = 130.0f + 72.0f;
  laneObsLane[1] = random(0, 2);
  laneState = LANE_PLAYING;
  laneToggleRequested = false;
}

void updateLaneGame() {
  if (laneState == LANE_PLAYING) {
    if (laneToggleRequested) {
      laneToggleRequested = false;
      playerLane = 1 - playerLane;
    }

    int roadScroll = (int)(millis() * 0.18f) % 16;
    int envScroll  = (int)(millis() * 0.12f) % 32;

    for (int x = -envScroll; x < 128; x += 32) {
      oled.drawPixel(x + 3, 9, SSD1306_WHITE);
      oled.drawFastVLine(x + 4, 7, 3, SSD1306_WHITE);
      oled.drawPixel(x + 5, 8, SSD1306_WHITE);

      oled.drawPixel(x + 18, 9, SSD1306_WHITE);
      oled.drawPixel(x + 19, 8, SSD1306_WHITE);
    }

    for (int x = -roadScroll; x < 128; x += 16) {
      oled.drawFastHLine(x, 12, 10, SSD1306_WHITE);
      oled.drawFastHLine(x, 59, 10, SSD1306_WHITE);
    }

    for (int x = -roadScroll; x < 128; x += 16) {
      oled.drawFastHLine(x, 36, 8, SSD1306_WHITE);
    }

    for (int x = -envScroll; x < 128; x += 28) {
      oled.drawFastHLine(x + 10, 62, 3, SSD1306_WHITE);
      oled.drawPixel(x + 11, 61, SSD1306_WHITE);
    }

    int curY = (playerLane == 0) ? 20 : 44;
    int stepFrame = (millis() / 70) % 2;
    int bobY = (stepFrame == 1) ? 1 : 0;

    if (stepFrame == 0) {
      oled.drawBitmap(14, curY + bobY, moto_run1, 16, 10, SSD1306_WHITE);
    } else {
      oled.drawBitmap(14, curY + bobY, moto_run2, 16, 10, SSD1306_WHITE);
    }

    int smokeCycle = (millis() / 35) % 12;
    oled.drawPixel(12 - smokeCycle, curY + 7 + (smokeCycle % 2), SSD1306_WHITE);
    oled.drawPixel(10 - smokeCycle, curY + 6, SSD1306_WHITE);

    for (int i = 0; i < 2; i++) {
      laneObsX[i] -= laneSpeed;
      if (laneObsX[i] < -18) {
        laneObsX[i] = 130 + random(0, 24);
        laneObsLane[i] = random(0, 2);
        laneScore++;
        if (laneScore > laneHighScore) {
          laneHighScore = laneScore;
          prefs.putInt("lane_hi", laneHighScore);
        }
        if (laneSpeed < 6.2f) laneSpeed += 0.08f;
      }

      int ox = (int)laneObsX[i];
      int oy = (laneObsLane[i] == 0) ? 20 : 44;

      oled.drawBitmap(ox, oy, car_bmp, 16, 9, SSD1306_WHITE);

      if (laneObsLane[i] == playerLane && (ox < 28 && ox + 14 > 14)) {
        laneState = LANE_KO;
        laneGameOverTime = millis();
      }
    }

    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(6, 2);
    oled.print("SKOR: "); oled.print(laneScore);
    oled.setCursor(80, 2);
    oled.print("HI: "); oled.print(laneHighScore);

  } else if (laneState == LANE_KO) {
    uint32_t elapsed = millis() - laneGameOverTime;
    drawDizzyKOAnimation(elapsed);
    if (elapsed > 1300) laneState = LANE_OVER;
  } else {
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(30, 12);
    oled.print("KAZA YAPTIN!");
    oled.setCursor(38, 26);
    oled.print("SKOR: "); oled.print(laneScore);
    oled.setCursor(35, 38);
    oled.print("REKOR: "); oled.print(laneHighScore);

    if ((millis() / 400) % 2 == 0) {
      oled.setCursor(24, 52);
      oled.print("BAS: TEKRAR ET");
    }
    if (laneToggleRequested && (millis() - laneGameOverTime > 300)) {
      resetLaneGame();
    }
    laneToggleRequested = false;
  }
}

// ==========================================
//    OYUN 4: UZAY SAVUNMASI
// ==========================================
enum SpaceState { SPACE_PLAYING, SPACE_KO, SPACE_OVER };
SpaceState spaceState = SPACE_PLAYING;

int spaceScore = 0;
int spaceHighScore = 0;
uint32_t spaceGameOverTime = 0;

float spaceShipX = 60.0f;
float spaceShipVx = 1.3f;

#define MAX_SPACE_BULLETS 4
struct SpaceBullet {
  float x, y;
  bool active;
};
SpaceBullet spaceBullets[MAX_SPACE_BULLETS];

struct SpaceEnemy {
  float x, y;
  float vy;
  bool active;
};
#define MAX_SPACE_ENEMIES 4
SpaceEnemy spaceEnemies[MAX_SPACE_ENEMIES];

void resetSpaceGame() {
  spaceScore = 0;
  spaceShipX = 60.0f;
  spaceShipVx = 1.3f;

  for (int i = 0; i < MAX_SPACE_BULLETS; i++) spaceBullets[i].active = false;
  for (int i = 0; i < MAX_SPACE_ENEMIES; i++) spaceEnemies[i].active = false;

  spaceEnemies[0].x = random(14, 106);
  spaceEnemies[0].y = 4.0f;
  spaceEnemies[0].vy = 0.22f;
  spaceEnemies[0].active = true;

  spaceState = SPACE_PLAYING;
  spaceShootRequested = false;
}

void updateSpaceGame() {
  if (spaceState == SPACE_PLAYING) {
    spaceShipX += spaceShipVx;
    if (spaceShipX <= 4) {
      spaceShipX = 4;
      spaceShipVx = fabs(spaceShipVx);
    } else if (spaceShipX >= 116) {
      spaceShipX = 116;
      spaceShipVx = -fabs(spaceShipVx);
    }

    if (spaceShootRequested) {
      spaceShootRequested = false;
      for (int i = 0; i < MAX_SPACE_BULLETS; i++) {
        if (!spaceBullets[i].active) {
          spaceBullets[i].x = spaceShipX + 4;
          spaceBullets[i].y = 48;
          spaceBullets[i].active = true;
          break;
        }
      }
    }
    spaceShootRequested = false;

    for (int i = 0; i < MAX_SPACE_BULLETS; i++) {
      if (spaceBullets[i].active) {
        spaceBullets[i].y -= 3.6f;
        oled.drawFastVLine((int)spaceBullets[i].x, (int)spaceBullets[i].y, 4, SSD1306_WHITE);
        if (spaceBullets[i].y < 0) {
          spaceBullets[i].active = false;
        }
      }
    }

    int allowedEnemies = 1;
    if (spaceScore >= 5) allowedEnemies = 2;
    if (spaceScore >= 14) allowedEnemies = 3;
    if (spaceScore >= 25) allowedEnemies = 4;

    float curSpeed = 0.22f + (spaceScore * 0.012f);

    for (int i = 0; i < allowedEnemies; i++) {
      if (!spaceEnemies[i].active) {
        spaceEnemies[i].x = random(12, 108);
        spaceEnemies[i].y = -random(8, 20);
        spaceEnemies[i].vy = curSpeed;
        spaceEnemies[i].active = true;
      }
    }

    for (int i = 0; i < MAX_SPACE_ENEMIES; i++) {
      if (spaceEnemies[i].active) {
        spaceEnemies[i].y += spaceEnemies[i].vy;

        int ax = (int)spaceEnemies[i].x;
        int ay = (int)spaceEnemies[i].y;

        if (ay >= 0) {
          oled.fillRect(ax, ay, 8, 6, SSD1306_WHITE);
          oled.drawPixel(ax + 2, ay + 2, SSD1306_BLACK);
          oled.drawPixel(ax + 5, ay + 2, SSD1306_BLACK);
        }

        for (int b = 0; b < MAX_SPACE_BULLETS; b++) {
          if (spaceBullets[b].active) {
            if ((spaceBullets[b].x >= ax && spaceBullets[b].x <= ax + 8) &&
                (spaceBullets[b].y <= ay + 6 && spaceBullets[b].y >= ay)) {
              spaceEnemies[i].active = false;
              spaceBullets[b].active = false;
              spaceScore++;
              if (spaceScore > spaceHighScore) {
                spaceHighScore = spaceScore;
                prefs.putInt("space_hi", spaceHighScore);
              }
              break;
            }
          }
        }

        if (spaceEnemies[i].y >= 48) {
          spaceState = SPACE_KO;
          spaceGameOverTime = millis();
        }
      }
    }

    int sx = (int)spaceShipX;
    oled.fillTriangle(sx + 4, 48, sx, 58, sx + 8, 58, SSD1306_WHITE);
    oled.drawFastHLine(0, 60, 128, SSD1306_WHITE);

    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(6, 2);
    oled.print("VUR: "); oled.print(spaceScore);
    oled.setCursor(80, 2);
    oled.print("HI: "); oled.print(spaceHighScore);

  } else if (spaceState == SPACE_KO) {
    uint32_t elapsed = millis() - spaceGameOverTime;
    drawDizzyKOAnimation(elapsed);
    if (elapsed > 1300) spaceState = SPACE_OVER;
  } else {
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(35, 12);
    oled.print("DUSMAN BASTI");
    oled.setCursor(38, 26);
    oled.print("SKOR: "); oled.print(spaceScore);
    oled.setCursor(35, 38);
    oled.print("REKOR: "); oled.print(spaceHighScore);

    if ((millis() / 400) % 2 == 0) {
      oled.setCursor(24, 52);
      oled.print("BAS: TEKRAR ET");
    }
    if (spaceShootRequested && (millis() - spaceGameOverTime > 300)) {
      resetSpaceGame();
    }
    spaceShootRequested = false;
  }
}

// ==========================================
//    OYUN 5: YILAN OYUNU
// ==========================================
enum SnakeState { SNAKE_PLAYING, SNAKE_KO, SNAKE_OVER };
SnakeState snakeState = SNAKE_PLAYING;

#define SNAKE_MAX_LEN 64
struct SnakeSegment {
  int8_t x, y;
};
SnakeSegment snakeBody[SNAKE_MAX_LEN];
int snakeLen = 3;
int snakeDir = 1;
int snakeFoodX = 15;
int snakeFoodY = 6;
int snakeScore = 0;
int snakeHighScore = 0;
uint32_t lastSnakeMove = 0;
uint32_t snakeGameOverTime = 0;

void spawnSnakeFood() {
  bool onSnake;
  do {
    onSnake = false;
    snakeFoodX = random(1, 29);
    snakeFoodY = random(1, 11);
    for (int i = 0; i < snakeLen; i++) {
      if (snakeBody[i].x == snakeFoodX && snakeBody[i].y == snakeFoodY) {
        onSnake = true;
        break;
      }
    }
  } while (onSnake);
}

void resetSnakeGame() {
  snakeLen = 3;
  snakeDir = 1;
  snakeBody[0] = { 10, 6 };
  snakeBody[1] = { 9, 6 };
  snakeBody[2] = { 8, 6 };
  snakeScore = 0;
  spawnSnakeFood();
  snakeState = SNAKE_PLAYING;
  snakeTurnRequested = false;
  lastSnakeMove = millis();
}

void updateSnakeGame() {
  uint32_t now = millis();

  if (snakeState == SNAKE_PLAYING) {
    if (snakeTurnRequested) {
      snakeTurnRequested = false;
      snakeDir = (snakeDir + 1) % 4;
    }

    uint32_t moveSpeed = max(65, 140 - (snakeScore * 3));
    if (now - lastSnakeMove >= moveSpeed) {
      lastSnakeMove = now;

      int nextX = snakeBody[0].x;
      int nextY = snakeBody[0].y;
      if (snakeDir == 0) nextY--;
      else if (snakeDir == 1) nextX++;
      else if (snakeDir == 2) nextY++;
      else if (snakeDir == 3) nextX--;

      if (nextX < 0 || nextX >= 30 || nextY < 0 || nextY >= 12) {
        snakeState = SNAKE_KO;
        snakeGameOverTime = now;
        return;
      }

      for (int i = 0; i < snakeLen - 1; i++) {
        if (nextX == snakeBody[i].x && nextY == snakeBody[i].y) {
          snakeState = SNAKE_KO;
          snakeGameOverTime = now;
          return;
        }
      }

      bool ate = (nextX == snakeFoodX && nextY == snakeFoodY);
      if (ate) {
        snakeScore++;
        if (snakeScore > snakeHighScore) {
          snakeHighScore = snakeScore;
          prefs.putInt("snake_hi", snakeHighScore);
        }
        if (snakeLen < SNAKE_MAX_LEN - 1) snakeLen++;
        spawnSnakeFood();
      }

      for (int i = snakeLen - 1; i > 0; i--) {
        snakeBody[i] = snakeBody[i - 1];
      }
      snakeBody[0].x = nextX;
      snakeBody[0].y = nextY;
    }

    oled.drawRect(2, 13, 124, 50, SSD1306_WHITE);

    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(4, 2);
    oled.print("SKOR:");
    oled.print(snakeScore);

    oled.setCursor(62, 2);
    if (snakeDir == 0) oled.print("^");
    else if (snakeDir == 1) oled.print(">");
    else if (snakeDir == 2) oled.print("v");
    else if (snakeDir == 3) oled.print("<");

    oled.setCursor(84, 2);
    oled.print("HI:");
    oled.print(snakeHighScore);

    int fx = snakeFoodX * 4 + 4;
    int fy = snakeFoodY * 4 + 15;
    oled.fillRect(fx, fy, 3, 3, SSD1306_WHITE);

    for (int i = 0; i < snakeLen; i++) {
      int bx = snakeBody[i].x * 4 + 4;
      int by = snakeBody[i].y * 4 + 15;
      if (i == 0) {
        oled.fillRect(bx, by, 3, 3, SSD1306_WHITE);
      } else {
        oled.drawRect(bx, by, 3, 3, SSD1306_WHITE);
      }
    }

  } else if (snakeState == SNAKE_KO) {
    uint32_t elapsed = now - snakeGameOverTime;
    drawDizzyKOAnimation(elapsed);
    if (elapsed > 1300) snakeState = SNAKE_OVER;
  } else {
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(35, 12);
    oled.print("OYUN BITTI");
    oled.setCursor(38, 26);
    oled.print("SKOR: ");
    oled.print(snakeScore);
    oled.setCursor(35, 38);
    oled.print("REKOR: ");
    oled.print(snakeHighScore);

    if ((now / 400) % 2 == 0) {
      oled.setCursor(24, 52);
      oled.print("BAS: TEKRAR ET");
    }

    if (snakeTurnRequested && (now - snakeGameOverTime > 300)) {
      resetSnakeGame();
    }
    snakeTurnRequested = false;
  }
}

// ==========================================================
//    OYUN 6: GEOMETRY DASH
// ==========================================================
enum GeoDifficulty { DIFF_KOLAY = 0, DIFF_ORTA = 1, DIFF_ZOR = 2, DIFF_COK_ZOR = 3 };
int selectedGeoDiff = DIFF_ORTA;
int selectedGeoDiffMenuIndex = 0;
int geoHighScores[4] = { 0, 0, 0, 0 };

enum GeoState { GEO_DIFF_SELECT, GEO_PLAYING, GEO_KO, GEO_OVER };
GeoState geoState = GEO_DIFF_SELECT;

struct GeoObstacle {
  float x;
  int y;
  int w;
  int h;
  GeoObsType type;
  bool active;
  bool passed;
};

#define MAX_GEO_OBS 8
GeoObstacle geoObs[MAX_GEO_OBS];

const int GEO_GROUND_Y = 56;
const int GEO_CEILING_Y = 8;
const float GEO_GRAVITY_BASE = 0.76f;
const float GEO_JUMP_FORCE_BASE = -5.8f;

float geoPlayerY = 48.0f;
float geoVelocityY = 0.0f;
bool geoIsGrounded = true;
bool geoGravityInverted = false;
float geoAngle = 0.0f;
float geoSpeed = 2.7f;
float geoNextSpawnDist = 45.0f;
float geoDistanceAccum = 0.0f;
uint32_t lastJumpPressTime = 0;

int geoScore = 0;
uint32_t geoGameOverTime = 0;

void spawnGeoObstacle(float x, int y, int w, int h, GeoObsType type) {
  for (int i = 0; i < MAX_GEO_OBS; i++) {
    if (!geoObs[i].active) {
      geoObs[i].x = x;
      geoObs[i].y = y;
      geoObs[i].w = w;
      geoObs[i].h = h;
      geoObs[i].type = type;
      geoObs[i].active = true;
      geoObs[i].passed = false;
      break;
    }
  }
}

void resetGeoGame() {
  geoGravityInverted = false;
  geoPlayerY = GEO_GROUND_Y - 8;
  geoVelocityY = 0.0f;
  geoIsGrounded = true;
  geoAngle = 0.0f;
  geoScore = 0;
  geoDistanceAccum = 0.0f;
  geoNextSpawnDist = 45.0f;
  lastJumpPressTime = 0;

  if (selectedGeoDiff == DIFF_KOLAY)       geoSpeed = 2.0f;
  else if (selectedGeoDiff == DIFF_ORTA)   geoSpeed = 2.7f;
  else if (selectedGeoDiff == DIFF_ZOR)    geoSpeed = 3.5f;
  else if (selectedGeoDiff == DIFF_COK_ZOR) geoSpeed = 4.2f;

  for (int i = 0; i < MAX_GEO_OBS; i++) geoObs[i].active = false;

  geoState = GEO_PLAYING;
  geoJumpRequested = false;
}

void drawGeoDiffSelectMenu() {
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(20, 2);
  oled.print("GEOMETRY DASH");
  oled.drawFastHLine(10, 11, 108, SSD1306_WHITE);

  const char* diffTitles[5] = { "KOLAY", "ORTA", "ZOR", "COK ZOR", "< GERI" };

  for (int i = 0; i < 5; i++) {
    int itemY = 14 + (i * 10);
    if (i == selectedGeoDiffMenuIndex) {
      oled.fillRect(6, itemY - 1, 116, 9, SSD1306_WHITE);
      oled.setTextColor(SSD1306_BLACK);
    } else {
      oled.setTextColor(SSD1306_WHITE);
    }

    oled.setCursor(10, itemY);
    oled.print(diffTitles[i]);

    if (i < 4) {
      oled.setCursor(80, itemY);
      oled.print("HI:");
      oled.print(geoHighScores[i]);
    }
  }
}

void updateGeoGame() {
  uint32_t now = millis();

  if (geoState == GEO_DIFF_SELECT) {
    drawGeoDiffSelectMenu();
    return;
  }

  if (geoState == GEO_PLAYING) {
    if (digitalRead(BUTTON_PIN) == LOW || geoJumpRequested) {
      lastJumpPressTime = now;
      geoJumpRequested = false;
    }

    float currentGravity = geoGravityInverted ? -GEO_GRAVITY_BASE : GEO_GRAVITY_BASE;
    float currentJumpForce = geoGravityInverted ? -GEO_JUMP_FORCE_BASE : GEO_JUMP_FORCE_BASE;

    if (geoIsGrounded && (now - lastJumpPressTime < 180)) {
      geoVelocityY = currentJumpForce;
      geoIsGrounded = false;
      lastJumpPressTime = 0;
    }

    float prevPlayerY = geoPlayerY;
    if (!geoIsGrounded) {
      geoVelocityY += currentGravity;
      geoPlayerY += geoVelocityY;
      geoAngle += 16.0f;
      if (geoAngle >= 360.0f) geoAngle -= 360.0f;
    }

    if (!geoGravityInverted) {
      if (geoPlayerY >= GEO_GROUND_Y - 8) {
        geoPlayerY = GEO_GROUND_Y - 8;
        geoVelocityY = 0.0f;
        geoIsGrounded = true;
        geoAngle = 0.0f;
      }
    } else {
      if (geoPlayerY <= GEO_CEILING_Y) {
        geoPlayerY = GEO_CEILING_Y;
        geoVelocityY = 0.0f;
        geoIsGrounded = true;
        geoAngle = 0.0f;
      }
    }

    geoDistanceAccum += geoSpeed;
    if (geoDistanceAccum >= geoNextSpawnDist) {
      geoDistanceAccum = 0.0f;
      int pat = random(0, 7);

      if (pat == 6) {
        spawnGeoObstacle(128.0f, 16, 6, 32, GEO_PORTAL_FLIP);
        geoNextSpawnDist = (selectedGeoDiff == DIFF_KOLAY) ? 65.0f : 55.0f;
      } 
      else if (!geoGravityInverted) {
        if (pat == 0) {
          spawnGeoObstacle(128.0f, GEO_GROUND_Y - 9, 8, 9, GEO_SPIKE);
          geoNextSpawnDist = random(40, 52);
        } else if (pat == 1) {
          spawnGeoObstacle(128.0f, GEO_GROUND_Y - 9, 16, 9, GEO_SPIKE);
          geoNextSpawnDist = random(48, 62);
        } else if (pat == 2) {
          spawnGeoObstacle(128.0f, GEO_GROUND_Y - 10, 18, 10, GEO_BLOCK);
          geoNextSpawnDist = random(44, 56);
        } else if (pat == 3) {
          spawnGeoObstacle(128.0f, GEO_GROUND_Y - 10, 16, 10, GEO_BLOCK);
          spawnGeoObstacle(146.0f, GEO_GROUND_Y - 18, 18, 18, GEO_BLOCK);
          geoNextSpawnDist = random(64, 78);
        } else if (pat == 4) {
          spawnGeoObstacle(128.0f, GEO_GROUND_Y - 10, 16, 10, GEO_BLOCK);
          spawnGeoObstacle(150.0f, GEO_GROUND_Y - 9, 8, 9, GEO_SPIKE);
          geoNextSpawnDist = random(62, 75);
        } else {
          spawnGeoObstacle(128.0f, GEO_GROUND_Y - 20, 24, 6, GEO_BLOCK);
          spawnGeoObstacle(136.0f, GEO_GROUND_Y - 9, 8, 9, GEO_SPIKE);
          geoNextSpawnDist = random(55, 68);
        }
      } 
      else {
        if (pat == 0) {
          spawnGeoObstacle(128.0f, GEO_CEILING_Y, 8, 9, GEO_CEIL_SPIKE);
          geoNextSpawnDist = random(40, 52);
        } else if (pat == 1) {
          spawnGeoObstacle(128.0f, GEO_CEILING_Y, 16, 9, GEO_CEIL_SPIKE);
          geoNextSpawnDist = random(48, 62);
        } else if (pat == 2) {
          spawnGeoObstacle(128.0f, GEO_CEILING_Y, 18, 10, GEO_BLOCK);
          geoNextSpawnDist = random(44, 56);
        } else if (pat == 3) {
          spawnGeoObstacle(128.0f, GEO_CEILING_Y, 16, 10, GEO_BLOCK);
          spawnGeoObstacle(146.0f, GEO_CEILING_Y, 18, 18, GEO_BLOCK);
          geoNextSpawnDist = random(64, 78);
        } else {
          spawnGeoObstacle(128.0f, GEO_CEILING_Y, 16, 10, GEO_BLOCK);
          spawnGeoObstacle(150.0f, GEO_CEILING_Y, 8, 9, GEO_CEIL_SPIKE);
          geoNextSpawnDist = random(62, 75);
        }
      }
    }

    const int px = 20;
    const int pw = 8, ph = 8;
    bool landedOnBlock = false;

    for (int i = 0; i < MAX_GEO_OBS; i++) {
      if (geoObs[i].active) {
        geoObs[i].x -= geoSpeed;

        int ox = (int)geoObs[i].x;
        int oy = geoObs[i].y;
        int ow = geoObs[i].w;
        int oh = geoObs[i].h;

        if (!geoObs[i].passed && (ox + ow < px)) {
          geoObs[i].passed = true;
          geoScore++;
          if (geoScore > geoHighScores[selectedGeoDiff]) {
            geoHighScores[selectedGeoDiff] = geoScore;
            char key[12];
            snprintf(key, sizeof(key), "geo_hi_%d", selectedGeoDiff);
            prefs.putInt(key, geoScore);
          }
          float accel = (selectedGeoDiff == DIFF_KOLAY) ? 0.018f : (0.035f + selectedGeoDiff * 0.015f);
          if (geoSpeed < 6.0f) geoSpeed += accel;
        }

        if (geoObs[i].type == GEO_SPIKE || geoObs[i].type == GEO_CEIL_SPIKE) {
          if ((px + pw - 2 > ox) && (px + 2 < ox + ow)) {
            if (geoPlayerY + ph > oy + 2 && geoPlayerY < oy + oh) {
              geoState = GEO_KO;
              geoGameOverTime = now;
            }
          }
        }
        else if (geoObs[i].type == GEO_PORTAL_FLIP) {
          if ((px + pw > ox) && (px < ox + ow)) {
            geoGravityInverted = !geoGravityInverted;
            geoObs[i].active = false;
            geoVelocityY = 0;
            geoIsGrounded = false;
          }
        }
        else if (geoObs[i].type == GEO_BLOCK) {
          bool xOverlap = (px + pw - 1 > ox) && (px + 1 < ox + ow);
          if (xOverlap) {
            if (!geoGravityInverted) {
              if (prevPlayerY + ph <= oy + 4.0f && geoPlayerY + ph >= oy && geoVelocityY >= 0) {
                geoPlayerY = oy - ph;
                geoVelocityY = 0.0f;
                geoIsGrounded = true;
                geoAngle = 0.0f;
                landedOnBlock = true;
              } 
              else if (geoPlayerY + ph > oy + 3.0f && geoPlayerY < oy + oh) {
                if (selectedGeoDiff == DIFF_KOLAY) {
                  geoPlayerY = oy - ph;
                  geoVelocityY = 0.0f;
                  geoIsGrounded = true;
                  landedOnBlock = true;
                } else {
                  geoState = GEO_KO;
                  geoGameOverTime = now;
                }
              }
            } else {
              if (prevPlayerY >= oy + oh - 4.0f && geoPlayerY <= oy + oh && geoVelocityY <= 0) {
                geoPlayerY = oy + oh;
                geoVelocityY = 0.0f;
                geoIsGrounded = true;
                geoAngle = 0.0f;
                landedOnBlock = true;
              } 
              else if (geoPlayerY < oy + oh - 2.0f && geoPlayerY + ph > oy) {
                if (selectedGeoDiff == DIFF_KOLAY) {
                  geoPlayerY = oy + oh;
                  geoVelocityY = 0.0f;
                  geoIsGrounded = true;
                  landedOnBlock = true;
                } else {
                  geoState = GEO_KO;
                  geoGameOverTime = now;
                }
              }
            }
          }
        }

        if (geoObs[i].x < -30) geoObs[i].active = false;
      }
    }

    if (!landedOnBlock) {
      if (!geoGravityInverted && geoPlayerY < GEO_GROUND_Y - 8 && geoVelocityY == 0.0f) {
        geoIsGrounded = false;
      } else if (geoGravityInverted && geoPlayerY > GEO_CEILING_Y && geoVelocityY == 0.0f) {
        geoIsGrounded = false;
      }
    }

    oled.drawLine(0, GEO_CEILING_Y, 127, GEO_CEILING_Y, SSD1306_WHITE);
    oled.drawLine(0, GEO_GROUND_Y, 127, GEO_GROUND_Y, SSD1306_WHITE);

    int gdGroundScroll = (int)(millis() * 0.16f) % 12;
    for (int x = -gdGroundScroll; x < 128; x += 12) {
      if (x >= 0 && x < 126) {
        oled.drawLine(x, GEO_GROUND_Y + 1, x + 3, 63, SSD1306_WHITE);
        oled.drawLine(x, GEO_CEILING_Y - 1, x + 3, 0, SSD1306_WHITE);
      }
    }

    for (int i = 0; i < MAX_GEO_OBS; i++) {
      if (geoObs[i].active) {
        int ox = (int)geoObs[i].x;
        int oy = geoObs[i].y;
        int ow = geoObs[i].w;
        int oh = geoObs[i].h;

        if (geoObs[i].type == GEO_SPIKE) {
          oled.fillTriangle(ox, oy + oh, ox + ow, oy + oh, ox + (ow / 2), oy, SSD1306_WHITE);
        } else if (geoObs[i].type == GEO_CEIL_SPIKE) {
          oled.fillTriangle(ox, oy, ox + ow, oy, ox + (ow / 2), oy + oh, SSD1306_WHITE);
        } else if (geoObs[i].type == GEO_PORTAL_FLIP) {
          oled.drawRoundRect(ox, oy, ow, oh, 3, SSD1306_WHITE);
          for (int py = oy + 3; py < oy + oh - 2; py += 4) {
            oled.drawFastHLine(ox + 1, py, ow - 2, SSD1306_WHITE);
          }
        } else {
          oled.fillRect(ox, oy, ow, oh, SSD1306_WHITE);
          oled.drawRect(ox + 1, oy + 1, ow - 2, oh - 2, SSD1306_BLACK);
          if (ow > 6 && oh > 6) oled.drawPixel(ox + ow / 2, oy + oh / 2, SSD1306_WHITE);
        }
      }
    }

    int cx = px + 4;
    int cy = (int)geoPlayerY + 4;

    if (geoIsGrounded || (int)geoAngle % 90 == 0) {
      oled.fillRect(px, (int)geoPlayerY, 8, 8, SSD1306_WHITE);
      oled.drawRect(px + 2, (int)geoPlayerY + 2, 4, 4, SSD1306_BLACK);
    } else {
      float rad = geoAngle * 0.017453f;
      float cosA = cos(rad) * 4.0f;
      float sinA = sin(rad) * 4.0f;

      int x1 = cx - (int)(cosA - sinA); int y1 = cy - (int)(sinA + cosA);
      int x2 = cx + (int)(cosA + sinA); int y2 = cy + (int)(sinA - cosA);
      int x3 = cx + (int)(cosA - sinA); int y3 = cy + (int)(sinA + cosA);
      int x4 = cx - (int)(cosA + sinA); int y4 = cy - (int)(sinA - cosA);

      oled.drawLine(x1, y1, x2, y2, SSD1306_WHITE);
      oled.drawLine(x2, y2, x3, y3, SSD1306_WHITE);
      oled.drawLine(x3, y3, x4, y4, SSD1306_WHITE);
      oled.drawLine(x4, y4, x1, y1, SSD1306_WHITE);
      oled.drawPixel(cx, cy, SSD1306_WHITE);
    }

    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(4, 0);
    oled.print("S:"); oled.print(geoScore);
    if (geoGravityInverted) oled.print(" [T]");

    oled.setCursor(80, 0);
    oled.print("HI:"); oled.print(geoHighScores[selectedGeoDiff]);

  } else if (geoState == GEO_KO) {
    uint32_t elapsed = now - geoGameOverTime;
    drawDizzyKOAnimation(elapsed);
    if (elapsed > 1300) geoState = GEO_OVER;
  } else if (geoState == GEO_OVER) {
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(35, 10);
    oled.print("OYUN BITTI");
    oled.setCursor(38, 24);
    oled.print("SKOR: "); oled.print(geoScore);
    oled.setCursor(35, 36);
    oled.print("REKOR: "); oled.print(geoHighScores[selectedGeoDiff]);

    if ((now / 400) % 2 == 0) {
      oled.setCursor(16, 50);
      oled.print("BAS: TEKRAR OYNA");
    }

    if (geoJumpRequested && (now - geoGameOverTime > 300)) {
      resetGeoGame();
    }
    geoJumpRequested = false;
  }
}

// ==========================================
//               ŞANS MODLARI
// ==========================================
bool coinRolling = false;
uint32_t coinStartTime = 0;
bool coinResultIsHeads = true;

void startCoinFlip() {
  coinRolling = true;
  coinStartTime = millis();
  coinResultIsHeads = (random(0, 2) == 0);
}

void updateCoinFlip() {
  if (actionTriggered) {
    actionTriggered = false;
    startCoinFlip();
  }

  uint32_t now = millis();

  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(38, 2);
  oled.print("YAZI TURA");
  oled.drawFastHLine(14, 12, 100, SSD1306_WHITE);

  if (coinRolling) {
    uint32_t elapsed = (now >= coinStartTime) ? (now - coinStartTime) : 0;
    float angle = (elapsed / 60.0f);
    int currentWidth = max(2, (int)(fabs(cos(angle)) * 22));

    oled.drawRoundRect(64 - currentWidth, 18, currentWidth * 2, 34, 8, SSD1306_WHITE);
    if (currentWidth > 6) oled.drawFastVLine(64, 22, 26, SSD1306_WHITE);

    if (elapsed > 1100) coinRolling = false;
  } else {
    oled.drawCircle(64, 34, 18, SSD1306_WHITE);
    oled.drawCircle(64, 34, 16, SSD1306_WHITE);

    const char* resStr = coinResultIsHeads ? "YAZI" : "TURA";
    int16_t x1, y1; uint16_t w, h;
    oled.setTextSize(1);
    oled.getTextBounds(resStr, 0, 31, &x1, &y1, &w, &h);
    oled.setCursor(64 - (w / 2), 31);
    oled.print(resStr);

    if ((now / 400) % 2 == 0) {
      oled.setCursor(26, 55);
      oled.print("BAS: AT / CEVIR");
    }
  }
}

bool diceRolling = false;
uint32_t diceStartTime = 0;
int diceValue = 1;

void startDiceRoll() {
  diceRolling = true;
  diceStartTime = millis();
}

void drawDiceFace(int val, int x, int y) {
  oled.drawRoundRect(x, y, 34, 34, 6, SSD1306_WHITE);

  int cx = x + 17, cy = y + 17;
  int lx = x + 9, rx = x + 25;
  int ty = y + 9, by = y + 25;

  if (val == 1) {
    oled.fillCircle(cx, cy, 3, SSD1306_WHITE);
  } else if (val == 2) {
    oled.fillCircle(lx, ty, 2, SSD1306_WHITE);
    oled.fillCircle(rx, by, 2, SSD1306_WHITE);
  } else if (val == 3) {
    oled.fillCircle(lx, ty, 2, SSD1306_WHITE);
    oled.fillCircle(cx, cy, 2, SSD1306_WHITE);
    oled.fillCircle(rx, by, 2, SSD1306_WHITE);
  } else if (val == 4) {
    oled.fillCircle(lx, ty, 2, SSD1306_WHITE);
    oled.fillCircle(rx, ty, 2, SSD1306_WHITE);
    oled.fillCircle(lx, by, 2, SSD1306_WHITE);
    oled.fillCircle(rx, by, 2, SSD1306_WHITE);
  } else if (val == 5) {
    oled.fillCircle(lx, ty, 2, SSD1306_WHITE);
    oled.fillCircle(rx, ty, 2, SSD1306_WHITE);
    oled.fillCircle(cx, cy, 2, SSD1306_WHITE);
    oled.fillCircle(lx, by, 2, SSD1306_WHITE);
    oled.fillCircle(rx, by, 2, SSD1306_WHITE);
  } else if (val == 6) {
    oled.fillCircle(lx, ty, 2, SSD1306_WHITE);
    oled.fillCircle(rx, ty, 2, SSD1306_WHITE);
    oled.fillCircle(lx, cy, 2, SSD1306_WHITE);
    oled.fillCircle(rx, cy, 2, SSD1306_WHITE);
    oled.fillCircle(lx, by, 2, SSD1306_WHITE);
    oled.fillCircle(rx, by, 2, SSD1306_WHITE);
  }
}

void updateDice() {
  if (actionTriggered) {
    actionTriggered = false;
    startDiceRoll();
  }

  uint32_t now = millis();

  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(44, 2);
  oled.print("ZAR AT");
  oled.drawFastHLine(14, 12, 100, SSD1306_WHITE);

  if (diceRolling) {
    uint32_t elapsed = (now >= diceStartTime) ? (now - diceStartTime) : 0;
    diceValue = random(1, 7);
    int shakeX = random(-3, 4);
    drawDiceFace(diceValue, 47 + shakeX, 16);

    if (elapsed > 900) {
      diceRolling = false;
      diceValue = random(1, 7);
    }
  } else {
    drawDiceFace(diceValue, 47, 16);

    if ((now / 400) % 2 == 0) {
      oled.setCursor(32, 55);
      oled.print("BAS: ZAR AT");
    }
  }
}

bool ballShaking = false;
uint32_t ballStartTime = 0;
int ballAnswerIndex = 0;

const char* ballAnswers[] = {
  "KESINLIKLE", "EVET", "HAYIR", "BELKI", "ASLA", "SUPHELI", "SANMAM", "TEKRAR DENE"
};
const int BALL_ANSWERS_COUNT = 8;

void startBallShake() {
  ballShaking = true;
  ballStartTime = millis();
}

void updateMagic8Ball() {
  if (actionTriggered) {
    actionTriggered = false;
    startBallShake();
  }

  uint32_t now = millis();

  if (ballShaking) {
    uint32_t elapsed = (now >= ballStartTime) ? (now - ballStartTime) : 0;
    int shakeX = random(-3, 4);
    int shakeY = random(-2, 3);

    oled.drawCircle(64 + shakeX, 32 + shakeY, 24, SSD1306_WHITE);
    oled.fillCircle(64 + shakeX, 32 + shakeY, 11, SSD1306_WHITE);
    oled.setTextColor(SSD1306_BLACK);
    oled.setTextSize(1);
    oled.setCursor(61 + shakeX, 29 + shakeY);
    oled.print("8");

    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(24, 2);
    oled.print("SALLANIYOR...");

    if (elapsed > 1100) {
      ballShaking = false;
      ballAnswerIndex = random(0, BALL_ANSWERS_COUNT);
    }
  } else {
    oled.drawCircle(64, 30, 24, SSD1306_WHITE);

    const char* ans = ballAnswers[ballAnswerIndex];
    int16_t x1, y1; uint16_t w, h;
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.getTextBounds(ans, 0, 26, &x1, &y1, &w, &h);

    oled.fillRect(64 - (w / 2) - 2, 23, w + 4, 13, SSD1306_WHITE);
    oled.setTextColor(SSD1306_BLACK);
    oled.setCursor(64 - (w / 2), 26);
    oled.print(ans);

    oled.setTextColor(SSD1306_WHITE);
    if ((now / 400) % 2 == 0) {
      oled.setCursor(20, 56);
      oled.print("BAS: SOR / SALLA");
    }
  }
}

// ==========================================
//          BİLDİRİM AÇILIR PENCERESİ
// ==========================================
void drawNotificationOverlay() {
  if (!notifActive || !btEnabled || !notifEnabled || currentMode == MODE_FLASHLIGHT) return;

  if (millis() - notifStartTime > 4500) {
    notifActive = false;
    return;
  }

  oled.fillRect(6, 6, 116, 52, SSD1306_BLACK);
  oled.drawRoundRect(6, 6, 116, 52, 4, SSD1306_WHITE);
  oled.drawFastHLine(10, 24, 108, SSD1306_WHITE);

  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  int16_t x1, y1; uint16_t w, h;
  oled.getTextBounds(notifHeader, 0, 11, &x1, &y1, &w, &h);
  oled.setCursor(64 - (w / 2), 11);
  oled.print(notifHeader);

  oled.getTextBounds(notifMessage, 0, 32, &x1, &y1, &w, &h);
  oled.setCursor(64 - (w / 2), 32);
  oled.print(notifMessage);

  oled.setCursor(20, 46);
  oled.print("[KAPAT: BASIN]");
}

// ==========================================
//               SAAT VE TARİH
// ==========================================
void setupClockFromCompile() {
  const char* months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  char s_month[5];
  int day, year, hour, minute, second;
  sscanf(__DATE__, "%s %d %d", s_month, &day, &year);
  sscanf(__TIME__, "%d:%d:%d", &hour, &minute, &second);
  
  int month = 0;
  for (int i = 0; i < 12; i++) {
    if (strncmp(s_month, months[i], 3) == 0) {
      month = i;
      break;
    }
  }

  struct tm t;
  t.tm_year = year - 1900;
  t.tm_mon = month;
  t.tm_mday = day;
  t.tm_hour = hour;
  t.tm_min = minute;
  t.tm_sec = second;
  t.tm_isdst = -1;

  time_t epoch = mktime(&t);
  struct timeval tv = { .tv_sec = epoch, .tv_usec = 0 };
  settimeofday(&tv, NULL);
}

const char* daysTR[] = {"PAZAR", "PAZARTESI", "SALI", "CARSAMBA", "PERSEMBE", "CUMA", "CUMARTESI"};

void drawClockPage() {
  time_t now = time(nullptr);
  struct tm* t = localtime(&now);

  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(48, 2);
  oled.print("BUDDY");
  oled.drawFastHLine(14, 12, 100, SSD1306_WHITE);

  if (btEnabled) {
    if (bleConnected) {
      oled.drawPixel(122, 4, SSD1306_WHITE);
      oled.drawPixel(123, 3, SSD1306_WHITE);
      oled.drawPixel(123, 5, SSD1306_WHITE);
      if (!notifEnabled) oled.drawFastHLine(117, 4, 3, SSD1306_WHITE);
    } else {
      oled.drawPixel(123, 4, SSD1306_WHITE);
    }
  }

  char timeStr[10];
  snprintf(timeStr, sizeof(timeStr), "%02d:%02d", t->tm_hour, t->tm_min);
  oled.setTextSize(2);
  oled.setCursor(20, 18);
  oled.print(timeStr);

  char secStr[6];
  snprintf(secStr, sizeof(secStr), ":%02d", t->tm_sec);
  oled.setTextSize(1);
  oled.setCursor(82, 24);
  oled.print(secStr);

  char dateStr[16];
  snprintf(dateStr, sizeof(dateStr), "%02d.%02d.%04d", t->tm_mday, t->tm_mon + 1, t->tm_year + 1900);
  oled.setTextSize(1);
  oled.setCursor(32, 40);
  oled.print(dateStr);

  const char* dayName = daysTR[t->tm_wday];
  int16_t x1, y1; uint16_t w, h;
  oled.getTextBounds(dayName, 0, 52, &x1, &y1, &w, &h);
  oled.setCursor((SCREEN_WIDTH - w) / 2, 52);
  oled.print(dayName);
}

// ==========================================
//          BLUETOOTH & GİZLİLİK MENÜSÜ
// ==========================================
void drawBtMenu() {
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(36, 2);
  oled.print("BLUETOOTH");
  oled.drawFastHLine(14, 12, 100, SSD1306_WHITE);

  String items[3];
  items[0] = String("BT GUCU: ") + (btEnabled ? "ACIK" : "KAPALI");
  items[1] = String("BILDIRIM: ") + (notifEnabled ? "ACIK" : "KAPALI");
  items[2] = "< GERI";

  for (int i = 0; i < BT_MENU_COUNT; i++) {
    int itemY = 17 + (i * 13);

    if (i == selectedBtMenuIndex) {
      oled.fillRect(10, itemY - 1, 108, 11, SSD1306_WHITE);
      oled.setTextColor(SSD1306_BLACK);
    } else {
      oled.setTextColor(SSD1306_WHITE);
    }

    oled.setCursor(14, itemY + 1);
    oled.print(items[i]);
  }

  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(12, 54);
  if (selectedBtMenuIndex == 0 || selectedBtMenuIndex == 1) {
    oled.print("[UZUN BAS: DEGISTIR]");
  } else {
    oled.print("[UZUN BAS: MENUYU AC]");
  }
}

// ==========================================
//        KAYDIRMALI MENÜ MOTORU
// ==========================================
void drawGenericMenu(const char* title, const char* items[], int count, int selected) {
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  
  int16_t x1, y1; uint16_t w, h;
  oled.getTextBounds(title, 0, 2, &x1, &y1, &w, &h);
  oled.setCursor((SCREEN_WIDTH - w) / 2, 2);
  oled.print(title);
  oled.drawFastHLine(14, 11, 100, SSD1306_WHITE);

  const int VISIBLE_ITEMS = 4;
  int topIndex = 0;
  if (selected >= VISIBLE_ITEMS) {
    topIndex = selected - VISIBLE_ITEMS + 1;
  }

  for (int i = 0; i < VISIBLE_ITEMS && (topIndex + i) < count; i++) {
    int idx = topIndex + i;
    int itemY = 15 + (i * 12);

    if (idx == selected) {
      oled.fillRect(10, itemY - 1, 108, 11, SSD1306_WHITE);
      oled.setTextColor(SSD1306_BLACK);
    } else {
      oled.setTextColor(SSD1306_WHITE);
    }

    oled.setCursor(14, itemY + 1);
    oled.print(items[idx]);
  }

  oled.setTextColor(SSD1306_WHITE);
  if (topIndex > 0) oled.setCursor(120, 14), oled.print("^");
  if (topIndex + VISIBLE_ITEMS < count) oled.setCursor(120, 52), oled.print("v");
}

// ==========================================
//          BUTON İŞLEME MERKEZİ
// ==========================================
void handleButton() {
  int rawState = digitalRead(BUTTON_PIN);
  uint32_t now = millis();

  if (rawState != lastRawState) {
    lastDebounceTime = now;
  }

  if ((now - lastDebounceTime) > DEBOUNCE_TIME) {
    if (rawState != stableState) {
      stableState = rawState;

      if (stableState == LOW) {
        pressStartTime = now;
        isLongPressHandled = false;
      } else {
        uint32_t pressDuration = now - pressStartTime;
        if (!isLongPressHandled && pressDuration >= DEBOUNCE_TIME) {
          if (notifActive) {
            notifActive = false;
            return;
          }

          if (currentMode == MODE_FLASHLIGHT) {
            currentMode = MODE_MAIN_MENU;
            return;
          }

          // KISA BASIŞ EYLEMLERİ
          if (currentMode == MODE_BUDDY) {
            if (now - lastShortPressReleaseTime < 320) {
              currentEmotion = EMO_IN_LOVE;
              inLoveEndTime = now + 6500;
              isBlinking = false;
              lastShortPressReleaseTime = 0;
            } else {
              lastShortPressReleaseTime = now;
              if (currentEmotion == EMO_IN_LOVE) {
                currentEmotion = (activeBagCount > 0) ? activeBag[currentBagIndex] : EMO_NORMAL;
              } else if (activeBagCount > 0) {
                currentBagIndex = (currentBagIndex + 1) % activeBagCount;
                currentEmotion = activeBag[currentBagIndex];
                nextEmotionChange = now + EMOTION_DURATION;
              }
              isBlinking = true;
              blinkStart = now;
            }
          } else if (currentMode == MODE_MAIN_MENU) {
            selectedMainMenuIndex = (selectedMainMenuIndex + 1) % MAIN_MENU_COUNT;
          } else if (currentMode == MODE_EMOTION_MENU) {
            selectedEmotionMenuIndex = (selectedEmotionMenuIndex + 1) % EMOTION_MENU_COUNT;
          } else if (currentMode == MODE_GAMES_MENU) {
            selectedGamesMenuIndex = (selectedGamesMenuIndex + 1) % GAMES_MENU_COUNT;
          } else if (currentMode == MODE_FISH) {
            fishFeedRequested = true; // Gölete Yem At & Dalga Yay
          } else if (currentMode == MODE_CHANCE_MENU) {
            selectedChanceMenuIndex = (selectedChanceMenuIndex + 1) % CHANCE_MENU_COUNT;
          } else if (currentMode == MODE_BT_MENU) {
            selectedBtMenuIndex = (selectedBtMenuIndex + 1) % BT_MENU_COUNT;
          } else if (currentMode == MODE_CLOCK) {
            currentMode = MODE_MAIN_MENU;
          } else if (currentMode == MODE_CAMERA) {
            triggerCameraShot();
          } else if (currentMode == MODE_REELS) {
            triggerReelsScroll();
          } else if (currentMode == MODE_STOPWATCH) {
            if (swState == SW_STOPPED) {
              swState = SW_RUNNING;
              swStartMillis = now;
            } else if (swState == SW_RUNNING) {
              swElapsedMillis += (now - swStartMillis);
              swState = SW_PAUSED;
            } else if (swState == SW_PAUSED) {
              swElapsedMillis = 0;
              swState = SW_STOPPED;
            }
          } else if (currentMode == MODE_DINO) {
            dinoJumpRequested = true;
          } else if (currentMode == MODE_FLAPPY) {
            flappyFlapRequested = true;
          } else if (currentMode == MODE_PONG) {
            if (pongState == PONG_PLAYING) {
              pongPaddleVy = -pongPaddleVy;
            } else if (now - pongGameOverTime > 300) {
              resetPongGame();
            }
          } else if (currentMode == MODE_REACTION) {
            if (reactState == REACT_IDLE) {
              startReactionTest();
            } else if (reactState == REACT_WAITING) {
              reactState = REACT_EARLY;
            } else if (reactState == REACT_READY) {
              reactionResultMs = now - reactStartTime;
              reactState = REACT_RESULT;
            } else if (reactState == REACT_RESULT || reactState == REACT_EARLY) {
              startReactionTest();
            }
          } else if (currentMode == MODE_STACK) {
            stackDropRequested = true;
          } else if (currentMode == MODE_LOCK) {
            lockTapRequested = true;
          } else if (currentMode == MODE_LANE) {
            laneToggleRequested = true;
          } else if (currentMode == MODE_SPACE) {
            spaceShootRequested = true;
          } else if (currentMode == MODE_SNAKE) {
            snakeTurnRequested = true;
          } else if (currentMode == MODE_GEODASH) {
            if (geoState == GEO_DIFF_SELECT) {
              selectedGeoDiffMenuIndex = (selectedGeoDiffMenuIndex + 1) % 5;
            } else if (geoState == GEO_PLAYING) {
              geoJumpRequested = true;
            } else if (geoState == GEO_OVER) {
              resetGeoGame();
            }
          } else if (currentMode == MODE_COIN || currentMode == MODE_DICE || currentMode == MODE_8BALL) {
            actionTriggered = true;
          }
        }
      }
    }
  }

  // UZUN BASIŞ EYLEMLERİ (>550 ms)
  if (stableState == LOW && !isLongPressHandled) {
    if (now - pressStartTime >= LONG_PRESS_TIME) {
      isLongPressHandled = true;

      if (notifActive) {
        notifActive = false;
        return;
      }

      if (currentMode == MODE_BUDDY) {
        currentMode = MODE_MAIN_MENU;
        selectedMainMenuIndex = 0;
      } 
      else if (currentMode == MODE_MAIN_MENU) {
        switch (selectedMainMenuIndex) {
          case 0: currentMode = MODE_BUDDY; break;
          case 1: currentMode = MODE_EMOTION_MENU; selectedEmotionMenuIndex = 0; break;
          case 2: currentMode = MODE_GAMES_MENU; selectedGamesMenuIndex = 0; break;
          case 3: initFishPond(); currentMode = MODE_FISH; break; // BALIK MODU
          case 4: currentMode = MODE_CLOCK; break;
          case 5: currentMode = MODE_CAMERA; break;
          case 6: currentMode = MODE_REELS; break;
          case 7: currentMode = MODE_STOPWATCH; break;
          case 8: currentMode = MODE_FLASHLIGHT; break;
          case 9: currentMode = MODE_CHANCE_MENU; selectedChanceMenuIndex = 0; break;
          case 10: currentMode = MODE_BT_MENU; selectedBtMenuIndex = 0; break;
        }
      } 
      else if (currentMode == MODE_EMOTION_MENU) {
        if (selectedEmotionMenuIndex == 13) {
          currentMode = MODE_MAIN_MENU;
          selectedMainMenuIndex = 1;
        } else if (selectedEmotionMenuIndex == 12) {
          showBootScreen = !showBootScreen;
          prefs.putBool("boot_scr", showBootScreen);
          triggerNotificationPopup("ACILIS EKRANI", showBootScreen ? "ACIK" : "KAPALI");
        } else {
          int enabledCount = 0;
          for (int i = 0; i < REGULAR_EMOTION_COUNT; i++) {
            if (emotionEnabled[i]) enabledCount++;
          }

          if (emotionEnabled[selectedEmotionMenuIndex] && enabledCount <= 1) {
            triggerNotificationPopup("UYARI", "En az 1 duygu");
          } else {
            emotionEnabled[selectedEmotionMenuIndex] = !emotionEnabled[selectedEmotionMenuIndex];
            
            char key[8];
            snprintf(key, sizeof(key), "e_%d", selectedEmotionMenuIndex);
            prefs.putBool(key, emotionEnabled[selectedEmotionMenuIndex]);

            rebuildAndShuffleEmotionBag();
          }
        }
      }
      else if (currentMode == MODE_GAMES_MENU) {
        if (selectedGamesMenuIndex == 0) {
          resetDinoGame(); currentMode = MODE_DINO;
        } else if (selectedGamesMenuIndex == 1) {
          resetFlappyGame(); currentMode = MODE_FLAPPY;
        } else if (selectedGamesMenuIndex == 2) {
          resetPongGame(); currentMode = MODE_PONG;
        } else if (selectedGamesMenuIndex == 3) {
          reactState = REACT_IDLE; currentMode = MODE_REACTION;
        } else if (selectedGamesMenuIndex == 4) {
          resetStackGame(); currentMode = MODE_STACK;
        } else if (selectedGamesMenuIndex == 5) {
          resetLockGame(); currentMode = MODE_LOCK;
        } else if (selectedGamesMenuIndex == 6) {
          resetLaneGame(); currentMode = MODE_LANE;
        } else if (selectedGamesMenuIndex == 7) {
          resetSpaceGame(); currentMode = MODE_SPACE;
        } else if (selectedGamesMenuIndex == 8) {
          resetSnakeGame(); currentMode = MODE_SNAKE;
        } else if (selectedGamesMenuIndex == 9) {
          geoState = GEO_DIFF_SELECT;
          selectedGeoDiffMenuIndex = 0;
          currentMode = MODE_GEODASH;
        } else if (selectedGamesMenuIndex == 10) {
          currentMode = MODE_MAIN_MENU;
          selectedMainMenuIndex = 2;
        }
      } 
      else if (currentMode == MODE_GEODASH) {
        if (geoState == GEO_DIFF_SELECT) {
          if (selectedGeoDiffMenuIndex == 4) {
            currentMode = MODE_GAMES_MENU;
            selectedGamesMenuIndex = 9;
          } else {
            selectedGeoDiff = selectedGeoDiffMenuIndex;
            resetGeoGame();
          }
        } else {
          geoState = GEO_DIFF_SELECT;
        }
      }
      else if (currentMode == MODE_FISH) {
        currentMode = MODE_MAIN_MENU;
        selectedMainMenuIndex = 3;
      }
      else if (currentMode == MODE_CHANCE_MENU) {
        if (selectedChanceMenuIndex == 0) {
          currentMode = MODE_COIN; startCoinFlip();
        } else if (selectedChanceMenuIndex == 1) {
          currentMode = MODE_DICE; startDiceRoll();
        } else if (selectedChanceMenuIndex == 2) {
          currentMode = MODE_8BALL; startBallShake();
        } else if (selectedChanceMenuIndex == 3) {
          currentMode = MODE_MAIN_MENU;
          selectedMainMenuIndex = 9;
        }
      }
      else if (currentMode == MODE_BT_MENU) {
        if (selectedBtMenuIndex == 0) {
          setBluetoothPower(!btEnabled);
        } else if (selectedBtMenuIndex == 1) {
          notifEnabled = !notifEnabled;
          prefs.putBool("notif_en", notifEnabled);
        } else if (selectedBtMenuIndex == 2) {
          currentMode = MODE_MAIN_MENU;
          selectedMainMenuIndex = 10;
        }
      }
      else if (currentMode == MODE_CLOCK || currentMode == MODE_CAMERA || 
               currentMode == MODE_REELS || currentMode == MODE_STOPWATCH || 
               currentMode == MODE_FLASHLIGHT) {
        currentMode = MODE_MAIN_MENU;
      } 
      else if (currentMode == MODE_DINO || currentMode == MODE_FLAPPY || 
               currentMode == MODE_PONG || currentMode == MODE_REACTION ||
               currentMode == MODE_STACK || currentMode == MODE_LOCK ||
               currentMode == MODE_LANE || currentMode == MODE_SPACE ||
               currentMode == MODE_SNAKE) {
        currentMode = MODE_GAMES_MENU;
      }
      else if (currentMode == MODE_COIN || currentMode == MODE_DICE || currentMode == MODE_8BALL) {
        currentMode = MODE_CHANCE_MENU;
      }
    }
  }

  lastRawState = rawState;
}

// ==========================================
//                  SETUP
// ==========================================
void setup() {
  Wire.begin(OLED_SDA, OLED_SCL);
  Wire.setClock(400000);
  Wire.setTimeOut(30);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  delay(150);

  stableState = digitalRead(BUTTON_PIN);
  lastRawState = stableState;
  isLongPressHandled = true;

  setupClockFromCompile();

  prefs.begin("buddy", false);
  dinoHighScore   = prefs.getInt("dino_hi", 0);
  flappyHighScore = prefs.getInt("flappy_hi", 0);
  pongHighScore   = prefs.getInt("pong_hi", 0);
  stackHighScore  = prefs.getInt("stack_hi", 0);
  lockHighScore   = prefs.getInt("lock_hi", 0);
  laneHighScore   = prefs.getInt("lane_hi", 0);
  spaceHighScore  = prefs.getInt("space_hi", 0);
  snakeHighScore  = prefs.getInt("snake_hi", 0);

  for (int i = 0; i < 4; i++) {
    char key[12];
    snprintf(key, sizeof(key), "geo_hi_%d", i);
    geoHighScores[i] = prefs.getInt(key, 0);
  }

  btEnabled       = prefs.getBool("bt_en", true);
  notifEnabled    = prefs.getBool("notif_en", true);
  showBootScreen  = prefs.getBool("boot_scr", true);

  for (int i = 0; i < REGULAR_EMOTION_COUNT; i++) {
    char key[8];
    snprintf(key, sizeof(key), "e_%d", i);
    emotionEnabled[i] = prefs.getBool(key, true);
  }

  rebuildAndShuffleEmotionBag();
  nextEmotionChange = millis() + EMOTION_DURATION;

  oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
  oled.clearDisplay();
  oled.display();

  if (showBootScreen) {
    displayBootScreen();
  }

  NimBLEDevice::init("BUDDY");
  NimBLEDevice::setPower(ESP_PWR_LVL_N3);
  NimBLEDevice::setSecurityAuth(true, true, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);

  NimBLEServer* pServer = NimBLEDevice::createServer();
  pServer->setCallbacks(new ServerCallbacks());

  NimBLEService* pUartService = pServer->createService(UART_SERVICE_UUID);
  NimBLECharacteristic* pRxChar = pUartService->createCharacteristic(
    UART_CHAR_RX,
    NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR
  );
  pRxChar->setCallbacks(new AndroidUARTCallbacks());
  pUartService->start();

  pHid = new NimBLEHIDDevice(pServer);
  pHid->setReportMap((uint8_t*)hidReportMap, sizeof(hidReportMap));
  pHid->setHidInfo(0x00, 0x01);
  pHidInput = pHid->getInputReport(1);
  pHidMouse = pHid->getInputReport(2);
  pHid->startServices();

  NimBLEAdvertising* pAdv = NimBLEDevice::getAdvertising();
  NimBLEAdvertisementData advData;
  advData.setFlags(0x06);
  advData.setAppearance(0x03C0);
  advData.addServiceUUID(NimBLEUUID((uint16_t)0x1812));
  advData.setName("BUDDY");
  pAdv->setAdvertisementData(advData);

  NimBLEAdvertisementData scanData;
  scanData.addServiceUUID(ANCS_SERVICE_UUID);
  scanData.addServiceUUID(NimBLEUUID(UART_SERVICE_UUID));
  pAdv->setScanResponseData(scanData);

  pAdv->enableScanResponse(true);

  if (btEnabled) {
    pAdv->start();
  }

  currentMode = MODE_BUDDY;
}

// ==========================================
//                  LOOP
// ==========================================
void loop() {
  uint32_t frameStart = millis();

  handleButton();

  oled.clearDisplay();

  switch (currentMode) {
    case MODE_BUDDY:
      drawBuddyEyes();
      break;
    case MODE_MAIN_MENU:
      drawGenericMenu("BUDDY", mainMenuItems, MAIN_MENU_COUNT, selectedMainMenuIndex);
      break;
    case MODE_EMOTION_MENU:
      drawEmotionMenu();
      break;
    case MODE_GAMES_MENU:
      drawGenericMenu("OYUNLAR", gamesMenuItems, GAMES_MENU_COUNT, selectedGamesMenuIndex);
      break;
    case MODE_FISH:
      updateFishPond();
      break;
    case MODE_CHANCE_MENU:
      drawGenericMenu("SANS MODU", chanceMenuItems, CHANCE_MENU_COUNT, selectedChanceMenuIndex);
      break;
    case MODE_BT_MENU:
      drawBtMenu();
      break;
    case MODE_CLOCK:
      drawClockPage();
      break;
    case MODE_CAMERA:
      drawCameraPage();
      break;
    case MODE_REELS:
      drawReelsPage();
      break;
    case MODE_STOPWATCH:
      drawStopwatchPage();
      break;
    case MODE_FLASHLIGHT:
      drawFlashlightPage();
      break;
    case MODE_DINO:
      updateDinoGame();
      break;
    case MODE_FLAPPY:
      updateFlappyGame();
      break;
    case MODE_PONG:
      updatePongGame();
      break;
    case MODE_REACTION:
      updateReactionTest();
      break;
    case MODE_STACK:
      updateStackGame();
      break;
    case MODE_LOCK:
      updateLockGame();
      break;
    case MODE_LANE:
      updateLaneGame();
      break;
    case MODE_SPACE:
      updateSpaceGame();
      break;
    case MODE_SNAKE:
      updateSnakeGame();
      break;
    case MODE_GEODASH:
      updateGeoGame();
      break;
    case MODE_COIN:
      updateCoinFlip();
      break;
    case MODE_DICE:
      updateDice();
      break;
    case MODE_8BALL:
      updateMagic8Ball();
      break;
  }

  drawNotificationOverlay();

  oled.display();

  int elapsed = millis() - frameStart;
  if (elapsed < 28) {
    delay(28 - elapsed);
  }
}