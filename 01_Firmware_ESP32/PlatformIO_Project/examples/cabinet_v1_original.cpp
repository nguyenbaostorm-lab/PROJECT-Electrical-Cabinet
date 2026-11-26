/**
 * =========================================================================
 *   DỰ ÁN: GIÁM SÁT TỦ ĐIỆN HẠ THẾ THÔNG MINH (SMART CABINET MONITOR PRO)
 *   ESP32 DevKit V1 + TFT ST7735S 1.8" (160x128) + PZEM-004T AC 100A + PC SIM
 * =========================================================================
 *   CHỨC NĂNG 4 NÚT NHẤN (LUÔN KÊU BÍP PHẢN HỒI KHI NHẤN):
 *     - BTN 1 (MENU)   : GPIO 14 -> Chuyển 5 trang (Môi trường -> Điện AC -> Cài đặt -> Thống kê -> Test)
 *     - BTN 2 ( - )    : GPIO 27 -> Di chuyển XUỐNG / Giảm giá trị khi đang sửa
 *     - BTN 3 ( + )    : GPIO 25 -> Di chuyển LÊN  / Tăng giá trị khi đang sửa
 *     - BTN 4 (SELECT) : GPIO 26 -> Chọn/Lưu | MUTE ở Dashboard | Reset kWh / MAX
 *
 *   CẢM BIẾN & NGOẠI VI:
 *     - Nhiệt độ & Độ ẩm tủ    : DHT22 (GPIO 4)
 *     - Nhiệt độ dây dẫn       : DS18B20 1-Wire (GPIO 15)
 *     - Cảm biến Khí gas / Khói: MQ-2 (AO GPIO 34, DO GPIO 13)
 *     - Đo điện AC 100A        : PZEM-004T v3.0 (ESP32 RX=GPIO 19 <-> PZEM TX, ESP32 TX=GPIO 33 <-> PZEM RX)
 *     - Còi báo động & Phím    : Còi (GPIO 12)
 * =========================================================================
 */

#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <ESP_Mail_Client.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <DHT.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <PZEM004Tv30.h>

// =========================================================================
// 1. ĐỊNH NGHĨA CHÂN NGOẠI VI
// =========================================================================
#define TFT_CS    5
#define TFT_DC    16
#define TFT_RST   17
#define TFT_MOSI  23
#define TFT_SCLK  18

#define DHT_PIN   4
#define DHT_TYPE  DHT22
#define DS_PIN    15

#define MQ2_AO    34
#define MQ2_DO    13

// PZEM-004T AC 100A (Dùng UART2 - Serial2)
#define PZEM_RX_PIN 19  // Nối vào chân TX của PZEM-004T
#define PZEM_TX_PIN 33  // Nối vào chân RX của PZEM-004T

#define BTN1_PIN  14  // MENU
#define BTN2_PIN  27  // XUỐNG / TRỪ (-)
#define BTN3_PIN  25  // LÊN / CỘNG (+)
#define BTN4_PIN  26  // SELECT

#define COI1_PIN  12

// =========================================================================
// CẤU HÌNH WIFI & CẢNH BÁO GMAIL (THAY THÔNG TIN CỦA BẠN VÀO ĐÂY)
// =========================================================================
#define WIFI_SSID        "TEN_WIFI_CUA_BAN"
#define WIFI_PASS        "MAT_KHAU_WIFI"

#define SMTP_HOST        "smtp.gmail.com"
#define SMTP_PORT        465
#define AUTHOR_EMAIL     "email_gui@gmail.com"
#define AUTHOR_PASSWORD  "xxxx xxxx xxxx xxxx" // App Password 16 ký tự của Google (nếu dùng MK thường Gmail sẽ từ chối)
#define RECIPIENT_EMAIL  "email_nhan@gmail.com"

constexpr uint32_t EMAIL_COOLDOWN_MS = 60000UL; // Giãn cách tối thiểu 60 giây/mail tránh spam

// Bảng màu tương phản cao
#define COL_BG        0x0000
#define COL_CARD_BG   0x0863
#define COL_CARD_BD   0x2A69
#define COL_HDR_DASH  0x0190
#define COL_CYAN      0x07FF
#define COL_GREEN     0x07E0
#define COL_YELLOW    0xFFE0
#define COL_ORANGE    0xFD20
#define COL_RED       0xF800
#define COL_PINK      0xF81F
#define COL_WHITE     0xFFFF
#define COL_GRAY      0x9CF3

// =========================================================================
// 2. KHỞI TẠO ĐỐI TƯỢNG PHẦN CỨNG
// =========================================================================
Adafruit_ST7735   tft      = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);
DHT               dht(DHT_PIN, DHT_TYPE);
OneWire           oneWire(DS_PIN);
DallasTemperature dsSensor(&oneWire);
PZEM004Tv30       pzem(Serial2, PZEM_RX_PIN, PZEM_TX_PIN);
SMTPSession       smtp;

// =========================================================================
// 3. BIẾN TOÀN CỤC & THÔNG SỐ TỦ ĐIỆN
// =========================================================================
constexpr uint32_t SENSOR_INTERVAL = 1500;
uint32_t lastSensorRead = 0;

// Môi trường & An toàn
float g_tempCabinet = 0.0f;
float g_humCabinet  = 0.0f;
float g_tempCable   = 0.0f;
int   g_mq2Adc      = 0;
bool  g_mq2Alert    = false;

// Điện năng AC (PZEM-004T)
float g_pzemV   = NAN;
float g_pzemI   = NAN;
float g_pzemP   = NAN;
float g_pzemE   = NAN;
float g_pzemHz  = NAN;
float g_pzemPF  = NAN;

// Ngưỡng bảo vệ tủ điện
float g_threshCableTemp   = 50.0f; // 35..90 °C (Mặc định 50°C là kêu còi)
float g_threshCabinetTemp = 60.0f; // 30..70 °C (Mặc định 60°C là kêu còi)
int   g_threshGas         = 2200;  // 800..3500 ADC
float g_threshHumidity    = 80.0f; // 50..95 %
bool  g_buzzerMuted       = false;
bool  g_fanActive         = false;

// Thống kê đỉnh
float g_maxTempCabinet = -99.0f;
float g_maxTempCable   = -99.0f;
int   g_maxGasAdc      = 0;
uint32_t g_alarmCount  = 0;
bool  g_wasInAlarm     = false;

// Trạng thái gửi Email chạy nền
volatile bool g_isSendingMail = false;
uint32_t      g_lastEmailMs   = 0;
String        g_pendingSubject;
String        g_pendingBody;

// Quản lý Menu 5 trang:
//   0 = Dashboard Môi Trường (1/5)
//   1 = Điện Năng AC PZEM-004T (2/5)
//   2 = Cài đặt ngưỡng (3/5)
//   3 = Thống kê đỉnh & Uptime (4/5)
//   4 = Test & Điều khiển (5/5)
uint8_t currentMenuPage = 0;
uint8_t settingCursor   = 0;     // 0..4
bool    isEditingValue  = false;
uint8_t testCursor      = 0;     // 0..3

// =========================================================================
// 4. NGUYÊN MẪU HÀM
// =========================================================================
void beepKey(uint8_t btnIdx);
void beepBuzzer(uint8_t pin, int times, int durationMs);
bool readButtonDebounced(uint8_t pin);
void drawCurrentPage();
void drawDashboardUI();
void drawPowerUI();
void drawSettingsUI();
void drawStatsUI();
void drawTestControlUI();
void updateLiveValues();
void updatePowerValues();
void drawButtonBar(bool b1, bool b2, bool b3, bool b4, uint8_t beepType);
void checkSerialCommands();
void sendTelemetryToSimulator();
void handleButtonAction(uint8_t btnIdx, bool fromPhysical);
void drawProgressBar(int x, int y, int w, int h, float val, float minV, float maxV, uint16_t fillCol);
bool isEmailConfigured();
void triggerEmailAlert(const String& reason, bool forceTest = false);
void emailSenderTask(void* pvParameters);
void smtpCallback(SMTP_Status status);

void drawThermometerIcon(int x, int y, uint16_t color);
void drawDropletIcon(int x, int y, uint16_t color);
void drawCableIcon(int x, int y, uint16_t color);
void drawGasIcon(int x, int y, uint16_t color);
void drawBoltIcon(int x, int y, uint16_t color);

// =========================================================================
// 5. SETUP
// =========================================================================
void setup() {
    Serial.begin(115200);
    delay(400);
    Serial.println("\n[SYSTEM] SMART ELECTRICAL CABINET MONITOR PRO + PZEM-004T");
    Serial.printf("[PZEM-004T] UART2 RX=GPIO%d (noi TX PZEM) | TX=GPIO%d (noi RX PZEM)\n", PZEM_RX_PIN, PZEM_TX_PIN);

    pinMode(BTN1_PIN, INPUT_PULLUP);
    pinMode(BTN2_PIN, INPUT_PULLUP);
    pinMode(BTN3_PIN, INPUT_PULLUP);
    pinMode(BTN4_PIN, INPUT_PULLUP);

    pinMode(COI1_PIN, OUTPUT);
    digitalWrite(COI1_PIN, LOW);

    pinMode(MQ2_DO, INPUT_PULLUP);

    SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
    pinMode(TFT_RST, OUTPUT);
    digitalWrite(TFT_RST, LOW);
    delay(30);
    digitalWrite(TFT_RST, HIGH);
    delay(80);

    tft.initR(INITR_BLACKTAB);
    tft.setRotation(1); // 160x128
    tft.fillScreen(COL_BG);
    tft.setTextWrap(false);

    dht.begin();

    pinMode(DS_PIN, INPUT_PULLUP);
    dsSensor.begin();
    dsSensor.setWaitForConversion(true);
    dsSensor.setResolution(12);
    uint8_t dsCount = dsSensor.getDeviceCount();
    Serial.printf("[DS18B20] GPIO %d -> Tim thay %d cam bien\n", DS_PIN, dsCount);

    beepBuzzer(COI1_PIN, 1, 60);

    // Kết nối WiFi chạy nền (không chặn màn hình nếu chưa cấu hình hoặc mất mạng)
    if (strcmp(WIFI_SSID, "TEN_WIFI_CUA_BAN") != 0 && strlen(WIFI_SSID) > 0) {
        WiFi.mode(WIFI_STA);
        WiFi.begin(WIFI_SSID, WIFI_PASS);
        Serial.printf("[WIFI] Dang ket noi toi '%s'...\n", WIFI_SSID);
    } else {
        Serial.println("[WIFI] Chua cau hinh WIFI_SSID -> Bo qua ket noi WiFi.");
    }

    drawDashboardUI();
    drawButtonBar(false, false, false, false, 0);
    sendTelemetryToSimulator();
}

// =========================================================================
// 6. LOOP CHÍNH
// =========================================================================
void loop() {
    uint32_t currentMillis = millis();

    checkSerialCommands();

    static bool wifiLogged = false;
    if (!wifiLogged && WiFi.status() == WL_CONNECTED) {
        wifiLogged = true;
        Serial.printf("[WIFI] Da ket noi! IP=%s | RSSI=%d dBm\n",
                      WiFi.localIP().toString().c_str(), WiFi.RSSI());
    }

    if (currentMillis - lastSensorRead >= SENSOR_INTERVAL) {
        lastSensorRead = currentMillis;

        // 1. Đọc DHT22
        g_tempCabinet = dht.readTemperature();
        g_humCabinet  = dht.readHumidity();

        // 2. Đọc DS18B20
        if (dsSensor.getDeviceCount() == 0) {
            pinMode(DS_PIN, INPUT_PULLUP);
            dsSensor.begin();
            dsSensor.setWaitForConversion(true);
        }
        dsSensor.requestTemperatures();
        float rawCable = dsSensor.getTempCByIndex(0);
        if (rawCable == DEVICE_DISCONNECTED_C) {
            dsSensor.begin();
            dsSensor.requestTemperatures();
            rawCable = dsSensor.getTempCByIndex(0);
        }
        g_tempCable = rawCable;

        // 3. Đọc MQ-2
        g_mq2Adc = analogRead(MQ2_AO);
        g_mq2Alert = (g_mq2Adc > g_threshGas);

        // 4. Đọc PZEM-004T AC 100A
        g_pzemV  = pzem.voltage();
        g_pzemI  = pzem.current();
        g_pzemP  = pzem.power();
        g_pzemE  = pzem.energy();
        g_pzemHz = pzem.frequency();
        g_pzemPF = pzem.pf();

        if (!isnan(g_pzemV)) {
            Serial.printf("[PZEM-004T] U=%.1fV | I=%.3fA | P=%.1fW | E=%.3fkWh | f=%.1fHz | PF=%.2f\n",
                          g_pzemV, g_pzemI, g_pzemP, g_pzemE, g_pzemHz, g_pzemPF);
        } else {
            Serial.println("[PZEM-004T] Chua doc duoc (Kiem tra nguon AC 220V & day RX/TX)");
        }

        // Cập nhật MAX
        if (!isnan(g_tempCabinet) && g_tempCabinet > g_maxTempCabinet) g_maxTempCabinet = g_tempCabinet;
        if (g_tempCable != DEVICE_DISCONNECTED_C && g_tempCable > g_maxTempCable) g_maxTempCable = g_tempCable;
        if (g_mq2Adc > g_maxGasAdc) g_maxGasAdc = g_mq2Adc;

        bool cabHot   = (!isnan(g_tempCabinet) && g_tempCabinet >= g_threshCabinetTemp);
        bool humHigh  = (!isnan(g_humCabinet)  && g_humCabinet  > g_threshHumidity);
        bool cableHot = (g_tempCable != DEVICE_DISCONNECTED_C && g_tempCable >= g_threshCableTemp);
        bool inAlarm  = cabHot || humHigh || cableHot || g_mq2Alert;
        bool shouldBeepAlarm = cabHot || cableHot || g_mq2Alert;

        if (cabHot || cableHot) g_fanActive = true;

        if (inAlarm && !g_wasInAlarm) {
            g_alarmCount++;
            Serial.printf("[ALARM #%lu] Vuot nguong! T.Tu:%d | Am:%d | T.Day:%d | Gas:%d (ADC=%d)\n",
                          (unsigned long)g_alarmCount, cabHot, humHigh, cableHot, g_mq2Alert, g_mq2Adc);
        }
        g_wasInAlarm = inAlarm;

        // Tự động gửi Email cảnh báo (có giãn cách EMAIL_COOLDOWN_MS)
        if (inAlarm && (g_lastEmailMs == 0 || (currentMillis - g_lastEmailMs >= EMAIL_COOLDOWN_MS))) {
            String reason = "";
            if (cabHot)   reason += "[QUA NHIET TU] ";
            if (cableHot) reason += "[QUA NHIET DAY DAN] ";
            if (g_mq2Alert) reason += "[RO RI KHI GAS/KHOI] ";
            if (humHigh)  reason += "[DO AM CAO] ";
            triggerEmailAlert(reason, false);
        }

        if (currentMenuPage == 0) updateLiveValues();
        else if (currentMenuPage == 1) updatePowerValues();
        else if (currentMenuPage == 3) drawStatsUI();

        sendTelemetryToSimulator();

        if (shouldBeepAlarm && !g_buzzerMuted) {
            beepBuzzer(COI1_PIN, 2, 70);
        }
    }

    if (readButtonDebounced(BTN1_PIN)) handleButtonAction(1, true);
    if (readButtonDebounced(BTN2_PIN)) handleButtonAction(2, true);
    if (readButtonDebounced(BTN3_PIN)) handleButtonAction(3, true);
    if (readButtonDebounced(BTN4_PIN)) handleButtonAction(4, true);
}

// =========================================================================
// 7. XỬ LÝ 4 NÚT NHẤN
// =========================================================================
void handleButtonAction(uint8_t btnIdx, bool fromPhysical) {
    bool b1 = (btnIdx == 1), b2 = (btnIdx == 2), b3 = (btnIdx == 3), b4 = (btnIdx == 4);

    beepKey(btnIdx);

    if (btnIdx == 1) {
        isEditingValue = false;
        currentMenuPage = (currentMenuPage + 1) % 5;
        Serial.printf("[EVENT] BTN1 (MENU) -> Trang %d/5\n", currentMenuPage + 1);
        drawCurrentPage();
    }
    else if (btnIdx == 2) {
        Serial.println("[EVENT] BTN2 (XUONG / -)");
        if (currentMenuPage == 2) {
            if (!isEditingValue) {
                settingCursor = (settingCursor + 1) % 5;
            } else {
                if (settingCursor == 0) g_threshCableTemp   = max(35.0f, g_threshCableTemp - 2.0f);
                if (settingCursor == 1) g_threshCabinetTemp = max(30.0f, g_threshCabinetTemp - 2.0f);
                if (settingCursor == 2) g_threshGas         = max(800,   g_threshGas - 100);
                if (settingCursor == 3) g_threshHumidity    = max(50.0f, g_threshHumidity - 5.0f);
                if (settingCursor == 4) g_buzzerMuted       = !g_buzzerMuted;
            }
            drawSettingsUI();
        } else if (currentMenuPage == 4) {
            testCursor = (testCursor + 1) % 5;
            drawTestControlUI();
        } else if (currentMenuPage == 0) {
            currentMenuPage = 1; // Sang nhanh trang Điện năng AC
            drawCurrentPage();
        } else if (currentMenuPage == 1) {
            currentMenuPage = 0; // Quay về Dashboard
            drawCurrentPage();
        }
    }
    else if (btnIdx == 3) {
        Serial.println("[EVENT] BTN3 (LEN / +)");
        if (currentMenuPage == 2) {
            if (!isEditingValue) {
                settingCursor = (settingCursor == 0) ? 4 : (settingCursor - 1);
            } else {
                if (settingCursor == 0) g_threshCableTemp   = min(90.0f, g_threshCableTemp + 2.0f);
                if (settingCursor == 1) g_threshCabinetTemp = min(70.0f, g_threshCabinetTemp + 2.0f);
                if (settingCursor == 2) g_threshGas         = min(3500,  g_threshGas + 100);
                if (settingCursor == 3) g_threshHumidity    = min(95.0f, g_threshHumidity + 5.0f);
                if (settingCursor == 4) g_buzzerMuted       = !g_buzzerMuted;
            }
            drawSettingsUI();
        } else if (currentMenuPage == 4) {
            testCursor = (testCursor == 0) ? 4 : (testCursor - 1);
            drawTestControlUI();
        } else if (currentMenuPage == 0) {
            currentMenuPage = 2; // Sang nhanh Cài đặt
            drawCurrentPage();
        } else if (currentMenuPage == 1) {
            currentMenuPage = 2;
            drawCurrentPage();
        }
    }
    else if (btnIdx == 4) {
        Serial.println("[EVENT] BTN4 (SELECT)");
        if (currentMenuPage == 0) {
            g_buzzerMuted = !g_buzzerMuted;
            updateLiveValues();
        } else if (currentMenuPage == 1) {
            // Ở trang Điện năng AC: Bấm SELECT để Reset kWh
            if (pzem.resetEnergy()) {
                Serial.println("[PZEM-004T] Da Reset chi so dien nang (kWh) ve 0!");
            }
            updatePowerValues();
        } else if (currentMenuPage == 2) {
            if (settingCursor == 4) {
                g_buzzerMuted = !g_buzzerMuted;
                isEditingValue = false;
            } else {
                isEditingValue = !isEditingValue;
            }
            drawSettingsUI();
        } else if (currentMenuPage == 3) {
            g_maxTempCabinet = -99.0f;
            g_maxTempCable   = -99.0f;
            g_maxGasAdc      = 0;
            g_alarmCount     = 0;
            drawStatsUI();
        } else if (currentMenuPage == 4) {
            if (testCursor == 0) beepBuzzer(COI1_PIN, 2, 120);
            else if (testCursor == 1) g_fanActive = !g_fanActive;
            else if (testCursor == 2) {
                pzem.resetEnergy();
                Serial.println("[PZEM-004T] Reset Energy OK!");
            } else if (testCursor == 3) {
                triggerEmailAlert("Test thu cong tu Menu 5/5", true);
            } else if (testCursor == 4) {
                g_threshCableTemp   = 50.0f;
                g_threshCabinetTemp = 60.0f;
                g_threshGas         = 2200;
                g_threshHumidity    = 80.0f;
                g_buzzerMuted       = false;
            }
            drawTestControlUI();
        }
    }

    drawButtonBar(b1, b2, b3, b4, btnIdx);
    sendTelemetryToSimulator();
    if (fromPhysical) delay(120);
    drawButtonBar(false, false, false, false, 0);
}

void drawCurrentPage() {
    if (currentMenuPage == 0) drawDashboardUI();
    else if (currentMenuPage == 1) drawPowerUI();
    else if (currentMenuPage == 2) drawSettingsUI();
    else if (currentMenuPage == 3) drawStatsUI();
    else drawTestControlUI();
}

// =========================================================================
// 8. ĐỒNG BỘ DỮ LIỆU SERIAL CHO GIẢ LẬP PC
// =========================================================================
void sendTelemetryToSimulator() {
    uint32_t uptimeSec = millis() / 1000;
    Serial.printf("[SIM:DATA:%.1f:%.1f:%.2f:%d:%d:%d:%.1f:%.1f:%d:%.1f:%d:%d:%d:%d:%.1f:%.2f:%d:%lu:%d:%lu:%.1f:%.3f:%.1f:%.3f:%.1f:%.2f]\n",
                  isnan(g_tempCabinet) ? -999.0f : g_tempCabinet,
                  isnan(g_humCabinet) ? -999.0f : g_humCabinet,
                  (g_tempCable == DEVICE_DISCONNECTED_C) ? -999.0f : g_tempCable,
                  g_mq2Adc,
                  g_mq2Alert ? 1 : 0,
                  currentMenuPage,
                  g_threshCableTemp,
                  g_threshCabinetTemp,
                  g_threshGas,
                  g_threshHumidity,
                  g_buzzerMuted ? 1 : 0,
                  settingCursor,
                  isEditingValue ? 1 : 0,
                  testCursor,
                  (g_maxTempCabinet < -50.0f) ? 0.0f : g_maxTempCabinet,
                  (g_maxTempCable < -50.0f) ? 0.0f : g_maxTempCable,
                  g_maxGasAdc,
                  (unsigned long)g_alarmCount,
                  g_fanActive ? 1 : 0,
                  (unsigned long)uptimeSec,
                  isnan(g_pzemV)  ? -1.0f : g_pzemV,
                  isnan(g_pzemI)  ? -1.0f : g_pzemI,
                  isnan(g_pzemP)  ? -1.0f : g_pzemP,
                  isnan(g_pzemE)  ? -1.0f : g_pzemE,
                  isnan(g_pzemHz) ? -1.0f : g_pzemHz,
                  isnan(g_pzemPF) ? -1.0f : g_pzemPF);
}

void checkSerialCommands() {
    if (Serial.available()) {
        String cmd = Serial.readStringUntil('\n');
        cmd.trim();

        if (cmd == "CMD:BTN1") handleButtonAction(1, false);
        else if (cmd == "CMD:BTN2") handleButtonAction(2, false);
        else if (cmd == "CMD:BTN3") handleButtonAction(3, false);
        else if (cmd == "CMD:BTN4") handleButtonAction(4, false);
        else if (cmd == "CMD:TESTMAIL" || cmd == "TESTMAIL") triggerEmailAlert("Kiem tra thu cong qua Serial", true);
    }
}

// =========================================================================
// 9. TRANG 0: DASHBOARD MÔI TRƯỜNG (1/5)
// =========================================================================
void drawDashboardUI() {
    tft.fillScreen(COL_BG);

    tft.fillRect(0, 0, 160, 15, COL_HDR_DASH);
    tft.drawFastHLine(0, 15, 160, COL_CYAN);

    drawBoltIcon(4, 2, COL_YELLOW);
    tft.setTextSize(1);
    tft.setTextColor(COL_WHITE);
    tft.setCursor(15, 4);
    tft.print("TU DIEN 1/5");

    // Card 1 (Y=17..45): Cảm biến Môi trường & An toàn (2x2)
    tft.fillRoundRect(2, 17, 156, 28, 3, COL_CARD_BG);
    tft.drawRoundRect(2, 17, 156, 28, 3, COL_CARD_BD);
    drawThermometerIcon(4, 18, COL_CYAN);
    tft.setCursor(13, 20); tft.setTextColor(COL_GRAY); tft.print("TU:");
    drawDropletIcon(84, 19, 0x05FF);
    tft.setCursor(93, 20); tft.setTextColor(COL_GRAY); tft.print("AM:");

    drawCableIcon(4, 33, COL_ORANGE);
    tft.setCursor(13, 33); tft.setTextColor(COL_ORANGE); tft.print("DAY:");
    drawGasIcon(84, 32, COL_YELLOW);
    tft.setCursor(93, 33); tft.setTextColor(COL_YELLOW); tft.print("GAS:");

    // Card 2 (Y=48..99): Điện năng AC PZEM-004T 100A
    tft.fillRoundRect(2, 48, 156, 51, 3, COL_CARD_BG);
    tft.drawRoundRect(2, 48, 156, 51, 3, COL_CYAN);
    tft.setCursor(6, 51); tft.setTextColor(COL_CYAN); tft.print("PZEM-004T AC 100A");

    updateLiveValues();
}

void drawProgressBar(int x, int y, int w, int h, float val, float minV, float maxV, uint16_t fillCol) {
    tft.fillRect(x, y, w, h, 0x18E3);
    tft.drawRect(x, y, w, h, 0x4228);
    float ratio = (val - minV) / (maxV - minV);
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;
    int fillW = (int)(ratio * (w - 2));
    if (fillW > 0) tft.fillRect(x + 1, y + 1, fillW, h - 2, fillCol);
}

void updateLiveValues() {
    tft.setTextSize(1);

    tft.fillRect(88, 2, 56, 11, COL_HDR_DASH);
    tft.setCursor(89, 4);
    if (g_buzzerMuted) { tft.setTextColor(COL_ORANGE); tft.print("MUTE "); }
    else if (g_fanActive) { tft.setTextColor(COL_CYAN); tft.print("FAN  "); }
    else { tft.setTextColor(COL_GREEN); tft.print("READY"); }

    // 1. Nhiệt độ tủ & Độ ẩm tủ
    tft.fillRect(32, 20, 48, 9, COL_CARD_BG);
    tft.setCursor(32, 20);
    bool cabHot = (!isnan(g_tempCabinet) && g_tempCabinet >= g_threshCabinetTemp);
    if (!isnan(g_tempCabinet)) {
        tft.setTextColor(cabHot ? COL_RED : COL_GREEN);
        tft.printf("%.1fC", g_tempCabinet);
    } else {
        tft.setTextColor(COL_RED); tft.print("ERR");
    }

    tft.fillRect(112, 20, 44, 9, COL_CARD_BG);
    tft.setCursor(112, 20);
    bool humHigh = (!isnan(g_humCabinet) && g_humCabinet > g_threshHumidity);
    if (!isnan(g_humCabinet)) {
        tft.setTextColor(humHigh ? COL_ORANGE : COL_CYAN);
        tft.printf("%.0f%%", g_humCabinet);
    } else {
        tft.setTextColor(COL_RED); tft.print("ERR");
    }

    // 2. Nhiệt độ dây dẫn & Khí Gas
    tft.fillRect(37, 33, 44, 9, COL_CARD_BG);
    tft.setCursor(37, 33);
    bool cableHot = (g_tempCable != DEVICE_DISCONNECTED_C && g_tempCable >= g_threshCableTemp);
    if (g_tempCable != DEVICE_DISCONNECTED_C) {
        tft.setTextColor(cableHot ? COL_RED : COL_YELLOW);
        tft.printf("%.1fC", g_tempCable);
    } else {
        tft.setTextColor(COL_RED); tft.print("ERR");
    }

    tft.fillRect(117, 33, 39, 9, COL_CARD_BG);
    tft.setCursor(117, 33);
    if (g_mq2Alert) { tft.setTextColor(COL_RED); tft.print("GAS!"); }
    else { tft.setTextColor(COL_GREEN); tft.printf("%d", g_mq2Adc); }

    // 3. PZEM-004T AC 100A ngay trên Dashboard chính
    tft.fillRect(5, 62, 150, 34, COL_CARD_BG);
    if (isnan(g_pzemV)) {
        tft.setTextColor(COL_RED);
        tft.setCursor(8, 66); tft.print("CHUA CO AC 220V");
        tft.setCursor(8, 79); tft.print("HOAC LOI DAY RX/TX");
    } else {
        tft.setTextColor(COL_YELLOW);
        tft.setCursor(6, 62);  tft.printf("U:%.1fV", g_pzemV);
        tft.setTextColor(COL_CYAN);
        tft.setCursor(84, 62); tft.printf("I:%.2fA", g_pzemI);

        tft.setTextColor(COL_GREEN);
        tft.setCursor(6, 74);  tft.printf("P:%.1fW", g_pzemP);
        tft.setTextColor(COL_WHITE);
        tft.setCursor(84, 74); tft.printf("PF:%.2f", g_pzemPF);

        tft.setTextColor(COL_ORANGE);
        tft.setCursor(6, 86);  tft.printf("E:%.2fkWh", g_pzemE);
        tft.setTextColor(COL_GRAY);
        tft.setCursor(84, 86); tft.printf("%.1fHz", g_pzemHz);
    }

    bool inAlarm = cabHot || humHigh || cableHot || g_mq2Alert;
    tft.fillCircle(150, 7, 3, inAlarm ? COL_RED : COL_GREEN);
}

// =========================================================================
// 10. TRANG 1: ĐIỆN NĂNG AC PZEM-004T 100A (2/5)
// =========================================================================
void drawPowerUI() {
    tft.fillScreen(COL_BG);

    tft.fillRect(0, 0, 160, 15, 0x0295); // Xanh ngọc đậm
    tft.drawFastHLine(0, 15, 160, COL_YELLOW);
    drawBoltIcon(4, 2, COL_YELLOW);
    tft.setTextSize(1);
    tft.setTextColor(COL_WHITE);
    tft.setCursor(15, 4);
    tft.print("DIEN AC PZEM 2/5");

    // 2 Card thông số AC
    tft.fillRoundRect(2, 18, 156, 38, 3, COL_CARD_BG);
    tft.drawRoundRect(2, 18, 156, 38, 3, COL_CARD_BD);
    tft.setTextColor(COL_GRAY);
    tft.setCursor(8, 22); tft.print("AP (U) :");
    tft.setCursor(8, 34); tft.print("DONG(I):");
    tft.setCursor(8, 45); tft.print("TAN SO :");

    tft.fillRoundRect(2, 59, 156, 40, 3, COL_CARD_BG);
    tft.drawRoundRect(2, 59, 156, 40, 3, COL_CARD_BD);
    tft.setTextColor(COL_GRAY);
    tft.setCursor(8, 63); tft.print("CONG SUAT:");
    tft.setCursor(8, 75); tft.print("DIEN NANG:");
    tft.setCursor(8, 87); tft.print("HE SO PF :");

    updatePowerValues();
}

void updatePowerValues() {
    tft.setTextSize(1);

    tft.fillRect(68, 22, 86, 32, COL_CARD_BG);
    tft.fillRect(72, 63, 82, 33, COL_CARD_BG);

    if (isnan(g_pzemV)) {
        tft.setTextColor(COL_RED);
        tft.setCursor(68, 28); tft.print("CHUA CO AC");
        tft.setCursor(68, 40); tft.print("HOAC LOI DAY");
        tft.setCursor(72, 74); tft.print("NO SIGNAL");
        tft.fillCircle(150, 7, 3, COL_RED);
    } else {
        tft.fillCircle(150, 7, 3, COL_GREEN);

        tft.setTextColor(COL_YELLOW);
        tft.setCursor(68, 22); tft.printf("%.1f V", g_pzemV);

        tft.setTextColor(COL_CYAN);
        tft.setCursor(68, 34); tft.printf("%.3f A", g_pzemI);

        tft.setTextColor(COL_WHITE);
        tft.setCursor(68, 45); tft.printf("%.1f Hz", g_pzemHz);

        tft.setTextColor(COL_GREEN);
        tft.setCursor(72, 63); tft.printf("%.1f W", g_pzemP);

        tft.setTextColor(COL_ORANGE);
        tft.setCursor(72, 75); tft.printf("%.3f kWh", g_pzemE);

        tft.setTextColor(COL_CYAN);
        tft.setCursor(72, 87); tft.printf("%.2f", g_pzemPF);
    }
}

// =========================================================================
// 11. TRANG 2: CÀI ĐẶT NGƯỠNG BẢO VỆ (3/5)
// =========================================================================
void drawSettingsUI() {
    tft.fillScreen(COL_BG);

    tft.fillRect(0, 0, 160, 15, 0x8800);
    tft.drawFastHLine(0, 15, 160, COL_YELLOW);
    tft.setTextSize(1);
    tft.setTextColor(COL_WHITE);
    tft.setCursor(6, 4);
    tft.print(isEditingValue ? "SUA GIA TRI (3/5)" : "CAI DAT 3/5 [+/-]");

    uint8_t startIdx = (settingCursor >= 4) ? 1 : 0;

    for (uint8_t i = 0; i < 4; i++) {
        uint8_t item = startIdx + i;
        int y = 20 + i * 20;
        bool sel = (item == settingCursor);

        if (sel) {
            uint16_t bd = isEditingValue ? COL_RED : COL_YELLOW;
            tft.fillRoundRect(3, y - 2, 154, 17, 3, 0x18E5);
            tft.drawRoundRect(3, y - 2, 154, 17, 3, bd);
        }

        const char* label = "";
        char valBuf[16];
        if (item == 0)      { label = "NHIET DAY :"; snprintf(valBuf, sizeof(valBuf), "%.1f C", g_threshCableTemp); }
        else if (item == 1) { label = "NHIET TU  :"; snprintf(valBuf, sizeof(valBuf), "%.1f C", g_threshCabinetTemp); }
        else if (item == 2) { label = "NGUONG GAS:"; snprintf(valBuf, sizeof(valBuf), "%d", g_threshGas); }
        else if (item == 3) { label = "DO AM MAX :"; snprintf(valBuf, sizeof(valBuf), "%.0f %%", g_threshHumidity); }
        else                { label = "CHE DO COI:"; snprintf(valBuf, sizeof(valBuf), "%s", g_buzzerMuted ? "IM LANG" : "BAT"); }

        tft.setCursor(8, y + 3);
        tft.setTextColor(sel ? COL_WHITE : COL_GRAY);
        tft.print(sel ? "> " : "  ");
        tft.print(label);

        tft.setCursor(98, y + 3);
        tft.setTextColor(sel ? (isEditingValue ? COL_YELLOW : COL_CYAN) : COL_WHITE);
        if (sel && isEditingValue) tft.printf("[%s]", valBuf);
        else tft.print(valBuf);
    }

    drawButtonBar(false, false, false, false, 0);
}

// =========================================================================
// 12. TRANG 3: THỐNG KÊ ĐỈNH & UPTIME (4/5)
// =========================================================================
void drawStatsUI() {
    tft.fillScreen(COL_BG);

    tft.fillRect(0, 0, 160, 15, 0x03E0);
    tft.drawFastHLine(0, 15, 160, COL_GREEN);
    tft.setTextSize(1);
    tft.setTextColor(COL_WHITE);
    tft.setCursor(6, 4);
    tft.print("THONG KE DINH 4/5");

    tft.fillRoundRect(3, 19, 154, 80, 3, COL_CARD_BG);
    tft.drawRoundRect(3, 19, 154, 80, 3, COL_CARD_BD);

    tft.setTextColor(COL_GRAY);
    tft.setCursor(10, 24); tft.print("MAX T.TU  :");
    tft.setCursor(10, 38); tft.print("MAX T.DAY :");
    tft.setCursor(10, 52); tft.print("MAX GAS   :");
    tft.setCursor(10, 66); tft.print("SO BAO DONG:");
    tft.setCursor(10, 80); tft.print("THOI GIAN :");

    tft.setTextColor(COL_CYAN);
    tft.setCursor(92, 24);
    if (g_maxTempCabinet > -50.0f) tft.printf("%.1f C", g_maxTempCabinet); else tft.print("--.- C");

    tft.setTextColor(COL_YELLOW);
    tft.setCursor(92, 38);
    if (g_maxTempCable > -50.0f) tft.printf("%.2f C", g_maxTempCable); else tft.print("--.-- C");

    tft.setTextColor(COL_ORANGE);
    tft.setCursor(92, 52); tft.printf("%d", g_maxGasAdc);

    tft.setTextColor(g_alarmCount > 0 ? COL_RED : COL_GREEN);
    tft.setCursor(92, 66); tft.printf("%lu lan", (unsigned long)g_alarmCount);

    uint32_t s = millis() / 1000;
    tft.setTextColor(COL_WHITE);
    tft.setCursor(92, 80); tft.printf("%02lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));

    drawButtonBar(false, false, false, false, 0);
}

// =========================================================================
// 13. TRANG 4: TEST & ĐIỀU KHIỂN (5/5)
// =========================================================================
void drawTestControlUI() {
    tft.fillScreen(COL_BG);

    tft.fillRect(0, 0, 160, 15, 0x580F);
    tft.drawFastHLine(0, 15, 160, COL_PINK);
    tft.setTextSize(1);
    tft.setTextColor(COL_WHITE);
    tft.setCursor(6, 4);
    tft.print("TEST & DIEU KHIEN 5/5");

    const char* items[5] = {
        "TEST COI (CHUONG)",
        g_fanActive ? "QUAT TU : DANG BAT" : "QUAT TU : DANG TAT",
        "RESET kWh PZEM-004T",
        "TEST GUI CANH BAO MAIL",
        "KHOI PHUC MAC DINH"
    };

    uint8_t startIdx = (testCursor >= 4) ? 1 : 0;
    for (uint8_t i = 0; i < 4; i++) {
        uint8_t item = startIdx + i;
        int y = 20 + i * 20;
        bool sel = (item == testCursor);
        if (sel) {
            tft.fillRoundRect(3, y - 2, 154, 17, 3, 0x2010);
            tft.drawRoundRect(3, y - 2, 154, 17, 3, COL_PINK);
            tft.setTextColor(COL_YELLOW);
        } else {
            tft.setTextColor(COL_GRAY);
        }
        tft.setCursor(8, y + 3);
        tft.print(sel ? "> " : "  ");
        tft.print(items[item]);
    }

    drawButtonBar(false, false, false, false, 0);
}

// =========================================================================
// 14. THANH 4 NÚT ĐIỀU KHIỂN DƯỚI CÙNG
// =========================================================================
void drawButtonBar(bool b1, bool b2, bool b3, bool b4, uint8_t beepType) {
    constexpr int Y_BAR = 104;
    constexpr int H_BAR = 22;

    tft.fillRect(0, 102, 160, 26, 0x10A2);
    tft.drawFastHLine(0, 102, 160, COL_CARD_BD);

    auto drawBtn = [](int x, int w, const char* label, bool active) {
        uint16_t boxColor = active ? COL_YELLOW : 0x2965;
        uint16_t txtColor = active ? COL_BG     : COL_WHITE;
        tft.fillRoundRect(x, Y_BAR, w, H_BAR, 3, boxColor);
        tft.drawRoundRect(x, Y_BAR, w, H_BAR, 3, active ? COL_WHITE : 0x4A69);
        tft.setTextColor(txtColor);
        tft.setTextSize(1);
        tft.setCursor(x + 5, Y_BAR + 7);
        tft.print(label);
    };

    drawBtn(3,   36, "MENU", b1);
    drawBtn(42,  36, " - v", b2);
    drawBtn(81,  36, " + ^", b3);
    drawBtn(120, 37, "SEL ", b4);

    Serial.printf("[SIM:CTRL:%d:%d:%d:%d:%d]\n", b1 ? 1 : 0, b2 ? 1 : 0, b3 ? 1 : 0, b4 ? 1 : 0, beepType);
}

// =========================================================================
// 15. CÁC HÀM VẼ ICON SỐNG ĐỘNG
// =========================================================================
void drawThermometerIcon(int x, int y, uint16_t color) {
    tft.drawRect(x + 2, y, 3, 6, color);
    tft.fillCircle(x + 3, y + 8, 3, color);
}

void drawDropletIcon(int x, int y, uint16_t color) {
    tft.fillTriangle(x + 3, y, x, y + 5, x + 6, y + 5, color);
    tft.fillCircle(x + 3, y + 6, 3, color);
}

void drawCableIcon(int x, int y, uint16_t color) {
    tft.fillRect(x, y + 2, 7, 5, color);
    tft.drawFastHLine(x, y + 4, 7, COL_RED);
}

void drawGasIcon(int x, int y, uint16_t color) {
    tft.fillCircle(x + 2, y + 5, 2, color);
    tft.fillCircle(x + 6, y + 5, 2, color);
    tft.fillTriangle(x + 4, y, x + 1, y + 6, x + 7, y + 6, color);
}

void drawBoltIcon(int x, int y, uint16_t color) {
    tft.drawLine(x + 3, y, x, y + 5, color);
    tft.drawLine(x, y + 5, x + 4, y + 5, color);
    tft.drawLine(x + 4, y + 5, x + 1, y + 10, color);
}

// =========================================================================
// 16. TIỆN ÍCH CÒI PHẢN HỒI PHÍM & ĐỌC NÚT
// =========================================================================
void beepKey(uint8_t btnIdx) {
    if (btnIdx == 4) beepBuzzer(COI1_PIN, 2, 30);
    else if (btnIdx == 1) beepBuzzer(COI1_PIN, 1, 45);
    else beepBuzzer(COI1_PIN, 1, 28);
}

void beepBuzzer(uint8_t pin, int times, int durationMs) {
    for (int i = 0; i < times; ++i) {
        digitalWrite(pin, HIGH);
        delay(durationMs);
        digitalWrite(pin, LOW);
        if (i < times - 1) delay(45);
    }
}

bool readButtonDebounced(uint8_t pin) {
    if (digitalRead(pin) == LOW) {
        delay(30);
        if (digitalRead(pin) == LOW) {
            while (digitalRead(pin) == LOW);
            delay(15);
            return true;
        }
    }
    return false;
}

// =========================================================================
// 17. GỬI EMAIL CẢNH BÁO QUA GMAIL SMTP (CHẠY NỀN TRÊN CORE 0)
// =========================================================================
bool isEmailConfigured() {
    return (strcmp(WIFI_SSID, "TEN_WIFI_CUA_BAN") != 0 &&
            strcmp(AUTHOR_EMAIL, "email_gui@gmail.com") != 0 &&
            strcmp(AUTHOR_PASSWORD, "xxxx xxxx xxxx xxxx") != 0 &&
            strcmp(RECIPIENT_EMAIL, "email_nhan@gmail.com") != 0);
}

void triggerEmailAlert(const String& reason, bool forceTest) {
    if (!isEmailConfigured()) {
        if (forceTest) Serial.println("[MAIL] Chua cau hinh WiFi / Email / App Password trong main.cpp!");
        return;
    }
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[MAIL] Chua ket noi duoc WiFi -> Khong the gui mail!");
        return;
    }
    if (g_isSendingMail) {
        Serial.println("[MAIL] Dang co tac vu gui mail khac dang chay...");
        return;
    }

    g_isSendingMail = true;
    g_lastEmailMs   = millis();

    g_pendingSubject = forceTest
        ? "[TEST] He thong giam sat Tu Dien hoat dong OK"
        : ("[CANH BAO TU DIEN] " + reason);

    g_pendingBody  = "HE THONG GIAM SAT TU DIEN HA THE THONG MINH\n";
    g_pendingBody += "==========================================\n";
    g_pendingBody += "Ly do: " + reason + "\n\n";
    g_pendingBody += "--- THONG SO MOI TRUONG ---\n";
    g_pendingBody += " - Nhiet do tu (DHT22)   : " + (isnan(g_tempCabinet) ? String("ERR") : String(g_tempCabinet, 1) + " C") + " (Nguong: " + String(g_threshCabinetTemp, 0) + " C)\n";
    g_pendingBody += " - Do am tu (DHT22)      : " + (isnan(g_humCabinet) ? String("ERR") : String(g_humCabinet, 1) + " %") + " (Nguong: " + String(g_threshHumidity, 0) + " %)\n";
    g_pendingBody += " - Nhiet do day (DS18B20): " + (g_tempCable == DEVICE_DISCONNECTED_C ? String("ERR") : String(g_tempCable, 2) + " C") + " (Nguong: " + String(g_threshCableTemp, 0) + " C)\n";
    g_pendingBody += " - Khi Gas / Khoi (MQ-2) : ADC = " + String(g_mq2Adc) + " (Nguong: " + String(g_threshGas) + ")\n\n";
    g_pendingBody += "--- THONG SO DIEN AC (PZEM-004T) ---\n";
    if (!isnan(g_pzemV)) {
        g_pendingBody += " - Dien ap   : " + String(g_pzemV, 1) + " V\n";
        g_pendingBody += " - Dong dien : " + String(g_pzemI, 3) + " A\n";
        g_pendingBody += " - Cong suat : " + String(g_pzemP, 1) + " W\n";
        g_pendingBody += " - Dien nang : " + String(g_pzemE, 3) + " kWh\n";
    } else {
        g_pendingBody += " - Chua doc duoc du lieu AC 220V\n";
    }
    g_pendingBody += "==========================================\n";

    xTaskCreatePinnedToCore(emailSenderTask, "EmailTask", 8192, NULL, 1, NULL, 0);
}

void emailSenderTask(void* pvParameters) {
    (void)pvParameters;
    Serial.println("[MAIL] Dang ket noi SMTP Gmail...");

    MailClient.networkReconnect(true);
    smtp.debug(1);
    smtp.callback(smtpCallback);

    Session_Config config;
    config.server.host_name = SMTP_HOST;
    config.server.port = SMTP_PORT;
    config.login.email = AUTHOR_EMAIL;
    config.login.password = AUTHOR_PASSWORD;
    config.login.user_domain = F("127.0.0.1");
    config.time.ntp_server = F("pool.ntp.org,time.nist.gov");
    config.time.gmt_offset = 7; // Múi giờ Việt Nam (UTC+7)
    config.time.day_light_offset = 0;

    SMTP_Message message;
    message.sender.name = F("Tu Dien Thong Minh");
    message.sender.email = AUTHOR_EMAIL;
    message.subject = g_pendingSubject;
    message.addRecipient(F("Quan Tri Vien"), RECIPIENT_EMAIL);

    message.text.content = g_pendingBody;
    message.text.charSet = F("utf-8");
    message.text.transfer_encoding = "base64";
    message.priority = esp_mail_smtp_priority::esp_mail_smtp_priority_high;

    if (!smtp.connect(&config)) {
        Serial.printf("[MAIL] Loi ket noi SMTP (%d): %s\n", smtp.errorCode(), smtp.errorReason().c_str());
    } else if (!MailClient.sendMail(&smtp, &message)) {
        Serial.printf("[MAIL] Loi gui mail (%d): %s\n", smtp.errorCode(), smtp.errorReason().c_str());
    }

    smtp.closeSession();
    g_isSendingMail = false;
    vTaskDelete(NULL);
}

void smtpCallback(SMTP_Status status) {
    if (status.success()) {
        Serial.printf("[MAIL] Gui thanh cong (%d mail)!\n", status.completedCount());
        smtp.sendingResult.clear();
    }
}
