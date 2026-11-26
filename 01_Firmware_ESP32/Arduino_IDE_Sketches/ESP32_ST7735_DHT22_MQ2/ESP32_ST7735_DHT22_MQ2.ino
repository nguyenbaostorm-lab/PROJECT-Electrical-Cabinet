/**
 * PROJECT: Electrical Cabinet Monitor
 * Board:   ESP32 DevKit V1
 * Devices: ST7735S TFT (128x160), DHT22, MQ-2, DS18B20, 4x Push Button, Buzzer
 *
 * === PHÂN BỐ CHÂN ===
 *  ST7735S : CS=5, RST=17, DC=16, SCK=18, MOSI=23
 *  DHT22   : DATA=4
 *  MQ-2    : AO=34, DO=13
 *  DS18B20 : DQ=15  (+pullup 4.7kΩ lên 3.3V)
 *  BTN1~4  : GPIO25, GPIO26, GPIO27, GPIO14  (INPUT_PULLUP, cực kia nối GND)
 *  Buzzer  : GPIO12 (qua transistor NPN nếu còi >30mA)
 */

#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include <DHT.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// ===================================================================
// PHẦN 1: CẤU HÌNH CHÂN
// ===================================================================

// --- Màn hình ST7735S (SPI phần cứng VSPI) ---
#define TFT_CS    5
#define TFT_RST   17
#define TFT_DC    16
// SCK=18, MOSI=23 — tự động dùng bởi VSPI

// --- DHT22 ---
#define DHTPIN    4
#define DHTTYPE   DHT22

// --- MQ-2 ---
#define MQ2_AO_PIN  34
#define MQ2_DO_PIN  13

// --- DS18B20 ---
#define DS18B20_PIN 15   // 1-Wire Data (cần trở 4.7kΩ lên 3.3V)

// --- 4 Nút nhấn (INPUT_PULLUP: nhấn = LOW) ---
#define BTN1_PIN  25
#define BTN2_PIN  26
#define BTN3_PIN  27
#define BTN4_PIN  14

// --- Còi Buzzer ---
#define BUZZER1_PIN 12   // Còi — qua transistor NPN nếu còi >30mA

// ===================================================================
// PHẦN 2: KHỞI TẠO ĐỐI TƯỢNG
// ===================================================================

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);
DHT dht(DHTPIN, DHTTYPE);
OneWire oneWire(DS18B20_PIN);
DallasTemperature ds18b20(&oneWire);

// ===================================================================
// PHẦN 3: BIẾN TRẠNG THÁI NÚT NHẤN (DEBOUNCE)
// ===================================================================

// Thời gian debounce (ms)
#define DEBOUNCE_MS 50

struct Button {
  uint8_t  pin;
  bool     lastState;      // Trạng thái lần đọc trước
  bool     stableState;    // Trạng thái ổn định sau debounce
  uint32_t lastChangeMs;   // Thời điểm thay đổi lần cuối
  bool     pressed;        // Cờ: vừa nhấn (edge trigger, chỉ bật 1 chu kỳ)
};

Button buttons[4] = {
  {BTN1_PIN, HIGH, HIGH, 0, false},
  {BTN2_PIN, HIGH, HIGH, 0, false},
  {BTN3_PIN, HIGH, HIGH, 0, false},
  {BTN4_PIN, HIGH, HIGH, 0, false},
};

// ===================================================================
// PHẦN 4: PROTOTYPE HÀM
// ===================================================================

void readButtons();
void handleButtonActions();
void buzzBeep(int buzzerPin, int times, int durationMs);
void drawScreen(float dhtTemp, float dhtHum, float dsTemp, int gasValue, int gasAlert);

// ===================================================================
// PHẦN 5: SETUP
// ===================================================================

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n[SYSTEM] Starting Electrical Cabinet Monitor v2...");

  // --- Khởi động DHT22 ---
  dht.begin();

  // --- Khởi động DS18B20 ---
  ds18b20.begin();
  Serial.printf("[DS18B20] Found %d device(s) on bus.\n", ds18b20.getDeviceCount());

  // --- Nút nhấn ---
  pinMode(BTN1_PIN, INPUT_PULLUP);
  pinMode(BTN2_PIN, INPUT_PULLUP);
  pinMode(BTN3_PIN, INPUT_PULLUP);
  pinMode(BTN4_PIN, INPUT_PULLUP);

  // --- Còi ---
  pinMode(BUZZER1_PIN, OUTPUT);
  digitalWrite(BUZZER1_PIN, LOW);

  // --- MQ-2 Digital ---
  pinMode(MQ2_DO_PIN, INPUT);

  // --- Màn hình ST7735S ---
  tft.initR(INITR_BLACKTAB);  // Đổi thành INITR_GREENTAB / INITR_REDTAB nếu màu sai
  tft.setRotation(1);
  tft.fillScreen(ST77XX_BLACK);

  // Tiêu đề
  tft.setTextWrap(false);
  tft.setTextColor(ST77XX_CYAN);
  tft.setTextSize(1);
  tft.setCursor(5, 5);
  tft.println("  CABINET MONITOR v2  ");
  tft.drawFastHLine(0, 15, tft.width(), ST77XX_WHITE);

  // Bíp 2 lần khi khởi động thành công
  buzzBeep(BUZZER1_PIN, 2, 100);

  Serial.println("[SYSTEM] Setup OK.");
}

// ===================================================================
// PHẦN 6: LOOP
// ===================================================================

void loop() {
  static uint32_t lastSensorMs = 0;

  // --- 6.1. Đọc nút nhấn liên tục (debounce) ---
  readButtons();
  handleButtonActions();

  // --- 6.2. Đọc cảm biến mỗi 2 giây ---
  if (millis() - lastSensorMs >= 2000) {
    lastSensorMs = millis();

    // DHT22
    float dhtTemp = dht.readTemperature();
    float dhtHum  = dht.readHumidity();

    // DS18B20
    ds18b20.requestTemperatures();
    float dsTemp = ds18b20.getTempCByIndex(0);  // Cảm biến đầu tiên trên bus

    // MQ-2
    int gasValue = analogRead(MQ2_AO_PIN);
    int gasAlert = digitalRead(MQ2_DO_PIN);

    // Log Serial
    if (!isnan(dhtTemp) && !isnan(dhtHum)) {
      Serial.printf("[DHT22]   Temp: %.1f C | Hum: %.1f %%\n", dhtTemp, dhtHum);
    } else {
      Serial.println("[DHT22]   ERROR: Failed to read!");
    }
    if (dsTemp != DEVICE_DISCONNECTED_C) {
      Serial.printf("[DS18B20] Temp: %.2f C\n", dsTemp);
    } else {
      Serial.println("[DS18B20] ERROR: Sensor disconnected!");
    }
    Serial.printf("[MQ-2]    ADC: %d | Alert: %s\n",
                  gasValue, (gasAlert == LOW ? "DETECTED!" : "NORMAL"));

    // Còi cảnh báo tự động khi gas vượt ngưỡng
    if (gasValue > 1800 || gasAlert == LOW) {
      buzzBeep(BUZZER1_PIN, 3, 200);  // Còi — 3 tiếng bíp ngắn
    }

    // Cập nhật màn hình
    drawScreen(dhtTemp, dhtHum, dsTemp, gasValue, gasAlert);
  }
}

// ===================================================================
// PHẦN 7: HÀM ĐỌC NÚT NHẤN (DEBOUNCE PHẦN MỀM)
// ===================================================================

void readButtons() {
  uint32_t now = millis();
  for (int i = 0; i < 4; i++) {
    buttons[i].pressed = false;  // Reset cờ mỗi vòng
    bool reading = digitalRead(buttons[i].pin);

    if (reading != buttons[i].lastState) {
      buttons[i].lastChangeMs = now;
      buttons[i].lastState = reading;
    }

    // Xác nhận ổn định sau DEBOUNCE_MS
    if ((now - buttons[i].lastChangeMs) >= DEBOUNCE_MS) {
      if (buttons[i].stableState != reading) {
        buttons[i].stableState = reading;
        // Phát hiện cạnh xuống (nhấn vào)
        if (reading == LOW) {
          buttons[i].pressed = true;
        }
      }
    }
  }
}

// ===================================================================
// PHẦN 8: XỬ LÝ HÀNH ĐỘNG NÚT NHẤN
//   BTN1: Bật/tắt đèn nền màn hình (ví dụ minh họa)
//   BTN2: Test còi — 1 tiếng bíp dài
//   BTN3: In log ra Serial
//   BTN4: Dự phòng / tuỳ chỉnh
// ===================================================================

static bool backlightOn = true;

void handleButtonActions() {
  if (buttons[0].pressed) {  // BTN1 — GPIO25
    Serial.println("[BTN1] Pressed -> Toggle backlight");
    // (Nếu có transistor điều khiển BLK, thêm lệnh digitalWrite ở đây)
    backlightOn = !backlightOn;
    tft.fillScreen(backlightOn ? ST77XX_BLACK : ST77XX_BLACK);
  }

  if (buttons[1].pressed) {  // BTN2 — GPIO26
    Serial.println("[BTN2] Pressed -> Test buzzer");
    buzzBeep(BUZZER1_PIN, 1, 500);  // Còi — 1 tiếng bíp dài
  }

  if (buttons[2].pressed) {  // BTN3 — GPIO27
    Serial.println("[BTN3] Pressed -> Print sensor log to Serial");
    // Đọc nhanh và in ngay lập tức
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    ds18b20.requestTemperatures();
    float d = ds18b20.getTempCByIndex(0);
    int g = analogRead(MQ2_AO_PIN);
    Serial.println("===== MANUAL LOG =====");
    Serial.printf("  DHT22   Temp: %.1f C  Hum: %.1f %%\n", t, h);
    Serial.printf("  DS18B20 Temp: %.2f C\n", d);
    Serial.printf("  MQ-2    ADC:  %d\n", g);
    Serial.println("======================");
  }

  if (buttons[3].pressed) {  // BTN4 — GPIO14
    Serial.println("[BTN4] Pressed -> (Reserved / Custom function)");
    // TODO: thêm chức năng tại đây
  }
}

// ===================================================================
// PHẦN 9: HÀM ĐIỀU KHIỂN CÒI
//   buzzBeep(buzzerPin, times, durationMs)
//   Ví dụ: buzzBeep(BUZZER1_PIN, 3, 200) — Còi 1, bíp 3 lần, mỗi lần 200ms
//          buzzBeep(BUZZER2_PIN, 1, 500) — Còi 2, bíp 1 lần, 500ms
// ===================================================================

void buzzBeep(int buzzerPin, int times, int durationMs) {
  for (int i = 0; i < times; i++) {
    digitalWrite(buzzerPin, HIGH);
    delay(durationMs);
    digitalWrite(buzzerPin, LOW);
    if (i < times - 1) delay(100);  // Khoảng lặng giữa các tiếng bíp
  }
}

// ===================================================================
// PHẦN 10: HÀM VẼ MÀN HÌNH ST7735S
// ===================================================================

void drawScreen(float dhtTemp, float dhtHum, float dsTemp, int gasValue, int gasAlert) {
  // Xóa vùng dữ liệu (giữ tiêu đề)
  tft.fillRect(0, 16, tft.width(), tft.height() - 16, ST77XX_BLACK);

  tft.setTextSize(1);

  // --- Nhiệt độ DHT22 ---
  tft.setCursor(2, 20);
  tft.setTextColor(ST77XX_GREEN);
  tft.print("DHT22  T:");
  if (!isnan(dhtTemp)) tft.printf("%.1fC", dhtTemp);
  else                  tft.print("ERR");

  // --- Độ ẩm DHT22 ---
  tft.setCursor(2, 32);
  tft.setTextColor(ST77XX_CYAN);
  tft.print("       H:");
  if (!isnan(dhtHum)) tft.printf("%.1f%%", dhtHum);
  else                tft.print("ERR");

  // --- Nhiệt độ DS18B20 ---
  tft.setCursor(2, 46);
  tft.setTextColor(ST77XX_YELLOW);
  tft.print("DS18B20:");
  if (dsTemp != DEVICE_DISCONNECTED_C) tft.printf("%.2fC", dsTemp);
  else                                  tft.print("N/C");

  // --- Khí Gas MQ-2 ---
  tft.setCursor(2, 60);
  tft.setTextColor(gasValue > 1500 ? ST77XX_RED : ST77XX_WHITE);
  tft.printf("Gas ADC: %d", gasValue);

  // --- Trạng thái ---
  tft.setCursor(2, 76);
  if (gasValue > 1800 || gasAlert == LOW) {
    tft.setTextColor(ST77XX_RED);
    tft.print("STATUS: !! DANGER !!");
  } else {
    tft.setTextColor(ST77XX_GREEN);
    tft.print("STATUS:  SAFE / OK  ");
  }

  // --- Hướng dẫn nút nhấn ---
  tft.drawFastHLine(0, 90, tft.width(), ST77XX_WHITE);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(1);
  tft.setCursor(2, 94);
  tft.print("B1:Light B2:Buzz");
  tft.setCursor(2, 106);
  tft.print("B3:Log  B4:Custom");
}
