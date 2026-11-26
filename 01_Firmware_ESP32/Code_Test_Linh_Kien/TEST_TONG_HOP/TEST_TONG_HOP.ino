/**
 * ============================================================
 *  TEST TỔNG HỢP — TẤT CẢ THIẾT BỊ
 *  Dự án   : Electrical Cabinet Monitor
 *  Board   : ESP32 DevKit V1
 * ============================================================
 *  THIẾT BỊ TEST:
 *    [1] Màn hình  ST7735S  — GPIO 5/16/17/18/23
 *    [2] Nhiệt/Ẩm  DHT22   — GPIO 4
 *    [3] Nhiệt độ  DS18B20 — GPIO 15
 *    [4] Khí Gas   MQ-2    — GPIO 34 (AO) / GPIO 13 (DO)
 *    [5] Nút nhấn  BTN1~4  — GPIO 25/26/27/14
 *    [6] Còi       COI1    — GPIO 12
 * ============================================================
 */

#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <DHT.h>
#include <SPI.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// ============================================================
// KHAI BÁO CHÂN
// ============================================================

#define TFT_CS    5
#define TFT_RST   17
#define TFT_DC    16

#define DHT_PIN   4
#define DHT_TYPE  DHT22

#define DS_PIN    15

#define MQ2_AO    34
#define MQ2_DO    13

#define BTN1      25
#define BTN2      26
#define BTN3      27
#define BTN4      14

#define COI1      12

// ============================================================
// KHỞI TẠO ĐỐI TƯỢNG
// ============================================================

Adafruit_ST7735   tft      = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);
DHT               dht(DHT_PIN, DHT_TYPE);
OneWire           wire(DS_PIN);
DallasTemperature ds(&wire);

// ============================================================
// BIẾN TOÀN CỤC
// ============================================================

uint32_t lastSensorRead = 0;
#define SENSOR_INTERVAL 2000   // ms

// Lưu trạng thái nút để hiển thị
bool btnState[4] = {false, false, false, false};

// ============================================================
// TIỆN ÍCH
// ============================================================

void bip(uint8_t pin, int lan, int ms) {
  for (int i = 0; i < lan; i++) {
    digitalWrite(pin, HIGH); delay(ms);
    digitalWrite(pin, LOW);
    if (i < lan - 1) delay(80);
  }
}

// Đọc nút nhấn có chống rung và chờ nhả nút
bool docNut(uint8_t pin) {
  if (digitalRead(pin) == LOW) {
    delay(50);
    if (digitalRead(pin) == LOW) {
      while (digitalRead(pin) == LOW); // Chờ nhả nút
      delay(20);
      return true;
    }
  }
  return false;
}

// ============================================================
// VẼ LAYOUT MÀN HÌNH CHÍNH
// ============================================================

void veLayout() {
  tft.fillScreen(ST77XX_BLACK);

  // --- Tiêu đề ---
  tft.fillRect(0, 0, tft.width(), 14, 0x0010); // Nền xanh đậm
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(4, 4);
  tft.print("  CABINET TEST v1.0  ");

  // --- Đường kẻ ---
  tft.drawFastHLine(0, 15, tft.width(), ST77XX_WHITE);
  tft.drawFastHLine(0, 86, tft.width(), 0x528A); // Xám

  // --- Label cảm biến ---
  tft.setTextColor(0x7BEF); // Xám sáng
  tft.setCursor(2, 19);  tft.print("DHT22  T:");
  tft.setCursor(2, 31);  tft.print("       H:");
  tft.setCursor(2, 43);  tft.print("DS18B20:");
  tft.setCursor(2, 55);  tft.print("MQ2 ADC:");
  tft.setCursor(2, 67);  tft.print("MQ2 ALT:");
  tft.setCursor(2, 78);  tft.print("STATUS :");

  // --- Label nút & còi ---
  tft.setTextColor(0x7BEF);
  tft.setCursor(2, 90);  tft.print("BTN: 1    2    3    4");
  tft.setCursor(2, 107); tft.print("COI: 1         2");
}

// ============================================================
// CẬP NHẬT GIÁ TRỊ CẢM BIẾN LÊN MÀN HÌNH
// ============================================================

void capNhatCamBien(float dhtT, float dhtH, float dsT,
                    int mq2Adc, bool mq2Alert) {
  tft.fillRect(74, 18, 86, 68, ST77XX_BLACK);

  // DHT22 Nhiệt độ
  tft.setTextSize(1);
  if (!isnan(dhtT)) {
    tft.setTextColor(ST77XX_GREEN);
    tft.setCursor(74, 19);
    tft.printf("%.1f C", dhtT);
  } else {
    tft.setTextColor(ST77XX_RED);
    tft.setCursor(74, 19);
    tft.print("ERROR");
  }

  // DHT22 Độ ẩm
  if (!isnan(dhtH)) {
    tft.setTextColor(ST77XX_CYAN);
    tft.setCursor(74, 31);
    tft.printf("%.1f %%", dhtH);
  } else {
    tft.setTextColor(ST77XX_RED);
    tft.setCursor(74, 31);
    tft.print("ERROR");
  }

  // DS18B20
  if (dsT != DEVICE_DISCONNECTED_C) {
    tft.setTextColor(ST77XX_YELLOW);
    tft.setCursor(74, 43);
    tft.printf("%.2f C", dsT);
  } else {
    tft.setTextColor(ST77XX_RED);
    tft.setCursor(74, 43);
    tft.print("N/C");
  }

  // MQ-2 ADC
  tft.setTextColor(mq2Adc > 1500 ? ST77XX_RED : ST77XX_WHITE);
  tft.setCursor(74, 55);
  tft.printf("%4d", mq2Adc);

  // MQ-2 Alert
  tft.setCursor(74, 67);
  if (mq2Alert) {
    tft.setTextColor(ST77XX_RED);
    tft.print("!! GAS !!");
  } else {
    tft.setTextColor(ST77XX_GREEN);
    tft.print("NORMAL  ");
  }

  // Status tổng
  tft.fillRect(74, 77, 86, 9, ST77XX_BLACK);
  bool canhBao = isnan(dhtT) || isnan(dhtH) ||
                 dsT == DEVICE_DISCONNECTED_C ||
                 mq2Adc > 1800 || mq2Alert;
  tft.setCursor(74, 78);
  if (canhBao) {
    tft.setTextColor(ST77XX_RED);
    tft.print("CANH BAO!");
  } else {
    tft.setTextColor(ST77XX_GREEN);
    tft.print("OK      ");
  }
}

// ============================================================
// CẬP NHẬT TRẠNG THÁI NÚT & CÒI LÊN MÀN HÌNH
// ============================================================

void capNhatNutCoi(bool b1, bool b2, bool b3, bool b4,
                   bool c1, bool c2) {
  tft.setTextSize(1);
  uint16_t mauBat  = ST77XX_YELLOW;
  uint16_t mauTat  = 0x528A; // Xám

  // BTN1
  tft.fillRoundRect(28, 89, 22, 11, 2, b1 ? mauBat : mauTat);
  tft.setTextColor(ST77XX_BLACK);
  tft.setCursor(31, 91); tft.print(b1 ? "ON" : "--");

  // BTN2
  tft.fillRoundRect(56, 89, 22, 11, 2, b2 ? mauBat : mauTat);
  tft.setCursor(59, 91); tft.print(b2 ? "ON" : "--");

  // BTN3
  tft.fillRoundRect(84, 89, 22, 11, 2, b3 ? mauBat : mauTat);
  tft.setCursor(87, 91); tft.print(b3 ? "ON" : "--");

  // BTN4
  tft.fillRoundRect(112, 89, 22, 11, 2, b4 ? mauBat : mauTat);
  tft.setCursor(115, 91); tft.print(b4 ? "ON" : "--");

  // Hàng còi COI
  tft.fillRoundRect(28, 105, 40, 11, 2, c1 ? ST77XX_RED : mauTat);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(33, 107); tft.print(c1 ? "BEEP!" : " OFF ");

  tft.fillRoundRect(90, 105, 40, 11, 2, c2 ? ST77XX_RED : mauTat);
  tft.setCursor(95, 107); tft.print(c2 ? "BEEP!" : " OFF ");
}

// ============================================================
// IN LOG SERIAL ĐẦY ĐỦ
// ============================================================

void inSerial(float dhtT, float dhtH, float dsT,
              int mq2Adc, bool mq2Alert,
              bool b1, bool b2, bool b3, bool b4) {
  Serial.println("===========================================");
  Serial.printf("[DHT22]   Nhiet do : %.1f C\n",  dhtT);
  Serial.printf("[DHT22]   Do am    : %.1f %%\n", dhtH);
  if (dsT != DEVICE_DISCONNECTED_C)
    Serial.printf("[DS18B20] Nhiet do : %.2f C\n", dsT);
  else
    Serial.println("[DS18B20] Khong ket noi!");
  Serial.printf("[MQ-2]    ADC      : %d\n",       mq2Adc);
  Serial.printf("[MQ-2]    Canh bao : %s\n",       mq2Alert ? "!! GAS !!" : "NORMAL");
  Serial.printf("[BUTTON]  B1:%s B2:%s B3:%s B4:%s\n",
                b1?"ON":"--", b2?"ON":"--",
                b3?"ON":"--", b4?"ON":"--");
  Serial.println("===========================================");
}

// ============================================================
// TỰ TEST KHI KHỞI ĐỘNG (STARTUP SELF TEST)
// ============================================================

void selfTest() {
  Serial.println("\n========== STARTUP SELF TEST ==========");

  // --- Màn hình ---
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(2, 2);
  tft.print("[SELF TEST]");

  auto inDong = [&](uint8_t y, const char* ten, bool ok, const char* chi = "") {
    tft.setCursor(2, y);
    tft.setTextColor(ST77XX_WHITE);
    tft.print(ten);
    tft.setCursor(90, y);
    if (ok) { tft.setTextColor(ST77XX_GREEN); tft.print("OK"); }
    else     { tft.setTextColor(ST77XX_RED);   tft.print("FAIL"); }
    if (strlen(chi) > 0) {
      tft.setTextColor(ST77XX_YELLOW);
      tft.setCursor(104, y);
      tft.print(chi);
    }
    delay(300);
  };

  // Test màn hình (đang hiển thị = OK)
  inDong(14, "Man hinh ST7735S", true);
  Serial.println("[OK] Man hinh ST7735S");

  // Test DHT22
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  bool dhtOk = !isnan(t) && !isnan(h);
  inDong(26, "Nhiet/Am DHT22", dhtOk);
  if (dhtOk) Serial.printf("[OK] DHT22 — T:%.1f H:%.1f\n", t, h);
  else        Serial.println("[FAIL] DHT22 — Khong doc duoc!");

  // Test DS18B20
  ds.requestTemperatures();
  float d = ds.getTempCByIndex(0);
  bool dsOk = (d != DEVICE_DISCONNECTED_C);
  inDong(38, "Nhiet DS18B20", dsOk);
  if (dsOk) Serial.printf("[OK] DS18B20 — T:%.2f C\n", d);
  else       Serial.println("[FAIL] DS18B20 — Khong ket noi!");

  // Test MQ-2
  int adc = analogRead(MQ2_AO);
  bool mqOk = (adc > 0);
  char adcStr[8]; sprintf(adcStr, "%d", adc);
  inDong(50, "Khi Gas MQ-2", mqOk, adcStr);
  Serial.printf("[%s] MQ-2 ADC: %d\n", mqOk?"OK":"FAIL", adc);

  // Test nút nhấn
  inDong(62, "Nut nhan BTN1~4", true);
  Serial.println("[OK] Nut nhan — test thu cong khi chay chinh");

  // Test còi COI1
  tft.setCursor(2, 74); tft.setTextColor(ST77XX_WHITE); tft.print("Coi (GPIO12)");
  tft.setCursor(90, 74); tft.setTextColor(ST77XX_YELLOW); tft.print("BIP..");
  bip(COI1, 2, 120);
  tft.fillRect(90, 74, 50, 8, ST77XX_BLACK);
  tft.setCursor(90, 74); tft.setTextColor(ST77XX_GREEN); tft.print("OK");
  Serial.println("[OK] Coi (GPIO12) — da bip");
  delay(200);

  // Tổng kết
  bool tatCaOk = dhtOk && dsOk && mqOk;
  tft.drawFastHLine(0, 98, tft.width(), ST77XX_WHITE);
  tft.setCursor(2, 102);
  if (tatCaOk) {
    tft.setTextColor(ST77XX_GREEN);
    tft.print(">>> TAT CA OK! <<<");
    Serial.println("[OK] SELF TEST PASS — Bat dau chay chinh!");
    bip(COI1, 1, 300);
  } else {
    tft.setTextColor(ST77XX_RED);
    tft.print(">>> CO LOI! Kiem tra lai");
    Serial.println("[!!] SELF TEST FAIL — Kiem tra ket noi!");
    bip(COI1, 5, 80);
  }

  delay(2500);
}

// ============================================================
// SETUP
// ============================================================

void setup() {
  Serial.begin(115200);
  delay(300);

  // GPIO
  pinMode(BTN1, INPUT_PULLUP);
  pinMode(BTN2, INPUT_PULLUP);
  pinMode(BTN3, INPUT_PULLUP);
  pinMode(BTN4, INPUT_PULLUP);
  pinMode(COI1, OUTPUT); digitalWrite(COI1, LOW);
  pinMode(MQ2_DO, INPUT);

  // Màn hình
  tft.initR(INITR_BLACKTAB);  // Đổi sang INITR_GREENTAB nếu màu sai
  tft.setRotation(1);
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextWrap(false);

  // Cảm biến
  dht.begin();
  ds.begin();
  Serial.printf("[DS18B20] Tim thay %d cam bien\n", ds.getDeviceCount());

  // Self test
  selfTest();

  // Vẽ layout chính
  veLayout();
  capNhatNutCoi(false, false, false, false, false, false);
}

// ============================================================
// LOOP
// ============================================================

void loop() {

  // ---- ĐỌC CẢM BIẾN MỖI 2 GIÂY ----
  if (millis() - lastSensorRead >= SENSOR_INTERVAL) {
    lastSensorRead = millis();

    float dhtT  = dht.readTemperature();
    float dhtH  = dht.readHumidity();
    ds.requestTemperatures();
    float dsT   = ds.getTempCByIndex(0);
    int   mq2V  = analogRead(MQ2_AO);
    bool  mq2Al = (digitalRead(MQ2_DO) == LOW);

    capNhatCamBien(dhtT, dhtH, dsT, mq2V, mq2Al);
    inSerial(dhtT, dhtH, dsT, mq2V, mq2Al,
             btnState[0], btnState[1], btnState[2], btnState[3]);

    // Tự động cảnh báo còi khi gas vượt ngưỡng
    if (mq2V > 1800 || mq2Al) {
      bip(COI1, 3, 150);
    }
  }

  // ---- ĐỌC NÚT NHẤN ----
  bool b1 = docNut(BTN1);
  bool b2 = docNut(BTN2);
  bool b3 = docNut(BTN3);
  bool b4 = docNut(BTN4);
  bool c1 = false, c2 = false;

  if (b1) {
    btnState[0] = !btnState[0];
    Serial.println("[BTN1] Nhan! -> Coi bip ngan");
    c1 = true;
    bip(COI1, 1, 150);
  }
  if (b2) {
    btnState[1] = !btnState[1];
    Serial.println("[BTN2] Nhan! -> Coi 2 bip ngan");
    c1 = true;
    bip(COI1, 2, 150);
  }
  if (b3) {
    btnState[2] = !btnState[2];
    Serial.println("[BTN3] Nhan! -> Coi bip dai");
    c1 = true;
    bip(COI1, 1, 600);
  }
  if (b4) {
    btnState[3] = !btnState[3];
    Serial.println("[BTN4] Nhan! -> Coi 2 bip dai");
    c1 = true;
    bip(COI1, 2, 300);
  }

  // Cập nhật trạng thái nút/còi lên màn hình khi có thay đổi
  if (b1 || b2 || b3 || b4) {
    capNhatNutCoi(btnState[0], btnState[1],
                  btnState[2], btnState[3], c1, c2);
    // Tắt chỉ báo còi sau 500ms
    delay(500);
    capNhatNutCoi(btnState[0], btnState[1],
                  btnState[2], btnState[3], false, false);
  }
}
