/**
 * =========================================================================
 *   DỰ ÁN: GIÁM SÁT TỦ ĐIỆN HẠ THẾ THÔNG MINH (ELECTRICAL CABINET PRO)
 *   ESP32 DevKit V1 + TFT ST7735S 1.8" (160x128) + PZEM-004T AC 100A
 *   + Web Config Portal (WiFi AP/STA) + Lưu cấu hình Flash (NVS)
 * =========================================================================
 *   NÂNG CẤP PHIÊN BẢN V6.0 (TỪ NỀN TẢNG V4.0 .INO + CHỈ SỐ NGUY CƠ CHỈ HIỂN THỊ):
 *     1. Sửa còi Khí Gas MQ-2: Đọc cả AO & DO, khi khí gas vượt ngưỡng LUÔN KÊU CẢNH BÁO
 *        (kể cả khi đang MUTE các cảnh báo khác).
 *     2. Thêm Trang 5/6 LỊCH SỬ CẢNH BÁO lưu bền vững Flash NVS + bảng trên Web 192.168.4.1.
 *     3. Tự động phát hiện bất thường lúc khởi động (Reset lỗi/RTC/Cảm biến/Gas/Mất điện
 *        khi đang báo động) -> Tự động gửi 1 Email [NGHI NGO LOI KHOI DONG] khi có WiFi.
 *     4. Động cơ Chỉ số Nguy cơ Tích lũy (0-100%) + Tốc độ tăng nhiệt dT/dt (°C/phút):
 *        Kết hợp Nhiệt + dT/dt + Khí Gas + Dòng AC kèm tích lũy/hồi phục & 4 mức hiển thị
 *        (AN TOAN / THEO DOI / CANH BAO / NGUY HIEM).
 *        [QUY TẮC V6.0]: Thang 0-100% CHỈ HIỂN THỊ quan sát trên TFT/Web, KHÔNG kích còi/mail!
 *        Mọi còi/mail/lịch sử vẫn chạy theo ngưỡng cài đặt & bất thường lúc khởi động.
 *     - Giữ nguyên 100% tối ưu chống nháy V4 .ino (BLK=3.3V, Continuous SPI, Staggered read):
 *     - Tích hợp cấu hình kích sáng MAX từ test_tft_colors (PWCTR1 5.1V/±4.7V,
 *       Op-Amp MAX 0x0F, VCOM 0x0A, bảng Gamma đẩy sáng, IDMOFF, SPI 10MHz,
 *       làm tươi giữ sáng liên tục không nháy, tách sạch GPIO 1 khỏi UART0)
 *     - Giữ toàn bộ tính năng V2:
 *     1. Màn hình khởi động chuyên nghiệp hiển thị "Electrical Cabinet"
 *     2. Đèn LED tích hợp trên ESP32 (GPIO 2) luôn SÁNG LIÊN TỤC (HIGH)
 *     3. Khắc phục triệt để lỗi màn hình nhấp nháy (khử fillRect/fillScreen
 *        định kỳ bằng dirty-cache & vẽ đè nền, tối ưu SPI & độ tương phản cao)
 *     4. Hoán đổi nút nhấn theo yêu cầu:
 *        - BTN 1 (MENU)   : GPIO 14 -> Chuyển 5 trang
 *        - BTN 2 ( - / v ): GPIO 27 -> Xuống / Giảm giá trị (hỗ trợ giữ lặp)
 *        - BTN 3 (SELECT) : GPIO 25 -> Chọn / Lưu / Mute / Reset (ĐÃ ĐỔI từ +)
 *        - BTN 4 ( + / ^ ): GPIO 26 -> Lên / Tăng giá trị (ĐÃ ĐỔI từ SELECT)
 *     5. Chống dội nút nhấn không chặn (Non-blocking State Machine 35ms)
 *        + đọc DS18B20 bất đồng bộ + còi không chặn -> bấm cực mượt!
 *     6. Web Server + Captive Portal phát WiFi AP "Electrical_Cabinet_Setup"
 *        (Pass: 12345678, IP: 192.168.4.1) để đổi WiFi khi di chuyển, quét
 *        WiFi, đặt ngưỡng Dòng điện cảnh báo (A), Nhiệt độ, Gas, Độ ẩm,
 *        Email gửi/nhận, Mật khẩu ứng dụng Gmail và lưu vĩnh viễn vào Flash.
 * =========================================================================
 */

#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <Arduino.h>
#include <DHT.h>
#include <DNSServer.h>
#include <DallasTemperature.h>
#include <ESP_Mail_Client.h>
#include <OneWire.h>
#include <PZEM004Tv30.h>
#include <Preferences.h>
#include <RtcDS3231.h>
#include <SPI.h>
#include <WebServer.h>
#include <WiFi.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <esp_log.h>
#include <esp_system.h>
#include <soc/rtc_cntl_reg.h>
#include <soc/soc.h>
#include <time.h>

// Chân BLK của màn hình đã nối thẳng vào 3.3V -> Giải phóng hoàn toàn GPIO 1 (TX0)
// Tắt log Serial trong loop() giống test_tft_colors để không nháy đèn TX và giữ màn hình ổn định
struct SilentSerialClass {
  template <typename... Args> void print(Args...) {}
  template <typename... Args> void println(Args...) {}
  template <typename... Args> void printf(Args...) {}
  int available() { return 0; }
  String readStringUntil(char) { return ""; }
};
static SilentSerialClass V2Serial;

// =========================================================================
// 1. ĐỊNH NGHĨA CHÂN NGOẠI VI & ĐÈN ESP32
// =========================================================================
#define ONBOARD_LED_PIN 2 // Đèn LED xanh trên board ESP32 -> luôn SÁNG LIÊN TỤC

#define TFT_CS 5
#define TFT_DC 16
#define TFT_RST 17
#define TFT_MOSI 23
#define TFT_SCLK 18

#define DHT_PIN 4
#define DHT_TYPE DHT22
#define DS_PIN 15

#define MQ2_AO 34
#define MQ2_DO 13

// DS3231 RTC (I2C: SDA=GPIO 19, SCL=GPIO 33 — theo yêu cầu)
#define RTC_SDA_PIN 19
#define RTC_SCL_PIN 33

// PZEM-004T AC 100A (UART2 - dời sang GPIO 21/22 để nhường 19/33 cho DS3231)
#define PZEM_RX_PIN 21 // Nối chân TX của PZEM-004T
#define PZEM_TX_PIN 22 // Nối chân RX của PZEM-004T

#define TFT_BL_PWM_CH 0
#define TFT_BL_PWM_FREQ 5000
#define TFT_BL_PWM_RES 8

// 4 NÚT NHẤN (ĐÃ HOÁN ĐỔI: GPIO 25 = SELECT, GPIO 26 = + / LÊN)
#define BTN_MENU_PIN 14   // Nút 1: MENU
#define BTN_MINUS_PIN 27  // Nút 2: XUỐNG / TRỪ (-)
#define BTN_SELECT_PIN 25 // Nút 3: SELECT (đã đổi từ nút +)
#define BTN_PLUS_PIN 26   // Nút 4: LÊN / CỘNG (+) (đã đổi từ nút SELECT)

#define COI1_PIN 12

// =========================================================================
// 2. GIÁ TRỊ MẶC ĐỊNH BAN ĐẦU (KHI CHƯA LƯU TRONG FLASH NVS)
// =========================================================================
#define AP_SETUP_SSID "Electrical_Cabinet_Setup"
#define AP_SETUP_PASS "12345678"

#define DEFAULT_WIFI_SSID "TEN_WIFI_CUA_BAN"
#define DEFAULT_WIFI_PASS "MAT_KHAU_WIFI"

#define SMTP_HOST "smtp.gmail.com"
#define SMTP_PORT 465
#define DEFAULT_AUTHOR_MAIL "email_gui@gmail.com"
#define DEFAULT_AUTHOR_PASS "xxxx xxxx xxxx xxxx"
#define DEFAULT_RECIPIENT "email_nhan@gmail.com"

#define DEFAULT_DEV_NAME "Tủ điện phân phối chính"
#define DEFAULT_DEV_LOC "Khu vực A - Xưởng 1"
#define DEVICE_ID "ESP32_CAB_01"

// Bảng màu V4 SIÊU SÁNG (Hỗ trợ Chế độ Tối 0x0000 tương phản max & Chế độ Nền Trắng)
bool g_lightTheme = false; // false = Nền đen tuyền chữ sáng rực | true = Nền trắng chữ đậm

#define COL_PURE_BLACK 0x0000
#define COL_PURE_WHITE 0xFFFF
#define COL_CYAN       0x07FF
#define COL_GREEN      0x07E0
#define COL_YELLOW     0xFFE0
#define COL_ORANGE     0xFD60
#define COL_RED        0xF800
#define COL_PINK       0xF81F
#define COL_WHITE      0xFFFF

// Màu thích ứng theo theme (Nền tối = Đen tuyền 0x0000 như test_tft_colors | Nền sáng = Trắng MAX 0xFFFF)
#define COL_BG         (g_lightTheme ? 0xFFFF : 0x0000)
#define COL_CARD_BG    (g_lightTheme ? 0xFFFF : 0x0000)
#define COL_CARD_BD    (g_lightTheme ? 0x001F : 0x07FF)
#define COL_HDR_DASH   (g_lightTheme ? 0x03DF : 0x0298)
#define COL_GRAY       (g_lightTheme ? 0x0000 : 0xFFFF)
#define TH_CYAN        (g_lightTheme ? 0x0298 : 0x07FF)
#define TH_GREEN       (g_lightTheme ? 0x0400 : 0x07E0)
#define TH_YELLOW      (g_lightTheme ? 0x9200 : 0xFFE0)
#define TH_ORANGE      (g_lightTheme ? 0xC200 : 0xFD60)
#define TH_RED         (g_lightTheme ? 0xC000 : 0xF800)
#define TH_WHITE       (g_lightTheme ? 0x0000 : 0xFFFF)

// =========================================================================
// 3. KHỞI TẠO ĐỐI TƯỢNG PHẦN CỨNG & MẠNG
// =========================================================================
Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);
DHT dht(DHT_PIN, DHT_TYPE);
OneWire oneWire(DS_PIN);
DallasTemperature dsSensor(&oneWire);
PZEM004Tv30 pzem(Serial2, PZEM_RX_PIN, PZEM_TX_PIN);
RtcDS3231<TwoWire> rtc(Wire);
SMTPSession smtp;
WebServer webServer(80);
DNSServer dnsServer;
Preferences prefs;

// =========================================================================
// 4. CẤU HÌNH ĐỘNG (LƯU TRONG FLASH NVS - CHỈNH ĐƯỢC QUA WEB & MENU TFT)
// =========================================================================
String g_wifiSsid = DEFAULT_WIFI_SSID;
String g_wifiPass = DEFAULT_WIFI_PASS;
String g_authorEmail = DEFAULT_AUTHOR_MAIL;
String g_authorPass = DEFAULT_AUTHOR_PASS;
String g_recipientEmail = DEFAULT_RECIPIENT;
String g_deviceName = DEFAULT_DEV_NAME;
String g_deviceLocation = DEFAULT_DEV_LOC;

// Ngưỡng bảo vệ tủ điện (bao gồm Ngưỡng Dòng điện cảnh báo mới!)
float g_threshCableTemp = 50.0f;   // 35..90 °C
float g_threshCabinetTemp = 60.0f; // 30..70 °C
float g_threshCurrent = 15.0f;     // 0.5..100.0 A (Cảnh báo quá dòng!)
int g_threshGas = 2200;            // 800..3500 ADC
float g_threshHumidity = 80.0f;    // 50..95 %
uint32_t g_emailCooldownSec = 60;  // 30..3600 giây
bool g_buzzerMuted = false;
bool g_fanActive = false;

// =========================================================================
// 5. DỮ LIỆU CẢM BIẾN, TRẠNG THÁI & BỘ NHỚ ĐỆM CHỐNG NHẤP NHÁY MÀN HÌNH
// =========================================================================
constexpr uint32_t SENSOR_INTERVAL = 1500;
uint32_t lastSensorRead = 0;

// Môi trường & An toàn
float g_tempCabinet = NAN;
float g_humCabinet = NAN;
float g_tempCable = DEVICE_DISCONNECTED_C;
int g_mq2Adc = 0;
bool g_mq2Alert = false;

// Điện năng AC (PZEM-004T)
float g_pzemV = NAN;
float g_pzemI = NAN;
float g_pzemP = NAN;
float g_pzemE = NAN;
float g_pzemHz = NAN;
float g_pzemPF = NAN;

// DS18B20 bất đồng bộ (không chặn 750ms)
bool g_dsConversionStarted = false;
uint32_t g_dsRequestMs = 0;

// Thống kê đỉnh & xu hướng nhiệt độ
float g_maxTempCabinet = -99.0f;
float g_maxTempCable = -99.0f;
float g_maxCurrent = 0.0f;
int g_maxGasAdc = 0;
uint32_t g_alarmCount = 0;
bool g_wasInAlarm = false;
bool g_inAlarmNow = false;

float g_refTempCabinet = NAN;
float g_refTempCable = NAN;
uint32_t g_lastTrendSampleMs = 0;

// =========================================================================
// 5B. CHỈ SỐ NGUY CƠ TÍCH LŨY (CHỈ HIỂN THỊ 0-100%), dT/dt, LỊCH SỬ & BOOT DIAG
// =========================================================================
enum RiskTier : uint8_t {
  RISK_SAFE = 0,   // 0..24%  : AN TOAN
  RISK_WATCH = 1,  // 25..49% : THEO DOI
  RISK_WARN = 2,   // 50..74% : CANH BAO
  RISK_DANGER = 3  // 75..100%: NGUY HIEM
};

constexpr int DT_HIST_LEN = 20;
struct TempSample {
  uint32_t ms;
  float tempC;
};
TempSample g_dtHist[DT_HIST_LEN];
int g_dtHead = 0;
int g_dtCount = 0;
float g_tempCableSmooth = NAN;
float g_tempSlopeCpm = 0.0f;      // Tốc độ tăng nhiệt dT/dt (°C/phút)
float g_maxTempSlopeCpm = 0.0f;   // Đỉnh tốc độ tăng nhiệt ghi nhận
float g_deltaTempEnv = 0.0f;      // Chênh lệch dây nóng - nhiệt tủ môi trường

float g_riskThermal = 0.0f;       // Nhân tố Nhiệt + dT/dt (0..100%, chỉ hiển thị)
float g_riskGas = 0.0f;           // Nhân tố Khí Gas (0..100%, chỉ hiển thị)
float g_riskCurrent = 0.0f;       // Nhân tố Dòng điện AC (0..100%, chỉ hiển thị)
float g_riskTarget = 0.0f;        // Nguy cơ tức thời (0..100%, chỉ hiển thị)
float g_riskIndex = 0.0f;         // Chỉ số Nguy cơ Tích lũy (0..100% — CHỈ HIỂN THỊ!)
uint8_t g_riskTier = RISK_SAFE;   // Phân tầng hiển thị (0..3 — KHÔNG kích báo động!)
uint32_t g_lastRiskUpdateMs = 0;

int g_mq2Baseline = 450;          // Nền sạch thích nghi MQ-2
bool g_mq2DoSeenHigh = false;     // Tránh kẹt giả từ biến trở nếu chưa từng HIGH
bool g_mq2DoActive = false;
bool g_prevMq2Alert = false;

// Chẩn đoán bất thường lúc khởi động (Boot Diagnostics)
esp_reset_reason_t g_bootResetReason = ESP_RST_UNKNOWN;
bool g_rtcWasInvalidAtBoot = false;
uint8_t g_dsDeviceCountAtBoot = 0;
bool g_prevSessionAlarm = false;
uint8_t g_bootFullSweeps = 0;
bool g_bootDiagEvaluated = false;
bool g_bootAnomalyActive = false;
bool g_bootMailPending = false;
bool g_bootMailSent = false;
String g_bootAnomalyReasons = "";
uint32_t g_bootStaConnectedAtMs = 0;

// Lịch sử Cảnh báo lưu Flash NVS ("ecab_hist" - Vòng đệm 16 bản ghi)
constexpr int MAX_HISTORY = 16;
struct HistoryEntry {
  String timeStr;
  uint8_t riskPct;
  uint8_t sev;     // 1=CANH BAO NGUONG, 2=KHAN CAP/GAS, 3=BOOT LOI
  String tag;
  String detail;
};
HistoryEntry g_history[MAX_HISTORY];
int g_histCount = 0;
int g_histHead = 0;
int g_histCursor = 0;
uint32_t g_histClearConfirmMs = 0;
uint32_t g_lastHistorySaveMs = 0;
uint8_t g_prevAlarmMask = 0;

// Quản lý WiFi STA không làm nghẽn SoftAP
enum StaState : uint8_t {
  STA_IDLE,
  STA_CONNECTING,
  STA_CONNECTED,
  STA_RETRY_WAIT
};
StaState g_staState = STA_IDLE;
uint32_t g_staTimerMs = 0;
bool g_ntpConfigured = false;
bool g_needWifiReconnect = false;
bool g_needReboot = false;
uint32_t g_rebootAtMs = 0;

// Trạng thái gửi Email chạy nền (Core 0)
volatile bool g_isSendingMail = false;
uint32_t g_lastEmailMs = 0;
String g_lastMailStatus = "Chưa gửi";
String g_mailSmtpEmail;
String g_mailSmtpPass;
String g_mailRecipient;
String g_pendingSubject;
String g_pendingBody;

// Quản lý Menu 6 trang + Trang xem WiFi/IP nhanh
//   0 = Dashboard Nguy Cơ (HIỂN THỊ) & Cảm biến (1/6)
//   1 = Điện Năng AC PZEM-004T (2/6)
//   2 = Cài đặt ngưỡng & Giao diện (3/6) - 8 mục
//   3 = Phân tích Nguy cơ 0-100%, dT/dt & Thống kê (4/6)
//   4 = Lịch sử Cảnh báo lưu Flash (5/6)
//   5 = Test & Điều khiển (6/6) - 7 mục
uint8_t currentMenuPage = 0;
uint8_t settingCursor = 0; // 0..7 (+ Độ sáng màn hình + Nền Tối/Trắng)
uint8_t g_tftBrightness = 100;
bool g_rtcAvailable = false;
bool g_rtcSyncedNtp = false;
String g_lastOutageFrom = "";
String g_lastOutageTo = "";
uint32_t g_lastAliveSaveMs = 0;
bool isEditingValue = false;
uint8_t testCursor = 0; // 0..6
bool g_showingWifiInfo = false;
bool g_uiNeedsRedraw = false;

// =========================================================================
// 6. CHỐNG DỘI NÚT KHÔNG CHẶN (NON-BLOCKING DEBOUNCE + AUTO-REPEAT)
// =========================================================================
constexpr uint32_t BTN_DEBOUNCE_MS = 35; // Lọc nhiễu/dội 35ms cả nhấn & nhả
constexpr uint32_t BTN_REPEAT_DELAY_MS = 450; // Giữ nút 450ms bắt đầu lặp mượt
constexpr uint32_t BTN_REPEAT_RATE_MS = 130;  // Tốc độ tăng/giảm khi giữ nút

struct DebouncedButton {
  uint8_t pin;
  uint8_t btnIdx; // 1=MENU, 2=MINUS, 3=SELECT, 4=PLUS
  bool lastRaw;
  bool stableState;
  uint32_t lastEdgeMs;
  uint32_t pressStartMs;
  uint32_t lastRepeatMs;
};

DebouncedButton g_buttons[4] = {
    {BTN_MENU_PIN, 1, HIGH, HIGH, 0, 0, 0},
    {BTN_MINUS_PIN, 2, HIGH, HIGH, 0, 0, 0},
    {BTN_SELECT_PIN, 3, HIGH, HIGH, 0, 0, 0}, // GPIO 25 -> SELECT
    {BTN_PLUS_PIN, 4, HIGH, HIGH, 0, 0, 0},   // GPIO 26 -> + / LÊN
};

// Highlight thanh nút không dùng delay()
bool g_btnHighlightActive = false;
uint32_t g_btnHighlightEndMs = 0;

// Còi Buzzer không dùng delay() (Non-blocking)
int g_beepRemaining = 0;
bool g_beepIsOn = false;
uint32_t g_beepNextMs = 0;
uint16_t g_beepOnMs = 30;
uint16_t g_beepOffMs = 45;

// Bộ nhớ đệm chống nhấp nháy màn hình (chỉ vẽ lại ô nào đổi giá trị)
struct DisplayCache {
  String status;
  String cabTemp;
  String cabHum;
  String cableTemp;
  String gas;
  String pzemLine1L, pzemLine1R;
  String pzemLine2L, pzemLine2R;
  String pzemLine3L, pzemLine3R;
  int8_t pzemOnline;
  int8_t alarmDot;
  // Trang 2/5 (Power)
  String pwrU, pwrI, pwrHz, pwrP, pwrE, pwrPF;
  int8_t pwrOnline;
  // Thanh Chỉ số Nguy cơ (chỉ hiển thị) trên Trang 1/6
  String riskPct;
  String riskTier;
  String dtSlope;
  int16_t riskBarW;
  uint16_t riskBarCol;
  // Trang 4/6 (Phân tích Nguy cơ & Thống kê)
  String stMaxCab, stMaxCable, stMaxI, stAlarms, stUp, stIp;
  String stRisk, stSlope, stFactors;
} g_cache;

// =========================================================================
// 7. NGUYÊN MẪU HÀM
// =========================================================================
void loadSettingsFromNVS();
void saveSettingsToNVS();
void applyTftBrightness();
void applyBrightGamma();
void enforceMaxDisplayDrive();
void keepScreenMaxBright();
void syncRtcFromNtp();
void saveAliveTimestampToNVS();
String getFormattedDateTime();
void resetThresholdsDefault();
void startBeep(int times, uint16_t onMs, uint16_t offMs = 45);
void updateBuzzer();
void beepKey(uint8_t btnIdx);
void updateButtons();
void handleButtonAction(uint8_t btnIdx, bool fromPhysical);

void resetDisplayCache();
void drawBootSplash();
void drawBootProgress(int pct, const char *msg);
void drawCurrentPage();
void drawDashboardUI();
void drawPowerUI();
void drawSettingsUI();
void drawStatsUI();
void drawHistoryUI();
void drawTestControlUI();
void drawWifiInfoUI();
void updateLiveValues();
void updatePowerValues();
void updateStatsValues();
void drawButtonBar(bool b1, bool b2, bool b3, bool b4, uint8_t beepType);

void updateThermalRateOfRise(float rawCable, uint32_t now);
void evaluateCumulativeRisk(uint32_t now);
const char *getRiskTierName(uint8_t tier);
uint16_t getRiskTierThemeColor(uint8_t tier);

void loadHistoryFromNVS();
void addHistoryEntry(uint8_t riskPct, uint8_t sev, const String &tag,
                     const String &detail);
void clearHistoryNVS();
String getCompactTimeStr();

const char *resetReasonText(esp_reset_reason_t r);
void evaluateBootAnomalies();
void triggerBootAnomalyEmail(const String &reasons);

void startWiFiManager();
void connectToSavedWiFi();
void updateWiFiManager();
void setupWebServer();
String jsonEscape(const String &s);
String getActiveWebIP();

void checkSerialCommands();
void sendTelemetryToSimulator();
bool isEmailConfigured();
void triggerEmailAlert(const String &reason, bool forceTest = false);
void emailSenderTask(void *pvParameters);
void smtpCallback(SMTP_Status status);

void drawThermometerIcon(int x, int y, uint16_t color);
void drawDropletIcon(int x, int y, uint16_t color);
void drawCableIcon(int x, int y, uint16_t color);
void drawGasIcon(int x, int y, uint16_t color);
void drawBoltIcon(int x, int y, uint16_t color);

// =========================================================================
// 8. GIAO DIỆN WEB CẤU HÌNH (LƯU TRONG PROGMEM - CHẠY OFFLINE CỰC NHANH)
// =========================================================================
const char WEB_DASHBOARD_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="vi">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Electrical Cabinet - Giám sát & Cấu hình</title>
<style>
:root{--bg:#0f172a;--card:#1e293b;--bd:#334155;--txt:#f1f5f9;--mut:#94a3b8;--pri:#0ea5e9;--ok:#22c55e;--warn:#f59e0b;--err:#ef4444;}
*{box-sizing:border-box;margin:0;padding:0;font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;}
body{background:var(--bg);color:var(--txt);padding:12px;max-width:860px;margin:auto;line-height:1.45;}
header{background:linear-gradient(135deg,#0369a1,#0f172a);border:1px solid var(--pri);border-radius:12px;padding:14px 16px;margin-bottom:14px;display:flex;justify-content:space-between;align-items:center;flex-wrap:wrap;gap:8px;}
header h1{font-size:1.25rem;letter-spacing:.3px;color:#38bdf8;}
header p{font-size:.82rem;color:#cbd5e1;}
.badge{padding:5px 11px;border-radius:20px;font-size:.78rem;font-weight:700;background:#1e293b;border:1px solid var(--bd);}
.badge.ok{background:#052e16;color:#4ade80;border-color:#22c55e;}
.badge.err{background:#450a0a;color:#f87171;border-color:#ef4444;animation:pulse 1.2s infinite;}
.risk-card{background:linear-gradient(135deg,#0f172a,#1e293b);border:1px solid #38bdf8;border-radius:12px;padding:14px;margin-bottom:14px;}
.risk-top{display:flex;justify-content:space-between;align-items:center;flex-wrap:wrap;gap:8px;margin-bottom:8px;}
.risk-score{font-size:1.7rem;font-weight:800;}
.bar-bg{width:100%;height:14px;background:#0f172a;border:1px solid var(--bd);border-radius:99px;overflow:hidden;margin-bottom:10px;}
.bar-fill{height:100%;width:0%;transition:width .4s ease,background .4s ease;}
.sub-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(145px,1fr));gap:8px;font-size:.82rem;}
.sub-pill{background:#0f172a;border:1px solid var(--bd);border-radius:8px;padding:7px 9px;}
.boot-warn{background:#451a03;border:1px solid #f59e0b;color:#fde68a;border-radius:10px;padding:10px 12px;margin-bottom:14px;font-size:.85rem;display:none;}
table.htbl{width:100%;border-collapse:collapse;font-size:.8rem;margin-top:8px;}
table.htbl th,table.htbl td{border-bottom:1px solid var(--bd);padding:6px 5px;text-align:left;vertical-align:top;}
table.htbl th{color:#38bdf8;font-size:.74rem;text-transform:uppercase;}
.tbl-wrap{max-height:250px;overflow-y:auto;}
@keyframes pulse{0%,100%{opacity:1}50%{opacity:.6}}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(135px,1fr));gap:10px;margin-bottom:14px;}
.tile{background:var(--card);border:1px solid var(--bd);border-radius:10px;padding:10px 12px;}
.tile .lbl{font-size:.75rem;color:var(--mut);text-transform:uppercase;margin-bottom:4px;}
.tile .val{font-size:1.28rem;font-weight:700;color:#fff;}
.tile .sub{font-size:.72rem;color:var(--mut);margin-top:2px;}
.tile.alert{border-color:var(--err);background:#2a1215;}
.tile.alert .val{color:#fca5a5;}
.card{background:var(--card);border:1px solid var(--bd);border-radius:12px;padding:14px;margin-bottom:14px;}
.card h2{font-size:1rem;color:#38bdf8;margin-bottom:10px;padding-bottom:6px;border-bottom:1px solid var(--bd);display:flex;justify-content:space-between;align-items:center;}
.row{display:grid;grid-template-columns:repeat(auto-fit,minmax(210px,1fr));gap:10px;margin-bottom:10px;}
label{display:block;font-size:.8rem;color:#cbd5e1;margin-bottom:4px;font-weight:600;}
input,select{width:100%;padding:9px 10px;border-radius:8px;border:1px solid #475569;background:#0f172a;color:#fff;font-size:.92rem;}
input:focus{outline:none;border-color:var(--pri);}
.pw-wrap{position:relative;}
.pw-wrap input{padding-right:42px;}
.pw-btn{position:absolute;right:6px;top:50%;transform:translateY(-50%);background:#334155;color:#e2e8f0;border:none;border-radius:6px;padding:4px 8px;font-size:.75rem;cursor:pointer;}
.btns{display:flex;flex-wrap:wrap;gap:8px;margin-top:8px;}
button.btn{padding:9px 14px;border-radius:8px;border:none;font-weight:700;font-size:.86rem;cursor:pointer;color:#fff;background:var(--pri);transition:opacity .15s;}
button.btn:hover{opacity:.9;}
button.btn.ok{background:#16a34a;}
button.btn.warn{background:#d97706;}
button.btn.err{background:#dc2626;}
button.btn.sec{background:#475569;}
.wifi-list{margin:8px 0;max-height:175px;overflow-y:auto;border:1px solid var(--bd);border-radius:8px;display:none;}
.wifi-item{padding:8px 10px;border-bottom:1px solid var(--bd);display:flex;justify-content:space-between;cursor:pointer;font-size:.86rem;}
.wifi-item:hover{background:#0f172a;}
.wifi-item:last-child{border-bottom:none;}
#toast{position:fixed;bottom:16px;right:16px;background:#0284c7;color:#fff;padding:10px 16px;border-radius:10px;font-weight:600;font-size:.86rem;box-shadow:0 6px 20px rgba(0,0,0,.45);display:none;z-index:99;max-width:90vw;}
.info-bar{font-size:.8rem;color:#cbd5e1;display:flex;flex-wrap:wrap;gap:12px;margin-top:6px;}
</style>
</head>
<body>
<header>
  <div>
    <h1>⚡ ELECTRICAL CABINET MONITOR V6.0</h1>
    <p id="hdrSub">Giám sát tủ điện & Chỉ số Nguy cơ Tích lũy (0–100%)</p>
  </div>
  <span id="hdrBadge" class="badge ok">ĐANG KẾT NỐI...</span>
</header>

<div id="bootWarn" class="boot-warn"></div>

<div class="risk-card">
  <div class="risk-top">
    <div>
      <div style="font-size:.75rem;color:#94a3b8;text-transform:uppercase;">Chỉ số Nguy cơ Tích lũy (0–100% — Chỉ hiển thị theo dõi)</div>
      <div class="risk-score" id="vRisk">0% — AN TOAN</div>
    </div>
    <div style="text-align:right;font-size:.82rem;color:#cbd5e1;">
      <div>Tốc độ tăng nhiệt (dT/dt): <b id="vDt" style="color:#38bdf8;">+0.00 °C/phút</b></div>
      <div>Chênh lệch dây/tủ: <b id="vDenv">+0.0 °C</b></div>
    </div>
  </div>
  <div class="bar-bg"><div id="riskBar" class="bar-fill"></div></div>
  <div class="sub-grid">
    <div class="sub-pill">🔥 Nhiệt & dT/dt: <b id="rThm">0%</b></div>
    <div class="sub-pill">💨 Khí Gas / Khói: <b id="rGas">0%</b></div>
    <div class="sub-pill">⚡ Dòng điện AC: <b id="rCur">0%</b></div>
    <div class="sub-pill">📊 Nguy cơ tức thời: <b id="rTgt">0%</b></div>
  </div>
</div>

<div class="grid">
  <div class="tile" id="tCab"><div class="lbl">Nhiệt độ Tủ</div><div class="val" id="vCab">--</div><div class="sub" id="sCab">Ngưỡng: --</div></div>
  <div class="tile" id="tHum"><div class="lbl">Độ ẩm Tủ</div><div class="val" id="vHum">--</div><div class="sub" id="sHum">Ngưỡng: --</div></div>
  <div class="tile" id="tCable"><div class="lbl">Nhiệt Dây dẫn</div><div class="val" id="vCable">--</div><div class="sub" id="sCable">Ngưỡng: --</div></div>
  <div class="tile" id="tGas"><div class="lbl">Khí Gas / Khói</div><div class="val" id="vGas">--</div><div class="sub" id="sGas">Ngưỡng: --</div></div>
  <div class="tile"><div class="lbl">Điện áp AC (U)</div><div class="val" id="vU">--</div><div class="sub" id="sHz">Tần số: --</div></div>
  <div class="tile" id="tCurr"><div class="lbl">Dòng điện (I)</div><div class="val" id="vI">--</div><div class="sub" id="sI">Ngưỡng: --</div></div>
  <div class="tile"><div class="lbl">Công suất (P)</div><div class="val" id="vP">--</div><div class="sub" id="sPF">PF: --</div></div>
  <div class="tile"><div class="lbl">Điện năng (E)</div><div class="val" id="vE">--</div><div class="sub" id="sUp">Uptime: --</div></div>
</div>

<div class="card">
  <h2>Điều khiển nhanh & Trạng thái hệ thống</h2>
  <div class="info-bar">
    <span><b>WiFi STA:</b> <span id="stWifi">--</span></span>
    <span><b>IP mạng:</b> <span id="stIp">--</span></span>
    <span><b>AP Setup:</b> <span id="stAp">192.168.4.1</span></span>
    <span><b>Báo động:</b> <span id="stAlm">0</span> lần</span>
    <span><b>Mail gần nhất:</b> <span id="stMail">--</span></span>
  </div>
  <div class="btns">
    <button class="btn" onclick="doAct('test_mail')">✉ Test Gửi Email</button>
    <button class="btn sec" onclick="doAct('test_beep')">🔔 Test Còi</button>
    <button class="btn warn" id="btnMute" onclick="doAct('toggle_mute')">🔇 Còi: Đang Bật</button>
    <button class="btn ok" id="btnFan" onclick="doAct('toggle_fan')">🌀 Quạt: Tắt</button>
    <button class="btn sec" onclick="doAct('reset_kwh')">↺ Reset kWh</button>
    <button class="btn err" onclick="if(confirm('Khởi động lại ESP32?'))doAct('reboot')">⟳ Reboot ESP32</button>
  </div>
</div>

<div class="card">
  <h2>1. Cài đặt WiFi (Dùng khi đổi mạng hoặc di chuyển tủ điện)</h2>
  <div class="btns" style="margin-top:0;margin-bottom:8px;">
    <button class="btn sec" type="button" onclick="scanWifi()">📡 Quét mạng WiFi xung quanh</button>
  </div>
  <div id="wifiList" class="wifi-list"></div>
  <div class="row">
    <div><label>Tên WiFi (SSID)</label><input id="wSsid" placeholder="Nhập tên WiFi mới"></div>
    <div><label>Mật khẩu WiFi</label>
      <div class="pw-wrap"><input id="wPass" type="password" placeholder="Nhập mật khẩu WiFi"><button class="pw-btn" type="button" onclick="togglePw('wPass',this)">Hiện</button></div>
    </div>
  </div>
  <div class="btns"><button class="btn ok" type="button" onclick="saveWifi()">💾 Lưu & Kết nối WiFi mới</button></div>
</div>

<div class="card">
  <h2>2. Cài đặt Ngưỡng Cảnh Báo (Dòng điện, Nhiệt độ, Gas, Độ ẩm)</h2>
  <div class="row">
    <div><label>⚡ Ngưỡng Dòng điện cảnh báo (A)</label><input id="tCurrIn" type="number" step="0.5" min="0.5" max="100"></div>
    <div><label>🔥 Ngưỡng Nhiệt độ dây dẫn (°C)</label><input id="tCableIn" type="number" step="1" min="35" max="90"></div>
    <div><label>🌡 Ngưỡng Nhiệt độ trong tủ (°C)</label><input id="tCabIn" type="number" step="1" min="30" max="70"></div>
  </div>
  <div class="row">
    <div><label>💨 Ngưỡng Khí Gas / Khói (ADC 800-3500)</label><input id="tGasIn" type="number" step="50" min="800" max="3500"></div>
    <div><label>💧 Ngưỡng Độ ẩm cao (%)</label><input id="tHumIn" type="number" step="1" min="50" max="95"></div>
    <div><label>⏱ Giãn cách gửi Email (giây)</label><input id="eCdIn" type="number" step="10" min="30" max="3600"></div>
  </div>
  <div class="row">
    <div><label>☀ Độ sáng đèn nền TFT (10–100% PWM): <b id="blVal">100%</b></label><input id="blIn" type="range" min="10" max="100" step="10" value="100" oninput="$('blVal').textContent=this.value+'%'"></div>
    <div><label>🖥 Giao diện màn hình TFT</label><select id="thIn"><option value="0">Nền Đen Tuyền (Tương phản cao)</option><option value="1">Nền Trắng Chữ Đen (Sáng rực tối đa)</option></select></div>
  </div>
  <div class="btns">
    <button class="btn ok" type="button" onclick="saveThresh()">💾 Lưu Ngưỡng Cảnh Báo</button>
    <button class="btn sec" type="button" onclick="if(confirm('Khôi phục ngưỡng mặc định?'))doAct('factory_thresholds')">↺ Mặc định</button>
  </div>
</div>

<div class="card">
  <h2>3. Lịch sử Cảnh báo & Bất thường (Lưu bộ nhớ Flash ESP32)</h2>
  <div class="btns" style="margin-top:0;margin-bottom:6px;">
    <button class="btn sec" type="button" onclick="loadHistory()">↺ Tải lại lịch sử</button>
    <button class="btn err" type="button" onclick="if(confirm('Xóa toàn bộ lịch sử cảnh báo trong Flash?'))doAct('clear_history')">🗑 Xóa lịch sử</button>
  </div>
  <div class="tbl-wrap">
    <table class="htbl">
      <thead><tr><th>Thời gian</th><th>Sự kiện</th><th>Risk</th><th>Chi tiết cảm biến</th></tr></thead>
      <tbody id="histBody"><tr><td colspan="4" style="color:#94a3b8;">Đang tải...</td></tr></tbody>
    </table>
  </div>
</div>

<div class="card">
  <h2>4. Cài đặt Email Gửi / Nhận & Mật khẩu ứng dụng Gmail</h2>
  <div class="row">
    <div><label>Email GỬI cảnh báo (Gmail)</label><input id="eFrom" type="email" placeholder="example@gmail.com"></div>
    <div><label>Mật khẩu ứng dụng Gmail (App Password 16 ký tự)</label>
      <div class="pw-wrap"><input id="ePass" type="password" placeholder="xxxx xxxx xxxx xxxx"><button class="pw-btn" type="button" onclick="togglePw('ePass',this)">Hiện</button></div>
    </div>
  </div>
  <div class="row">
    <div><label>Email NHẬN cảnh báo</label><input id="eTo" type="email" placeholder="nguoinhan@gmail.com"></div>
    <div><label>Tên tủ điện</label><input id="dName" placeholder="Tủ điện phân phối chính"></div>
    <div><label>Vị trí lắp đặt</label><input id="dLoc" placeholder="Khu vực A - Xưởng 1"></div>
  </div>
  <div class="btns">
    <button class="btn ok" type="button" onclick="saveEmail()">💾 Lưu Cấu hình Email</button>
    <button class="btn" type="button" onclick="doAct('test_mail')">✉ Gửi Mail Kiểm Tra</button>
  </div>
</div>

<div id="toast"></div>

<script>
const $=id=>document.getElementById(id);
let toastT=null;
function toast(msg,err=false){
  const t=$('toast'); t.textContent=msg;
  t.style.background=err?'#dc2626':'#0284c7';
  t.style.display='block';
  clearTimeout(toastT); toastT=setTimeout(()=>t.style.display='none',3200);
}
function togglePw(id,btn){
  const el=$(id);
  if(el.type==='password'){el.type='text';btn.textContent='Ẩn';}
  else{el.type='password';btn.textContent='Hiện';}
}
async function loadConfig(){
  try{
    const r=await fetch('/api/config'); const c=await r.json();
    $('wSsid').value=c.wifiSsid||''; $('wPass').value=c.wifiPass||'';
    $('tCurrIn').value=c.threshCurrent; $('tCableIn').value=c.threshCable;
    $('tCabIn').value=c.threshCab; $('tGasIn').value=c.threshGas;
    $('tHumIn').value=c.threshHum; $('eCdIn').value=c.cooldownSec;
    if(c.tftBrightness!=null){$('blIn').value=c.tftBrightness; $('blVal').textContent=c.tftBrightness+'%';}
    if(c.lightTheme!=null){$('thIn').value=c.lightTheme?'1':'0';}
    $('eFrom').value=c.authorEmail||''; $('ePass').value=c.authorPass||'';
    $('eTo').value=c.recipientEmail||''; $('dName').value=c.deviceName||'';
    $('dLoc').value=c.deviceLocation||'';
    $('hdrSub').textContent=(c.deviceName||'Electrical Cabinet')+' — '+(c.deviceLocation||'');
  }catch(e){}
}
async function refreshStatus(){
  try{
    const r=await fetch('/api/status'); const d=await r.json();
    $('vCab').textContent=d.tCab==null?'ERR':d.tCab.toFixed(1)+' °C';
    $('sCab').textContent='Ngưỡng: '+d.thCab.toFixed(0)+' °C';
    $('tCab').className='tile'+(d.alCab?' alert':'');

    $('vHum').textContent=d.hum==null?'ERR':d.hum.toFixed(0)+' %';
    $('sHum').textContent='Ngưỡng: '+d.thHum.toFixed(0)+' %';
    $('tHum').className='tile'+(d.alHum?' alert':'');

    $('vCable').textContent=d.tCable==null?'ERR':d.tCable.toFixed(1)+' °C';
    $('sCable').textContent='Ngưỡng: '+d.thCable.toFixed(0)+' °C';
    $('tCable').className='tile'+(d.alCable?' alert':'');

    $('vGas').textContent=d.gas+(d.alGas?' !':'');
    $('sGas').textContent='Ngưỡng: '+d.thGas;
    $('tGas').className='tile'+(d.alGas?' alert':'');

    $('vU').textContent=d.pzemOk?d.u.toFixed(1)+' V':'NO AC';
    $('sHz').textContent=d.pzemOk?('Tần số: '+d.hz.toFixed(1)+' Hz'):'Chưa có AC 220V';
    $('vI').textContent=d.pzemOk?d.i.toFixed(2)+' A':'--';
    $('sI').textContent='Ngưỡng: '+d.thCurr.toFixed(1)+' A';
    $('tCurr').className='tile'+(d.alCurr?' alert':'');
    $('vP').textContent=d.pzemOk?d.p.toFixed(1)+' W':'--';
    $('sPF').textContent=d.pzemOk?('PF: '+d.pf.toFixed(2)):'PF: --';
    $('vE').textContent=d.pzemOk?d.e.toFixed(3)+' kWh':'--';
    $('sUp').textContent='Uptime: '+d.uptime;

    $('stWifi').textContent=d.wifiConnected?(d.wifiSsid+' ('+d.rssi+' dBm)'):'Chưa kết nối ('+d.wifiSsid+')';
    $('stIp').textContent=d.wifiConnected?d.staIp:'Đang phát AP';
    $('stAp').textContent=d.apSsid+' ('+d.apIp+')';
    $('stAlm').textContent=d.alarmCount;
    $('stMail').textContent=d.mailStatus;

    $('btnMute').textContent=d.muted?'🔇 Còi: Đang TẮT (Mute)':'🔊 Còi: Đang BẬT';
    $('btnFan').textContent=d.fan?'🌀 Quạt: Đang BẬT':'🌀 Quạt: Đang TẮT';

    const rc=d.riskTier===3?'#ef4444':d.riskTier===2?'#f97316':d.riskTier===1?'#eab308':'#22c55e';
    $('vRisk').textContent=d.risk.toFixed(0)+'% — '+d.riskName;
    $('vRisk').style.color=rc;
    $('riskBar').style.width=Math.min(100,Math.max(0,d.risk)).toFixed(0)+'%';
    $('riskBar').style.background=rc;
    $('vDt').textContent=(d.dtDt>=0?'+':'')+d.dtDt.toFixed(2)+' °C/phút';
    $('vDt').style.color=d.dtDt>=2.0?'#fb923c':'#38bdf8';
    $('vDenv').textContent=(d.deltaEnv>=0?'+':'')+d.deltaEnv.toFixed(1)+' °C';
    $('rThm').textContent=d.rThermal.toFixed(0)+'%';
    $('rGas').textContent=d.rGas.toFixed(0)+'%';
    $('rCur').textContent=d.rCurrent.toFixed(0)+'%';
    $('rTgt').textContent=d.rTarget.toFixed(0)+'%';

    const bw=$('bootWarn');
    if(d.bootAnomaly&&d.bootMsg){
      bw.style.display='block';
      bw.innerHTML='<b>⚠ BẤT THƯỜNG KHI KHỞI ĐỘNG:</b> '+d.bootMsg;
    }else{bw.style.display='none';}

    const hb=$('hdrBadge');
    if(d.inAlarm){hb.textContent='⚠ CẢNH BÁO VƯỢT NGƯỠNG'; hb.className='badge err';}
    else{hb.textContent='● HỆ THỐNG AN TOÀN'; hb.className='badge ok';}
  }catch(e){}
}
async function loadHistory(){
  try{
    const r=await fetch('/api/history'); const list=await r.json();
    const tb=$('histBody');
    if(!list.length){tb.innerHTML='<tr><td colspan="4" style="color:#94a3b8;">Chưa ghi nhận cảnh báo hay bất thường nào.</td></tr>';return;}
    tb.innerHTML='';
    list.forEach(it=>{
      const tr=document.createElement('tr');
      const col=it.sev>=2?'#f87171':'#fb923c';
      tr.innerHTML='<td>'+it.t+'</td><td><b style="color:'+col+'">'+it.tag+'</b></td><td>'+it.r+'%</td><td>'+it.det+'</td>';
      tb.appendChild(tr);
    });
  }catch(e){}
}
async function scanWifi(){
  const box=$('wifiList'); box.style.display='block';
  box.innerHTML='<div class="wifi-item">Đang quét mạng WiFi xung quanh...</div>';
  try{
    const r=await fetch('/api/scan'); const list=await r.json();
    if(!list.length){box.innerHTML='<div class="wifi-item">Không tìm thấy mạng WiFi nào.</div>';return;}
    box.innerHTML='';
    list.forEach(w=>{
      const div=document.createElement('div'); div.className='wifi-item';
      div.innerHTML='<span><b>'+w.ssid+'</b> '+(w.enc?'🔒':'🔓')+'</span><span>'+w.rssi+' dBm</span>';
      div.onclick=()=>{$('wSsid').value=w.ssid; $('wPass').focus(); toast('Đã chọn WiFi: '+w.ssid);};
      box.appendChild(div);
    });
  }catch(e){box.innerHTML='<div class="wifi-item">Lỗi quét WiFi!</div>';}
}
async function postForm(url,obj){
  const body=new URLSearchParams(obj);
  const r=await fetch(url,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body});
  return await r.json();
}
async function saveWifi(){
  const res=await postForm('/api/save-wifi',{ssid:$('wSsid').value.trim(),pass:$('wPass').value});
  toast(res.msg,!res.ok); setTimeout(refreshStatus,2500);
}
async function saveThresh(){
  const res=await postForm('/api/save-thresholds',{
    curr:$('tCurrIn').value, cable:$('tCableIn').value, cab:$('tCabIn').value,
    gas:$('tGasIn').value, hum:$('tHumIn').value, cd:$('eCdIn').value, bl:$('blIn').value, th:$('thIn').value
  });
  toast(res.msg,!res.ok); loadConfig(); refreshStatus();
}
async function saveEmail(){
  const res=await postForm('/api/save-email',{
    from:$('eFrom').value.trim(), pass:$('ePass').value.trim(),
    to:$('eTo').value.trim(), name:$('dName').value.trim(), loc:$('dLoc').value.trim()
  });
  toast(res.msg,!res.ok); loadConfig();
}
async function doAct(act){
  const res=await postForm('/api/action',{act});
  toast(res.msg,!res.ok);
  if(act==='factory_thresholds') loadConfig();
  if(act==='clear_history') loadHistory();
  refreshStatus();
}
loadConfig(); refreshStatus(); loadHistory();
setInterval(refreshStatus,2000); setInterval(loadHistory,6000);
</script>
</body>
</html>
)rawliteral";

// =========================================================================
// 9. LƯU & NẠP CẤU HÌNH FLASH (NVS PREFERENCES)
// =========================================================================
void loadSettingsFromNVS() {
  prefs.begin("ecab_cfg", true); // read-only
  g_wifiSsid = prefs.getString("w_ssid", DEFAULT_WIFI_SSID);
  g_wifiPass = prefs.getString("w_pass", DEFAULT_WIFI_PASS);
  g_authorEmail = prefs.getString("e_from", DEFAULT_AUTHOR_MAIL);
  g_authorPass = prefs.getString("e_pass", DEFAULT_AUTHOR_PASS);
  g_recipientEmail = prefs.getString("e_to", DEFAULT_RECIPIENT);
  g_deviceName = prefs.getString("d_name", DEFAULT_DEV_NAME);
  g_deviceLocation = prefs.getString("d_loc", DEFAULT_DEV_LOC);
  g_threshCurrent = prefs.getFloat("t_curr", 15.0f);
  g_threshCableTemp = prefs.getFloat("t_cable", 50.0f);
  g_threshCabinetTemp = prefs.getFloat("t_cab", 60.0f);
  g_threshGas = prefs.getInt("t_gas", 2200);
  g_threshHumidity = prefs.getFloat("t_hum", 80.0f);
  g_emailCooldownSec = prefs.getUInt("e_cd", 60);
  g_buzzerMuted = prefs.getBool("mute", false);
  bool v4Init = prefs.getBool("v4_init", false);
  g_tftBrightness = v4Init ? prefs.getUChar("tft_bl", 100) : 100;
  g_lightTheme = prefs.getBool("light_th", false);
  g_lastOutageFrom = prefs.getString("last_alive", "");
  g_prevSessionAlarm = prefs.getBool("last_alm", false);
  prefs.end();
  if (!v4Init) {
    prefs.begin("ecab_cfg", false);
    prefs.putBool("v4_init", true);
    prefs.putUChar("tft_bl", 100);
    prefs.end();
  }

  // Bảo vệ biên an toàn
  g_threshCurrent = constrain(g_threshCurrent, 0.5f, 100.0f);
  g_threshCableTemp = constrain(g_threshCableTemp, 35.0f, 90.0f);
  g_threshCabinetTemp = constrain(g_threshCabinetTemp, 30.0f, 70.0f);
  g_threshGas = constrain(g_threshGas, 800, 3500);
  g_threshHumidity = constrain(g_threshHumidity, 50.0f, 95.0f);
  g_emailCooldownSec =
      constrain(g_emailCooldownSec, (uint32_t)30, (uint32_t)3600);
  g_tftBrightness = constrain(g_tftBrightness, (uint8_t)10, (uint8_t)100);
}

void saveSettingsToNVS() {
  prefs.begin("ecab_cfg", false); // read-write
  prefs.putString("w_ssid", g_wifiSsid);
  prefs.putString("w_pass", g_wifiPass);
  prefs.putString("e_from", g_authorEmail);
  prefs.putString("e_pass", g_authorPass);
  prefs.putString("e_to", g_recipientEmail);
  prefs.putString("d_name", g_deviceName);
  prefs.putString("d_loc", g_deviceLocation);
  prefs.putFloat("t_curr", g_threshCurrent);
  prefs.putFloat("t_cable", g_threshCableTemp);
  prefs.putFloat("t_cab", g_threshCabinetTemp);
  prefs.putInt("t_gas", g_threshGas);
  prefs.putFloat("t_hum", g_threshHumidity);
  prefs.putUInt("e_cd", g_emailCooldownSec);
  prefs.putBool("mute", g_buzzerMuted);
  prefs.putUChar("tft_bl", g_tftBrightness);
  prefs.putBool("light_th", g_lightTheme);
  prefs.end();
  V2Serial.println("[NVS] Da luu toan bo cau hinh vao bo nho Flash!");
}

// Nạp bảng Gamma V3 đẩy sáng vùng trung gian & độ rực màu (từ test_tft_colors)
void applyBrightGamma() {
  static const uint8_t gmctrp1[16] = {
      0x00, 0x0C, 0x04, 0x0A, 0x22, 0x1F, 0x18, 0x1C,
      0x1B, 0x18, 0x22, 0x32, 0x00, 0x01, 0x02, 0x0C};
  static const uint8_t gmctrn1[16] = {
      0x00, 0x0C, 0x04, 0x0A, 0x22, 0x1F, 0x18, 0x1C,
      0x1B, 0x18, 0x22, 0x32, 0x00, 0x01, 0x02, 0x0C};
  tft.sendCommand(ST7735_GMCTRP1, gmctrp1, 16);
  tft.sendCommand(ST7735_GMCTRN1, gmctrn1, 16);
}

// Khóa chế độ SÁNG TỐI ĐA của chip ST7735S (AVDD 5.1V, GVDD ±4.7V, Op-Amp MAX 0x0F, VCOM 0x0A)
void enforceMaxDisplayDrive() {
  constexpr uint8_t CMD_IDMOFF = 0x38;    // Tắt Idle Mode (giữ đủ 65.536 màu sáng)
  uint8_t pwctr1[3] = {0xE0, 0x00, 0x84}; // AVDD=5.1V, GVDD=+4.7V, VCL=-4.7V (Max an toàn)
  uint8_t pwctr3[2] = {0x0F, 0x00};       // Dòng Op-Amp mức TỐI ĐA (111) + Booster nhanh nhất
  uint8_t vmctr1[1] = {0x0A};             // VCOM sáng & tương phản cao
  tft.sendCommand(ST7735_PWCTR1, pwctr1, 3);
  tft.sendCommand(ST7735_PWCTR3, pwctr3, 2);
  tft.sendCommand(ST7735_VMCTR1, vmctr1, 1);
  tft.sendCommand(CMD_IDMOFF);
  tft.sendCommand(ST77XX_NORON);
  tft.sendCommand(ST77XX_DISPON);
}

// Làm tươi liên tục KHÔNG CHỚP (Continuous Solid Block Stream giống 100% test_tft_colors)
// Vì sao bản trước bị nháy nhẹ khi đứng yên không bấm gì?
// -> Do vẽ đè chữ IN ĐẬM 2 lượt (lượt 1 xóa nền x, lượt 2 tô đậm x+1) liên tục lên chữ làm
//    cột pixel x+1 bị chớp giữa màu nền và màu chữ, cộng thêm dht.read() / pzem.voltage()
//    làm ngắt quãng nhịp SPI mỗi 1.5 giây.
// -> Giải pháp: Không bao giờ vẽ đè lại lên chữ khi chữ chưa đổi! Thay vào đó, bơm liên tục
//    luồng SPI bằng cách tô lại đúng các dải màu tĩnh (thanh Header 160x15, đường kẻ phân cách,
//    khung viền Card, hoặc nền 4 nút dưới) — giống hệt lệnh tft.fillRect(0,0,w,38,bg) trong
//    showSolidColorSteady() của test_tft_colors.cpp -> Màn sáng trưng 100% và ĐỨNG YÊN 0% NHÁY!
void keepScreenMaxBright() {
  // 1. Bơm khối pixel SPI liên tục vào các vùng khung/nền tĩnh (tuyệt đối không đè lên chữ!)
  uint16_t hdrCol = COL_HDR_DASH;
  uint16_t lineCol = COL_CYAN;
  if (!g_showingWifiInfo) {
    if (currentMenuPage == 1) {
      hdrCol = g_lightTheme ? 0x03DF : 0x0295;
      lineCol = COL_YELLOW;
    } else if (currentMenuPage == 2) {
      hdrCol = 0x8800;
      lineCol = COL_YELLOW;
    } else if (currentMenuPage == 3) {
      hdrCol = 0x03E0;
      lineCol = COL_GREEN;
    } else if (currentMenuPage == 4) {
      hdrCol = 0x8200;
      lineCol = COL_ORANGE;
    } else if (currentMenuPage == 5) {
      hdrCol = 0x580F;
      lineCol = COL_PINK;
    }
  }

  // Bơm dải màu tĩnh bên phải thanh Header & các viền khung -> Giữ áp SPI cao liên tục mà 0% chớp chữ!
  tft.drawFastHLine(0, 15, 160, lineCol);
  tft.drawFastHLine(0, 102, 160, COL_CARD_BD);
  if (g_showingWifiInfo) {
    tft.drawRoundRect(3, 18, 154, 92, 3, COL_CYAN);
  } else if (currentMenuPage == 0) {
    tft.drawRoundRect(2, 17, 156, 13, 2, COL_CARD_BD);
    tft.drawRect(50, 19, 48, 9, COL_CARD_BD);
    tft.drawRoundRect(2, 32, 156, 30, 3, COL_CARD_BD);
    tft.drawRoundRect(2, 64, 156, 37, 3, COL_CARD_BD);
  } else if (currentMenuPage == 1) {
    tft.drawRoundRect(2, 17, 156, 83, 3, COL_CARD_BD);
    tft.drawFastHLine(6, 84, 148, COL_CARD_BD);
  } else if (currentMenuPage == 3) {
    tft.drawRoundRect(3, 18, 154, 82, 3, COL_CARD_BD);
  } else if (currentMenuPage == 4 && g_histCount <= 0) {
    tft.drawRoundRect(4, 22, 152, 74, 3, COL_CARD_BD);
  }

  // 2. Giữ thanh ghi bơm áp ST7735S ở mức MAX
  enforceMaxDisplayDrive();
}

void applyTftBrightness() {
  // Chân BLK của màn hình TFT đã được nối thẳng vào nguồn 3.3V.
  // Tuyệt đối KHÔNG can thiệp vào GPIO 1 (UART0 TX) để tránh xung đột với chip USB-UART
  // và đảm bảo luôn khóa thanh ghi độ sáng tối đa của ST7735S giống hệt test_tft_colors!
  applyBrightGamma();
  enforceMaxDisplayDrive();
}

void syncRtcFromNtp() {
  if (!g_rtcAvailable || g_rtcSyncedNtp)
    return;
  struct tm ti;
  if (getLocalTime(&ti, 50) && ti.tm_year + 1900 >= 2024) {
    RtcDateTime nowDt(ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday,
                      ti.tm_hour, ti.tm_min, ti.tm_sec);
    rtc.SetDateTime(nowDt);
    g_rtcSyncedNtp = true;
  }
}

void saveAliveTimestampToNVS() {
  String ts = getFormattedDateTime();
  prefs.begin("ecab_cfg", false);
  if (!ts.startsWith("Chua")) {
    prefs.putString("last_alive", ts);
  }
  prefs.putBool("last_alm", g_inAlarmNow);
  prefs.end();
}

// =========================================================================
// 9B. QUẢN LÝ LỊCH SỬ CẢNH BÁO BỀN VỮNG TRONG FLASH NVS ("ecab_hist")
// =========================================================================
String getCompactTimeStr() {
  if (g_rtcAvailable) {
    RtcDateTime dt = rtc.GetDateTime();
    if (dt.Year() >= 2024 && dt.Year() <= 2099) {
      char buf[20];
      snprintf(buf, sizeof(buf), "%02u/%02u %02u:%02u:%02u", dt.Day(),
               dt.Month(), dt.Hour(), dt.Minute(), dt.Second());
      return String(buf);
    }
  }
  struct tm ti;
  if (getLocalTime(&ti, 20) && ti.tm_year + 1900 >= 2024) {
    char buf[20];
    snprintf(buf, sizeof(buf), "%02d/%02d %02d:%02d:%02d", ti.tm_mday,
             ti.tm_mon + 1, ti.tm_hour, ti.tm_min, ti.tm_sec);
    return String(buf);
  }
  uint32_t s = millis() / 1000;
  char buf[20];
  snprintf(buf, sizeof(buf), "UP %02lu:%02lu:%02lu", (unsigned long)(s / 3600),
           (unsigned long)((s % 3600) / 60), (unsigned long)(s % 60));
  return String(buf);
}

void loadHistoryFromNVS() {
  Preferences hp;
  hp.begin("ecab_hist", true);
  g_histCount = constrain(hp.getInt("cnt", 0), 0, MAX_HISTORY);
  g_histHead = constrain(hp.getInt("head", 0), 0, MAX_HISTORY - 1);
  for (int i = 0; i < MAX_HISTORY; ++i) {
    String raw = hp.getString(("h" + String(i)).c_str(), "");
    if (raw.length() == 0) {
      g_history[i] = {"", 0, 0, "", ""};
      continue;
    }
    int p1 = raw.indexOf('|');
    int p2 = (p1 >= 0) ? raw.indexOf('|', p1 + 1) : -1;
    int p3 = (p2 >= 0) ? raw.indexOf('|', p2 + 1) : -1;
    int p4 = (p3 >= 0) ? raw.indexOf('|', p3 + 1) : -1;
    if (p1 > 0 && p2 > p1 && p3 > p2 && p4 > p3) {
      g_history[i].timeStr = raw.substring(0, p1);
      g_history[i].riskPct = (uint8_t)raw.substring(p1 + 1, p2).toInt();
      g_history[i].sev = (uint8_t)raw.substring(p2 + 1, p3).toInt();
      g_history[i].tag = raw.substring(p3 + 1, p4);
      g_history[i].detail = raw.substring(p4 + 1);
    }
  }
  hp.end();
  g_histCursor = 0;
}

void addHistoryEntry(uint8_t riskPct, uint8_t sev, const String &tag,
                     const String &detail) {
  int slot = g_histHead;
  String cleanTag = tag;
  cleanTag.replace("|", "/");
  String cleanDet = detail;
  cleanDet.replace("|", "/");

  HistoryEntry entry;
  entry.timeStr = getCompactTimeStr();
  entry.riskPct = riskPct;
  entry.sev = sev;
  entry.tag = cleanTag;
  entry.detail = cleanDet;

  g_history[slot] = entry;
  g_histHead = (g_histHead + 1) % MAX_HISTORY;
  if (g_histCount < MAX_HISTORY)
    g_histCount++;
  g_histCursor = 0;

  String packed = entry.timeStr + "|" + String(entry.riskPct) + "|" +
                  String(entry.sev) + "|" + entry.tag + "|" + entry.detail;
  Preferences hp;
  hp.begin("ecab_hist", false);
  hp.putString(("h" + String(slot)).c_str(), packed);
  hp.putInt("cnt", g_histCount);
  hp.putInt("head", g_histHead);
  hp.end();
}

void clearHistoryNVS() {
  for (int i = 0; i < MAX_HISTORY; ++i)
    g_history[i] = {"", 0, 0, "", ""};
  g_histCount = 0;
  g_histHead = 0;
  g_histCursor = 0;
  Preferences hp;
  hp.begin("ecab_hist", false);
  hp.clear();
  hp.end();
}

void resetThresholdsDefault() {
  g_threshCableTemp = 50.0f;
  g_threshCabinetTemp = 60.0f;
  g_threshCurrent = 15.0f;
  g_threshGas = 2200;
  g_threshHumidity = 80.0f;
  g_emailCooldownSec = 60;
  g_buzzerMuted = false;
  g_tftBrightness = 100;
  g_lightTheme = false;
  applyTftBrightness();
  saveSettingsToNVS();
}

// =========================================================================
// 10. SETUP
// =========================================================================
void setup() {
  // 0. Ghi nhận nguyên nhân Reset trước khi tắt Brownout Detector lúc khởi động
  g_bootResetReason = esp_reset_reason();
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);

  // 1. Tắt còi ngay lập tức để không kêu khi mới cắm điện
  pinMode(COI1_PIN, OUTPUT);
  digitalWrite(COI1_PIN, LOW);

  // 2. Bật đèn LED trên board ESP32 (GPIO 2) giống hệt test_tft_colors
  //    (KHÔNG đụng vào GPIO 1 / TX0 vì chân BLK đã nối thẳng 3.3V)
  pinMode(ONBOARD_LED_PIN, OUTPUT);
  digitalWrite(ONBOARD_LED_PIN, HIGH);

  // 3. KHỞI TẠO MÀN HÌNH ST7735S NGAY ĐẦU TIÊN (Y HỆT test_tft_colors!)
  SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
  pinMode(TFT_RST, OUTPUT);
  digitalWrite(TFT_RST, LOW);
  delay(30);
  digitalWrite(TFT_RST, HIGH);
  delay(80);

  tft.initR(INITR_BLACKTAB);
  tft.setSPISpeed(10000000); // 10 MHz ổn định tuyệt đối cho cáp bẹ dài
  tft.setRotation(1);        // 160x128 ngang
  tft.setTextWrap(false);
  applyBrightGamma();        // Bảng Gamma đẩy sáng V3
  enforceMaxDisplayDrive();  // Khóa bơm áp AVDD/GVDD + Op-Amp MAX 0x0F + VCOM 0x0A

  // 4. Nạp cấu hình & Lịch sử cảnh báo đã lưu trong Flash NVS
  loadSettingsFromNVS();
  loadHistoryFromNVS();
  tft.fillScreen(COL_BG);
  applyTftBrightness();

  // MÀN HÌNH KHỞI ĐỘNG "Electrical Cabinet" (hiển thị ngay lập tức!)
  drawBootSplash();
  startBeep(1, 55);
  drawBootProgress(20, "Khoi tao RTC & nut...");

  // 6. Khởi tạo nút nhấn (INPUT_PULLUP) & MQ-2 DO
  pinMode(BTN_MENU_PIN, INPUT_PULLUP);
  pinMode(BTN_MINUS_PIN, INPUT_PULLUP);
  pinMode(BTN_SELECT_PIN, INPUT_PULLUP);
  pinMode(BTN_PLUS_PIN, INPUT_PULLUP);
  for (int i = 0; i < 4; ++i) {
    bool s = digitalRead(g_buttons[i].pin);
    g_buttons[i].lastRaw = s;
    g_buttons[i].stableState = s;
  }
  pinMode(MQ2_DO, INPUT_PULLUP);
  analogReadResolution(12);
  analogSetPinAttenuation(MQ2_AO, ADC_11db);
  g_mq2DoSeenHigh = (digitalRead(MQ2_DO) == HIGH);

  // 7. Khởi tạo DS3231 RTC AN TOÀN trên GPIO 19 (SDA) và GPIO 33 (SCL)
  //    QUAN TRỌNG: Phải dò địa chỉ 0x68 trước & dùng rtc.Begin(19, 33) (KHÔNG gọi rtc.Begin()
  //    không tham số vì nó sẽ ghi đè chân I2C về 21/22 làm đụng PZEM-004T!)
  Wire.begin(RTC_SDA_PIN, RTC_SCL_PIN);
  Wire.setTimeOut(40);
  Wire.beginTransmission(0x68);
  bool ds3231Found = (Wire.endTransmission() == 0);
  if (ds3231Found) {
    rtc.Begin(RTC_SDA_PIN, RTC_SCL_PIN);
    bool wasStopped = !rtc.GetIsRunning();
    if (wasStopped) {
      rtc.SetIsRunning(true);
    }
    g_rtcWasInvalidAtBoot = wasStopped || !rtc.IsDateTimeValid();
    RtcDateTime compiled(__DATE__, __TIME__);
    if (!rtc.IsDateTimeValid()) {
      rtc.SetDateTime(compiled);
    }
    RtcDateTime testNow = rtc.GetDateTime();
    g_rtcAvailable = (testNow.Year() >= 2024 && testNow.Year() <= 2099);
    if (g_rtcAvailable) {
      g_lastOutageTo = getFormattedDateTime();
      saveAliveTimestampToNVS();
    }
  } else {
    g_rtcAvailable = false;
  }

  // 8. Khởi tạo UART2 cho PZEM-004T trên GPIO 21 (RX) & GPIO 22 (TX)
  Serial2.begin(9600, SERIAL_8N1, PZEM_RX_PIN, PZEM_TX_PIN);
  delay(20);
  drawBootProgress(35, "Khoi tao cam bien...");

  // Khởi tạo cảm biến DHT22 & DS18B20 (chế độ bất đồng bộ không chặn!)
  dht.begin();
  pinMode(DS_PIN, INPUT_PULLUP);
  dsSensor.begin();
  dsSensor.setWaitForConversion(
      false); // KHÔNG CHẶN 750ms -> Nút nhấn siêu mượt!
  dsSensor.setResolution(12);
  g_dsDeviceCountAtBoot = dsSensor.getDeviceCount();
  dsSensor.requestTemperatures();
  g_dsConversionStarted = true;
  g_dsRequestMs = millis();
  V2Serial.printf("[DS18B20] GPIO %d -> Tim thay %d cam bien\n", DS_PIN,
                dsSensor.getDeviceCount());

  uint32_t t0 = millis();
  while (millis() - t0 < 500) {
    updateBuzzer();
    delay(5);
  }
  drawBootProgress(60, "Phat WiFi & Web Setup...");

  // Khởi động WiFi AP+STA & Web Server cấu hình
  startWiFiManager();
  setupWebServer();

  t0 = millis();
  while (millis() - t0 < 550) {
    updateBuzzer();
    dnsServer.processNextRequest();
    webServer.handleClient();
    delay(5);
  }
  drawBootProgress(100, "He thong san sang!");
  t0 = millis();
  while (millis() - t0 < 600) {
    updateBuzzer();
    dnsServer.processNextRequest();
    webServer.handleClient();
    delay(5);
  }

  // Khóa lại độ sáng MAX ST7735S sau khi WiFi bật & giữ LED ESP32 luôn HIGH
  digitalWrite(ONBOARD_LED_PIN, HIGH);
  applyBrightGamma();
  enforceMaxDisplayDrive();
  applyTftBrightness();

  resetDisplayCache();
  drawDashboardUI();
  drawButtonBar(false, false, false, false, 0);
}

// =========================================================================
// 11. LOOP CHÍNH (NON-BLOCKING -> NÚT SIÊU MƯỢT, WEB PHẢN HỒI TỨC THÌ)
// =========================================================================
void loop() {
  uint32_t now = millis();

  // Luôn giữ đèn LED trên ESP32 (GPIO 2) & chế độ sáng MAX ST7735S ổn định
  digitalWrite(ONBOARD_LED_PIN, HIGH);
  keepScreenMaxBright();

  // Đồng bộ giờ NTP -> DS3231 khi có WiFi & lưu mốc sống mỗi 60s để phát hiện cúp điện
  if (WiFi.status() == WL_CONNECTED && !g_rtcSyncedNtp) {
    syncRtcFromNtp();
  }
  if (now - g_lastAliveSaveMs >= 60000UL) {
    g_lastAliveSaveMs = now;
    saveAliveTimestampToNVS();
  }

  // 1. Phục vụ Web Cấu hình, Captive Portal DNS, Còi & Nút nhấn LIÊN TỤC
  dnsServer.processNextRequest();
  webServer.handleClient();
  updateBuzzer();
  updateButtons();
  updateWiFiManager();

  // Tự động gửi 1 Email nghi ngờ lỗi khởi động ngay khi WiFi STA đã kết nối
  if (WiFi.status() == WL_CONNECTED) {
    if (g_bootStaConnectedAtMs == 0) {
      g_bootStaConnectedAtMs = now;
    }
    if (g_bootMailPending && !g_bootMailSent && !g_isSendingMail &&
        (now - g_bootStaConnectedAtMs >= 1800UL)) {
      g_bootMailPending = false;
      g_bootMailSent = true;
      triggerBootAnomalyEmail(g_bootAnomalyReasons);
    }
  }

  // Tắt highlight nút trên thanh dưới sau 160ms (không dùng delay)
  if (g_btnHighlightActive && now >= g_btnHighlightEndMs) {
    g_btnHighlightActive = false;
    if (!g_showingWifiInfo) {
      drawButtonBar(false, false, false, false, 0);
    }
  }

  // Cập nhật lại giao diện TFT nếu vừa lưu thay đổi từ trang Web
  if (g_uiNeedsRedraw) {
    g_uiNeedsRedraw = false;
    if (g_showingWifiInfo)
      drawWifiInfoUI();
    else
      drawCurrentPage();
  }

  // Khởi động lại nếu người dùng bấm Reboot trên Web
  if (g_needReboot && now >= g_rebootAtMs) {
    ESP.restart();
  }

  // 2. Đọc cảm biến định kỳ — CHIA NHỎ TỪNG BƯỚC (Staggered State Machine)
  //    Mỗi nhịp chỉ đọc 1 cảm biến (~5-20ms) rồi trả quyền ngay cho loop() bơm SPI màn hình,
  //    tuyệt đối KHÔNG đọc dồn DHT22 + DS18B20 + MQ2 + PZEM trong cùng 1 nhịp gây nháy màn hình!
  static uint8_t sensorPhase = 0;
  if (now - lastSensorRead >= 400) {
    lastSensorRead = now;
    sensorPhase = (sensorPhase + 1) % 4;

    if (sensorPhase == 0) {
      // Pha 0: Chỉ đọc nhiệt độ DHT22
      g_tempCabinet = dht.readTemperature();
    } else if (sensorPhase == 1) {
      // Pha 1: Đọc độ ẩm DHT22 & MQ-2 (AO trung bình 8 mẫu + DO mức kích)
      g_humCabinet = dht.readHumidity();
      int mqSum = 0;
      for (int k = 0; k < 8; ++k)
        mqSum += analogRead(MQ2_AO);
      g_mq2Adc = mqSum / 8;
      bool doRawHigh = (digitalRead(MQ2_DO) == HIGH);
      if (doRawHigh) {
        g_mq2DoSeenHigh = true;
      }
      g_mq2DoActive = (!doRawHigh) && (g_mq2DoSeenHigh || g_mq2Adc >= 350);
      g_mq2Alert = (g_mq2Adc >= g_threshGas) || g_mq2DoActive;
      if (!g_mq2Alert && g_mq2Adc > 80 && g_mq2Adc < (g_threshGas * 6) / 10) {
        g_mq2Baseline = (g_mq2Baseline * 7 + g_mq2Adc) / 8;
        g_mq2Baseline = constrain(g_mq2Baseline, 150, max(300, (g_threshGas * 55) / 100));
      }
    } else if (sensorPhase == 2) {
      // Pha 2: Đọc DS18B20 bất đồng bộ (không chặn)
      if (g_dsConversionStarted && (now - g_dsRequestMs >= 760)) {
        float rawCable = dsSensor.getTempCByIndex(0);
        if (rawCable == DEVICE_DISCONNECTED_C || rawCable == 85.0f) {
          if (dsSensor.getDeviceCount() == 0) {
            pinMode(DS_PIN, INPUT_PULLUP);
            dsSensor.begin();
            dsSensor.setWaitForConversion(false);
            dsSensor.setResolution(12);
          }
          if (rawCable == DEVICE_DISCONNECTED_C)
            g_tempCable = DEVICE_DISCONNECTED_C;
        } else {
          g_tempCable = rawCable;
        }
        dsSensor.requestTemperatures();
        g_dsRequestMs = now;
      } else if (!g_dsConversionStarted) {
        dsSensor.requestTemperatures();
        g_dsConversionStarted = true;
        g_dsRequestMs = now;
      }
    } else {
      // Pha 3: Đọc PZEM-004T thông minh (nếu chưa cắm AC 220V thì 6 giây mới dò nhẹ 1 lần)
      static uint8_t pzemFailCount = 0;
      static bool pzemPinsSwapped = false;
      static uint32_t lastPzemTryMs = 0;
      bool shouldPollPzem = !isnan(g_pzemV) || (now - lastPzemTryMs >= 6000UL);
      if (shouldPollPzem) {
        lastPzemTryMs = now;
        g_pzemV = pzem.voltage();
        if (!isnan(g_pzemV)) {
          pzemFailCount = 0;
          g_pzemI = pzem.current();
          keepScreenMaxBright(); // Bơm SPI xen kẽ giữa các lệnh UART
          g_pzemP = pzem.power();
          g_pzemE = pzem.energy();
          keepScreenMaxBright();
          g_pzemHz = pzem.frequency();
          g_pzemPF = pzem.pf();
        } else {
          g_pzemI = g_pzemP = g_pzemE = g_pzemHz = g_pzemPF = NAN;
          pzemFailCount++;
          if (pzemFailCount >= 2) {
            pzemFailCount = 0;
            pzemPinsSwapped = !pzemPinsSwapped;
            uint8_t rxPin = pzemPinsSwapped ? PZEM_TX_PIN : PZEM_RX_PIN;
            uint8_t txPin = pzemPinsSwapped ? PZEM_RX_PIN : PZEM_TX_PIN;
            Serial2.end();
            Serial2.begin(9600, SERIAL_8N1, rxPin, txPin);
          }
        }
      }
    }

    // Cập nhật giá trị MAX & xu hướng nhiệt độ 3 phút
    if (!isnan(g_tempCabinet) && g_tempCabinet > g_maxTempCabinet)
      g_maxTempCabinet = g_tempCabinet;
    if (g_tempCable != DEVICE_DISCONNECTED_C && g_tempCable > g_maxTempCable)
      g_maxTempCable = g_tempCable;
    if (!isnan(g_pzemI) && g_pzemI > g_maxCurrent)
      g_maxCurrent = g_pzemI;
    if (g_mq2Adc > g_maxGasAdc)
      g_maxGasAdc = g_mq2Adc;

    if (isnan(g_refTempCabinet) && !isnan(g_tempCabinet))
      g_refTempCabinet = g_tempCabinet;
    if (isnan(g_refTempCable) && g_tempCable != DEVICE_DISCONNECTED_C)
      g_refTempCable = g_tempCable;
    if (now - g_lastTrendSampleMs >= 180000UL) {
      g_lastTrendSampleMs = now;
      if (!isnan(g_tempCabinet))
        g_refTempCabinet = g_tempCabinet;
      if (g_tempCable != DEVICE_DISCONNECTED_C)
        g_refTempCable = g_tempCable;
    }

    // Mỗi vòng quét đủ 4 cảm biến (~1.6s): tính dT/dt & Chỉ số Nguy cơ Tích lũy (CHỈ ĐỂ HIỂN THỊ!)
    if (sensorPhase == 3) {
      updateThermalRateOfRise(g_tempCable, now);
      evaluateCumulativeRisk(now);
      g_bootFullSweeps++;
      if (!g_bootDiagEvaluated && g_bootFullSweeps >= 2) {
        evaluateBootAnomalies();
      }
    }

    // Đánh giá 5 điều kiện CẢNH BÁO THỰC SỰ theo ngưỡng cài đặt V4
    // (Thang 0-100% ở trên CHỈ HIỂN THỊ, KHÔNG tự phát cảnh báo còi/mail!)
    bool cabHot =
        (!isnan(g_tempCabinet) && g_tempCabinet >= g_threshCabinetTemp);
    bool humHigh = (!isnan(g_humCabinet) && g_humCabinet > g_threshHumidity);
    bool cableHot = (g_tempCable != DEVICE_DISCONNECTED_C &&
                     g_tempCable >= g_threshCableTemp);
    bool overCurrent = (!isnan(g_pzemI) && g_pzemI >= g_threshCurrent);
    bool inAlarm = cabHot || humHigh || cableHot || g_mq2Alert || overCurrent;
    bool shouldBeep = cabHot || cableHot || g_mq2Alert || overCurrent;
    g_inAlarmNow = inAlarm;

    if (cabHot || cableHot || overCurrent || g_mq2Alert)
      g_fanActive = true;

    // Tạo nhãn & lý do khi có vượt ngưỡng thực tế
    uint8_t alarmMask = (cabHot ? 1 : 0) | (humHigh ? 2 : 0) |
                        (cableHot ? 4 : 0) | (g_mq2Alert ? 8 : 0) |
                        (overCurrent ? 16 : 0);
    String reason = "";
    String shortTag = "";
    if (g_mq2Alert) {
      reason += "[RO RI KHI GAS/KHOI] ";
      shortTag = "GAS VUOT NGUONG";
    }
    if (overCurrent) {
      reason += "[QUA DONG TAI] ";
      if (shortTag.length() == 0)
        shortTag = "QUA DONG AC";
    }
    if (cableHot) {
      reason += "[QUA NHIET DAY DAN] ";
      if (shortTag.length() == 0)
        shortTag = "NONG DAY DAN";
    }
    if (cabHot) {
      reason += "[QUA NHIET TU] ";
      if (shortTag.length() == 0)
        shortTag = "QUA NHIET TU";
    }
    if (humHigh) {
      reason += "[DO AM CAO] ";
      if (shortTag.length() == 0)
        shortTag = "DO AM CAO";
    }

    if (inAlarm && !g_wasInAlarm) {
      g_alarmCount++;
      saveAliveTimestampToNVS();
      V2Serial.printf("[ALARM #%lu] T.Tu:%d | Am:%d | T.Day:%d | Gas:%d | "
                    "Dong:%d (I=%.2fA/%.1fA)\n",
                    (unsigned long)g_alarmCount, cabHot, humHigh, cableHot,
                    g_mq2Alert, overCurrent, isnan(g_pzemI) ? 0.0f : g_pzemI,
                    g_threshCurrent);
    } else if (!inAlarm && g_wasInAlarm) {
      saveAliveTimestampToNVS();
    }

    // Lưu lịch sử Flash NVS khi phát sinh cảnh báo mới / thêm loại lỗi mới (giãn cách >= 25s)
    bool newFaultAdded = ((alarmMask & ~g_prevAlarmMask) != 0);
    if (inAlarm && (newFaultAdded || g_lastHistorySaveMs == 0 ||
                    (now - g_lastHistorySaveMs >= 25000UL))) {
      g_lastHistorySaveMs = now;
      char detBuf[56];
      snprintf(detBuf, sizeof(detBuf), "T:%.1f dT:%+.1f G:%d I:%.1fA",
               (g_tempCable != DEVICE_DISCONNECTED_C) ? g_tempCable
               : (isnan(g_tempCabinet) ? 0.0f : g_tempCabinet),
               g_tempSlopeCpm, g_mq2Adc, isnan(g_pzemI) ? 0.0f : g_pzemI);
      uint8_t sev = (g_mq2Alert || overCurrent || cableHot) ? 2 : 1;
      addHistoryEntry((uint8_t)roundf(g_riskIndex), sev, shortTag, String(detBuf));
      if (currentMenuPage == 4 && !g_showingWifiInfo) {
        g_uiNeedsRedraw = true;
      }
    }
    g_prevAlarmMask = alarmMask;
    g_wasInAlarm = inAlarm;

    // Tự động gửi Email cảnh báo theo ngưỡng V4 (có giãn cách cooldown)
    uint32_t cooldownMs = g_emailCooldownSec * 1000UL;
    if (inAlarm &&
        (g_lastEmailMs == 0 || (now - g_lastEmailMs >= cooldownMs))) {
      triggerEmailAlert(reason, false);
    }

    // Cập nhật màn hình KHÔNG NHẤP NHÁY (chỉ vẽ lại ô thay đổi)
    if (!g_showingWifiInfo) {
      if (currentMenuPage == 0)
        updateLiveValues();
      else if (currentMenuPage == 1)
        updatePowerValues();
      else if (currentMenuPage == 3)
        updateStatsValues();
    }

    // CÒI BÁO V6: Khí Gas vượt ngưỡng LUÔN KÊU CẢNH BÁO dù đang ở chế độ MUTE!
    if (g_mq2Alert && !g_prevMq2Alert) {
      startBeep(3, 130, 60);
    } else if (shouldBeep && (!g_buzzerMuted || g_mq2Alert) &&
               g_beepRemaining == 0 && !g_beepIsOn) {
      if (g_mq2Alert)
        startBeep(3, 120, 60);
      else
        startBeep(2, 70, 55);
    }
    g_prevMq2Alert = g_mq2Alert;
  }
}

// =========================================================================
// 12. QUẢN LÝ WIFI AP + STA & CAPTIVE PORTAL WEB SERVER
// =========================================================================
void startWiFiManager() {
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  WiFi.mode(WIFI_AP_STA);
  // Đặt công suất phát WiFi ở mức trung bình (8.5dBm ~ 11dBm) và tắt Wifi Sleep
  // để giảm dòng đỉnh xung RF, giữ đường 3.3V ổn định giúp màn hình TFT sáng trưng!
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  WiFi.setSleep(false);

  IPAddress apIP(192, 168, 4, 1);
  IPAddress apMask(255, 255, 255, 0);
  WiFi.softAPConfig(apIP, apIP, apMask);
  WiFi.softAP(AP_SETUP_SSID, AP_SETUP_PASS, 1, 0, 4);
  delay(100);

  dnsServer.setErrorReplyCode(DNSReplyCode::NoError);
  dnsServer.start(53, "*", WiFi.softAPIP());

  V2Serial.printf("[AP] Phat WiFi cau hinh: SSID='%s' | PASS='%s' | IP=%s\n",
                AP_SETUP_SSID, AP_SETUP_PASS,
                WiFi.softAPIP().toString().c_str());

  connectToSavedWiFi();
}

void connectToSavedWiFi() {
  if (g_wifiSsid.length() == 0 || g_wifiSsid == "TEN_WIFI_CUA_BAN") {
    g_staState = STA_IDLE;
    V2Serial.println("[WIFI] Chua co ten WiFi -> Chi phat AP cau hinh.");
    return;
  }
  WiFi.disconnect(false);
  delay(40);
  WiFi.begin(g_wifiSsid.c_str(), g_wifiPass.c_str());
  g_staState = STA_CONNECTING;
  g_staTimerMs = millis();
  g_ntpConfigured = false;
  V2Serial.printf("[WIFI] Dang ket noi toi '%s'...\n", g_wifiSsid.c_str());
}

void updateWiFiManager() {
  uint32_t now = millis();

  if (g_needWifiReconnect) {
    g_needWifiReconnect = false;
    connectToSavedWiFi();
    return;
  }

  wl_status_t st = WiFi.status();
  if (st == WL_CONNECTED) {
    if (g_staState != STA_CONNECTED) {
      g_staState = STA_CONNECTED;
      if (!g_ntpConfigured) {
        configTime(7 * 3600, 0, "pool.ntp.org", "time.nist.gov");
        g_ntpConfigured = true;
      }
      V2Serial.printf("[WIFI] Da ket noi '%s'! IP=%s | RSSI=%d dBm\n",
                    g_wifiSsid.c_str(), WiFi.localIP().toString().c_str(),
                    WiFi.RSSI());
    }
  } else {
    if (g_staState == STA_CONNECTING && (now - g_staTimerMs >= 18000UL)) {
      // Quá 18 giây chưa kết nối được (ví dụ vừa chuyển sang địa điểm mới)
      // Ngắt quét kênh để WiFi AP Setup chạy mượt mà 100%, thử lại sau 60 giây
      WiFi.disconnect(false);
      g_staState = STA_RETRY_WAIT;
      g_staTimerMs = now;
      V2Serial.println("[WIFI] Khong thay WiFi da luu -> Tam dung ket noi de giu "
                     "AP Setup on dinh (thu lai sau 60s).");
    } else if (g_staState == STA_CONNECTED) {
      g_staState = STA_RETRY_WAIT;
      g_staTimerMs = now;
      V2Serial.println("[WIFI] Mat ket noi WiFi -> Se thu ket noi lai sau 30s.");
    } else if (g_staState == STA_RETRY_WAIT &&
               (now - g_staTimerMs >= 60000UL)) {
      // Chỉ thử kết nối lại khi không có ai đang vào WiFi Setup (hoặc thử nhẹ 1
      // lần)
      if (WiFi.softAPgetStationNum() == 0) {
        connectToSavedWiFi();
      } else {
        g_staTimerMs = now;
      }
    }
  }
}

String getActiveWebIP() {
  if (WiFi.status() == WL_CONNECTED)
    return WiFi.localIP().toString();
  return WiFi.softAPIP().toString();
}

String jsonEscape(const String &s) {
  String out;
  out.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); ++i) {
    char c = s.charAt(i);
    if (c == '\\')
      out += "\\\\";
    else if (c == '"')
      out += "\\\"";
    else if (c == '\n')
      out += "\\n";
    else if (c == '\r')
      out += "\\r";
    else if (c == '\t')
      out += "\\t";
    else
      out += c;
  }
  return out;
}

void setupWebServer() {
  // Trang chủ Web Dashboard & Cấu hình
  webServer.on("/", HTTP_GET, []() {
    webServer.send_P(200, "text/html; charset=utf-8", WEB_DASHBOARD_HTML);
  });

  // Hỗ trợ Captive Portal tự bật trang cài đặt trên Android / iOS / Windows
  auto handleCaptive = []() {
    webServer.sendHeader(
        "Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
    webServer.send(302, "text/plain", "");
  };
  webServer.on("/generate_204", HTTP_GET, handleCaptive);
  webServer.on("/hotspot-detect.html", HTTP_GET, handleCaptive);
  webServer.on("/fwlink", HTTP_GET, handleCaptive);
  webServer.on("/ncsi.txt", HTTP_GET, handleCaptive);
  webServer.on("/connecttest.txt", HTTP_GET, handleCaptive);

  // API trạng thái thời gian thực
  webServer.on("/api/status", HTTP_GET, []() {
    uint32_t s = millis() / 1000;
    char up[24];
    snprintf(up, sizeof(up), "%02lu:%02lu:%02lu", (unsigned long)(s / 3600),
             (unsigned long)((s % 3600) / 60), (unsigned long)(s % 60));

    bool pzemOk = !isnan(g_pzemV);
    bool alCab =
        (!isnan(g_tempCabinet) && g_tempCabinet >= g_threshCabinetTemp);
    bool alHum = (!isnan(g_humCabinet) && g_humCabinet > g_threshHumidity);
    bool alCbl = (g_tempCable != DEVICE_DISCONNECTED_C &&
                  g_tempCable >= g_threshCableTemp);
    bool alCurr = (!isnan(g_pzemI) && g_pzemI >= g_threshCurrent);

    String j = "{";
    j += "\"tCab\":" +
         (isnan(g_tempCabinet) ? String("null") : String(g_tempCabinet, 1));
    j += ",\"hum\":" +
         (isnan(g_humCabinet) ? String("null") : String(g_humCabinet, 1));
    j += ",\"tCable\":" + (g_tempCable == DEVICE_DISCONNECTED_C
                               ? String("null")
                               : String(g_tempCable, 2));
    j += ",\"gas\":" + String(g_mq2Adc);
    j += ",\"pzemOk\":" + String(pzemOk ? "true" : "false");
    j += ",\"u\":" + String(pzemOk ? g_pzemV : 0.0f, 1);
    j += ",\"i\":" + String(pzemOk ? g_pzemI : 0.0f, 3);
    j += ",\"p\":" + String(pzemOk ? g_pzemP : 0.0f, 1);
    j += ",\"e\":" + String(pzemOk ? g_pzemE : 0.0f, 3);
    j += ",\"hz\":" + String(pzemOk ? g_pzemHz : 0.0f, 1);
    j += ",\"pf\":" + String(pzemOk ? g_pzemPF : 0.0f, 2);
    j += ",\"thCab\":" + String(g_threshCabinetTemp, 1);
    j += ",\"thHum\":" + String(g_threshHumidity, 1);
    j += ",\"thCable\":" + String(g_threshCableTemp, 1);
    j += ",\"thGas\":" + String(g_threshGas);
    j += ",\"thCurr\":" + String(g_threshCurrent, 1);
    j += ",\"alCab\":" + String(alCab ? "true" : "false");
    j += ",\"alHum\":" + String(alHum ? "true" : "false");
    j += ",\"alCable\":" + String(alCbl ? "true" : "false");
    j += ",\"alGas\":" + String(g_mq2Alert ? "true" : "false");
    j += ",\"alCurr\":" + String(alCurr ? "true" : "false");
    j += ",\"inAlarm\":" + String(g_inAlarmNow ? "true" : "false");
    j += ",\"muted\":" + String(g_buzzerMuted ? "true" : "false");
    j += ",\"fan\":" + String(g_fanActive ? "true" : "false");
    j += ",\"risk\":" + String(g_riskIndex, 1);
    j += ",\"riskTier\":" + String((unsigned)g_riskTier);
    j += ",\"riskName\":\"" + String(getRiskTierName(g_riskTier)) + "\"";
    j += ",\"rThermal\":" + String(g_riskThermal, 1);
    j += ",\"rGas\":" + String(g_riskGas, 1);
    j += ",\"rCurrent\":" + String(g_riskCurrent, 1);
    j += ",\"rTarget\":" + String(g_riskTarget, 1);
    j += ",\"dtDt\":" + String(g_tempSlopeCpm, 2);
    j += ",\"deltaEnv\":" + String(g_deltaTempEnv, 1);
    j += ",\"bootAnomaly\":" + String(g_bootAnomalyActive ? "true" : "false");
    j += ",\"bootMsg\":\"" + jsonEscape(g_bootAnomalyReasons) + "\"";
    j += ",\"alarmCount\":" + String((unsigned long)g_alarmCount);
    j += ",\"uptime\":\"" + String(up) + "\"";
    j += ",\"wifiConnected\":" +
         String(WiFi.status() == WL_CONNECTED ? "true" : "false");
    j += ",\"wifiSsid\":\"" + jsonEscape(g_wifiSsid) + "\"";
    j += ",\"staIp\":\"" + WiFi.localIP().toString() + "\"";
    j += ",\"rssi\":" + String(WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0);
    j += ",\"apSsid\":\"" + String(AP_SETUP_SSID) + "\"";
    j += ",\"apIp\":\"" + WiFi.softAPIP().toString() + "\"";
    j += ",\"mailStatus\":\"" + jsonEscape(g_lastMailStatus) + "\"";
    j += "}";
    webServer.send(200, "application/json; charset=utf-8", j);
  });

  // API trả về Lịch sử Cảnh báo từ Flash (mới nhất trước)
  webServer.on("/api/history", HTTP_GET, []() {
    String j = "[";
    for (int i = 0; i < g_histCount; ++i) {
      int idx = (g_histHead - 1 - i + MAX_HISTORY) % MAX_HISTORY;
      if (i > 0)
        j += ",";
      j += "{\"t\":\"" + jsonEscape(g_history[idx].timeStr) + "\"";
      j += ",\"r\":" + String((unsigned)g_history[idx].riskPct);
      j += ",\"sev\":" + String((unsigned)g_history[idx].sev);
      j += ",\"tag\":\"" + jsonEscape(g_history[idx].tag) + "\"";
      j += ",\"det\":\"" + jsonEscape(g_history[idx].detail) + "\"}";
    }
    j += "]";
    webServer.send(200, "application/json; charset=utf-8", j);
  });

  // API lấy toàn bộ cấu hình hiện tại để điền vào form Web
  webServer.on("/api/config", HTTP_GET, []() {
    String j = "{";
    j += "\"wifiSsid\":\"" + jsonEscape(g_wifiSsid) + "\"";
    j += ",\"wifiPass\":\"" + jsonEscape(g_wifiPass) + "\"";
    j += ",\"threshCurrent\":" + String(g_threshCurrent, 1);
    j += ",\"threshCable\":" + String(g_threshCableTemp, 1);
    j += ",\"threshCab\":" + String(g_threshCabinetTemp, 1);
    j += ",\"threshGas\":" + String(g_threshGas);
    j += ",\"threshHum\":" + String(g_threshHumidity, 0);
    j += ",\"cooldownSec\":" + String((unsigned long)g_emailCooldownSec);
    j += ",\"tftBrightness\":" + String((unsigned)g_tftBrightness);
    j += ",\"lightTheme\":" + String(g_lightTheme ? "true" : "false");
    j += ",\"authorEmail\":\"" + jsonEscape(g_authorEmail) + "\"";
    j += ",\"authorPass\":\"" + jsonEscape(g_authorPass) + "\"";
    j += ",\"recipientEmail\":\"" + jsonEscape(g_recipientEmail) + "\"";
    j += ",\"deviceName\":\"" + jsonEscape(g_deviceName) + "\"";
    j += ",\"deviceLocation\":\"" + jsonEscape(g_deviceLocation) + "\"";
    j += "}";
    webServer.send(200, "application/json; charset=utf-8", j);
  });

  // API quét WiFi xung quanh
  webServer.on("/api/scan", HTTP_GET, []() {
    int n = WiFi.scanNetworks();
    String j = "[";
    int added = 0;
    for (int i = 0; i < n && added < 15; ++i) {
      String s = WiFi.SSID(i);
      if (s.length() == 0)
        continue;
      if (added > 0)
        j += ",";
      j += "{\"ssid\":\"" + jsonEscape(s) +
           "\",\"rssi\":" + String(WiFi.RSSI(i)) + ",\"enc\":" +
           String(WiFi.encryptionType(i) != WIFI_AUTH_OPEN ? "true" : "false") +
           "}";
      added++;
    }
    j += "]";
    WiFi.scanDelete();
    webServer.send(200, "application/json; charset=utf-8", j);
  });

  // API lưu WiFi mới và kết nối ngay
  webServer.on("/api/save-wifi", HTTP_POST, []() {
    String ssid = webServer.arg("ssid");
    String pass = webServer.arg("pass");
    ssid.trim();
    if (ssid.length() == 0) {
      webServer.send(
          400, "application/json",
          "{\"ok\":false,\"msg\":\"Vui lòng nhập tên WiFi (SSID)!\"}");
      return;
    }
    g_wifiSsid = ssid;
    g_wifiPass = pass;
    saveSettingsToNVS();
    g_needWifiReconnect = true;
    g_uiNeedsRedraw = true;
    startBeep(2, 40, 40);
    webServer.send(200, "application/json; charset=utf-8",
                   "{\"ok\":true,\"msg\":\"Đã lưu WiFi mới! Đang kết nối tới " +
                       jsonEscape(ssid) + "...\"}");
  });

  // API lưu ngưỡng cảnh báo (bao gồm ngưỡng dòng điện A!)
  webServer.on("/api/save-thresholds", HTTP_POST, []() {
    if (webServer.hasArg("curr"))
      g_threshCurrent =
          constrain(webServer.arg("curr").toFloat(), 0.5f, 100.0f);
    if (webServer.hasArg("cable"))
      g_threshCableTemp =
          constrain(webServer.arg("cable").toFloat(), 35.0f, 90.0f);
    if (webServer.hasArg("cab"))
      g_threshCabinetTemp =
          constrain(webServer.arg("cab").toFloat(), 30.0f, 70.0f);
    if (webServer.hasArg("gas"))
      g_threshGas = constrain(webServer.arg("gas").toInt(), 800, 3500);
    if (webServer.hasArg("hum"))
      g_threshHumidity =
          constrain(webServer.arg("hum").toFloat(), 50.0f, 95.0f);
    if (webServer.hasArg("cd"))
      g_emailCooldownSec = constrain((uint32_t)webServer.arg("cd").toInt(),
                                     (uint32_t)30, (uint32_t)3600);
    if (webServer.hasArg("bl")) {
      g_tftBrightness = constrain((uint8_t)webServer.arg("bl").toInt(),
                                  (uint8_t)10, (uint8_t)100);
      applyTftBrightness();
    }
    if (webServer.hasArg("th")) {
      g_lightTheme = (webServer.arg("th").toInt() != 0);
    }
    saveSettingsToNVS();
    g_uiNeedsRedraw = true;
    startBeep(1, 50);
    webServer.send(200, "application/json; charset=utf-8",
                   "{\"ok\":true,\"msg\":\"Đã lưu toàn bộ ngưỡng cảnh báo vào "
                   "bộ nhớ Flash!\"}");
  });

  // API lưu cấu hình Email gửi / nhận / mật khẩu ứng dụng & thông tin thiết bị
  webServer.on("/api/save-email", HTTP_POST, []() {
    if (webServer.hasArg("from"))
      g_authorEmail = webServer.arg("from");
    if (webServer.hasArg("pass"))
      g_authorPass = webServer.arg("pass");
    if (webServer.hasArg("to"))
      g_recipientEmail = webServer.arg("to");
    if (webServer.hasArg("name"))
      g_deviceName = webServer.arg("name");
    if (webServer.hasArg("loc"))
      g_deviceLocation = webServer.arg("loc");
    g_authorEmail.trim();
    g_authorPass.trim();
    g_recipientEmail.trim();
    g_deviceName.trim();
    g_deviceLocation.trim();
    saveSettingsToNVS();
    startBeep(1, 50);
    webServer.send(200, "application/json; charset=utf-8",
                   "{\"ok\":true,\"msg\":\"Đã lưu cấu hình Email gửi/nhận & "
                   "Mật khẩu ứng dụng!\"}");
  });

  // API thao tác nhanh
  webServer.on("/api/action", HTTP_POST, []() {
    String act = webServer.arg("act");
    if (act == "test_mail") {
      if (WiFi.status() != WL_CONNECTED) {
        webServer.send(200, "application/json; charset=utf-8",
                       "{\"ok\":false,\"msg\":\"ESP32 chưa kết nối WiFi có "
                       "Internet để gửi Email!\"}");
        return;
      }
      triggerEmailAlert("Kiểm tra thủ công từ giao diện Web", true);
      webServer.send(200, "application/json; charset=utf-8",
                     "{\"ok\":true,\"msg\":\"Đang gửi Email kiểm tra tới " +
                         jsonEscape(g_recipientEmail) + "...\"}");
    } else if (act == "test_beep") {
      startBeep(2, 100, 60);
      webServer.send(200, "application/json; charset=utf-8",
                     "{\"ok\":true,\"msg\":\"Đã kích hoạt còi kiểm tra!\"}");
    } else if (act == "toggle_mute") {
      g_buzzerMuted = !g_buzzerMuted;
      saveSettingsToNVS();
      g_uiNeedsRedraw = true;
      webServer.send(
          200, "application/json; charset=utf-8",
          String("{\"ok\":true,\"msg\":\"") +
              (g_buzzerMuted ? "Đã tắt âm còi (MUTE)" : "Đã bật lại âm còi") +
              "\"}");
    } else if (act == "toggle_fan") {
      g_fanActive = !g_fanActive;
      g_uiNeedsRedraw = true;
      webServer.send(
          200, "application/json; charset=utf-8",
          String("{\"ok\":true,\"msg\":\"") +
              (g_fanActive ? "Đã bật quạt làm mát" : "Đã tắt quạt làm mát") +
              "\"}");
    } else if (act == "reset_kwh") {
      bool ok = pzem.resetEnergy();
      g_uiNeedsRedraw = true;
      webServer.send(
          200, "application/json; charset=utf-8",
          ok ? "{\"ok\":true,\"msg\":\"Đã Reset chỉ số điện năng (kWh) về 0!\"}"
             : "{\"ok\":false,\"msg\":\"Không Reset được kWh (kiểm tra nguồn "
               "AC 220V PZEM)!\"}");
    } else if (act == "reset_max") {
      g_maxTempCabinet = -99.0f;
      g_maxTempCable = -99.0f;
      g_maxCurrent = 0.0f;
      g_maxGasAdc = 0;
      g_alarmCount = 0;
      g_uiNeedsRedraw = true;
      webServer.send(
          200, "application/json; charset=utf-8",
          "{\"ok\":true,\"msg\":\"Đã xóa thống kê đỉnh & số lần báo động!\"}");
    } else if (act == "clear_history") {
      clearHistoryNVS();
      g_uiNeedsRedraw = true;
      webServer.send(200, "application/json; charset=utf-8",
                     "{\"ok\":true,\"msg\":\"Đã xóa toàn bộ lịch sử cảnh báo trong Flash!\"}");
    } else if (act == "factory_thresholds") {
      resetThresholdsDefault();
      g_uiNeedsRedraw = true;
      webServer.send(
          200, "application/json; charset=utf-8",
          "{\"ok\":true,\"msg\":\"Đã khôi phục toàn bộ ngưỡng về mặc định!\"}");
    } else if (act == "reboot") {
      g_needReboot = true;
      g_rebootAtMs = millis() + 800;
      webServer.send(200, "application/json; charset=utf-8",
                     "{\"ok\":true,\"msg\":\"ESP32 đang khởi động lại...\"}");
    } else {
      webServer.send(400, "application/json; charset=utf-8",
                     "{\"ok\":false,\"msg\":\"Lệnh không hợp lệ\"}");
    }
  });

  webServer.onNotFound(handleCaptive);
  webServer.begin();
  V2Serial.println(
      "[WEB] Web Server cau hinh da san sang tai http://192.168.4.1");
}

// =========================================================================
// 13. CHỐNG DỘI & XỬ LÝ 4 NÚT NHẤN MƯỢT MÀ (ĐÃ HOÁN ĐỔI + <-> SELECT)
// =========================================================================
void updateButtons() {
  uint32_t now = millis();
  for (int i = 0; i < 4; ++i) {
    DebouncedButton &b = g_buttons[i];
    bool raw = digitalRead(b.pin);

    if (raw != b.lastRaw) {
      b.lastRaw = raw;
      b.lastEdgeMs = now;
    }

    // Chỉ chấp nhận đổi trạng thái sau khi giữ ổn định đủ BTN_DEBOUNCE_MS
    // (35ms)
    if ((now - b.lastEdgeMs) >= BTN_DEBOUNCE_MS && raw != b.stableState) {
      b.stableState = raw;
      if (b.stableState == LOW) {
        // Phản hồi TỨC THÌ ngay sườn xuống -> không phải chờ nhả nút!
        b.pressStartMs = now;
        b.lastRepeatMs = now;
        handleButtonAction(b.btnIdx, true);
      }
    }
    // Tự động lặp mượt khi giữ nút (-) hoặc (+) lúc đang chỉnh ngưỡng
    else if (b.stableState == LOW && currentMenuPage == 2 && isEditingValue &&
             (b.btnIdx == 2 || b.btnIdx == 4) &&
             (now - b.pressStartMs >= BTN_REPEAT_DELAY_MS) &&
             (now - b.lastRepeatMs >= BTN_REPEAT_RATE_MS)) {
      b.lastRepeatMs = now;
      handleButtonAction(b.btnIdx, true);
    }
  }
}

void handleButtonAction(uint8_t btnIdx, bool fromPhysical) {
  // 1 = MENU (GPIO 14), 2 = MINUS/- (GPIO 27), 3 = SELECT (GPIO 25), 4 = PLUS/+
  // (GPIO 26)
  bool b1 = (btnIdx == 1), b2 = (btnIdx == 2), b3 = (btnIdx == 3),
       b4 = (btnIdx == 4);

  beepKey(btnIdx);

  // Nếu đang mở popup xem WiFi/IP thì bấm bất kỳ nút nào sẽ quay lại trang 6/6
  if (g_showingWifiInfo) {
    g_showingWifiInfo = false;
    drawTestControlUI();
    return;
  }

  if (btnIdx == 1) {
    // NÚT 1: MENU (GPIO 14)
    if (isEditingValue) {
      isEditingValue = false;
      saveSettingsToNVS();
    }
    g_histClearConfirmMs = 0;
    currentMenuPage = (currentMenuPage + 1) % 6;
    V2Serial.printf("[BTN1 MENU - GPIO14] -> Trang %d/6\n", currentMenuPage + 1);
    drawCurrentPage();
  } else if (btnIdx == 2) {
    // NÚT 2: XUỐNG / TRỪ (-) (GPIO 27)
    V2Serial.println("[BTN2 MINUS - GPIO27]");
    if (currentMenuPage == 2) {
      if (!isEditingValue) {
        settingCursor = (settingCursor + 1) % 8;
      } else {
        if (settingCursor == 0)
          g_threshCableTemp = max(35.0f, g_threshCableTemp - 2.0f);
        else if (settingCursor == 1)
          g_threshCabinetTemp = max(30.0f, g_threshCabinetTemp - 2.0f);
        else if (settingCursor == 2)
          g_threshCurrent = max(0.5f, g_threshCurrent - 0.5f);
        else if (settingCursor == 3)
          g_threshGas = max(800, g_threshGas - 100);
        else if (settingCursor == 4)
          g_threshHumidity = max(50.0f, g_threshHumidity - 5.0f);
        else if (settingCursor == 5)
          g_buzzerMuted = !g_buzzerMuted;
        else if (settingCursor == 6) {
          g_tftBrightness = (g_tftBrightness > 10) ? (g_tftBrightness - 10) : 10;
          applyTftBrightness();
        } else if (settingCursor == 7) {
          g_lightTheme = !g_lightTheme;
        }
      }
      drawSettingsUI();
    } else if (currentMenuPage == 4) {
      if (g_histCount > 0) {
        g_histCursor = (g_histCursor + 1) % g_histCount;
        g_histClearConfirmMs = 0;
        drawHistoryUI();
      }
    } else if (currentMenuPage == 5) {
      testCursor = (testCursor + 1) % 7;
      drawTestControlUI();
    } else if (currentMenuPage == 0) {
      currentMenuPage = 1;
      drawCurrentPage();
    } else if (currentMenuPage == 1) {
      currentMenuPage = 0;
      drawCurrentPage();
    }
  } else if (btnIdx == 3) {
    // NÚT 3: SELECT (GPIO 25 — ĐÃ ĐỔI TỪ NÚT + SANG SELECT!)
    V2Serial.println("[BTN3 SELECT - GPIO25]");
    if (currentMenuPage == 0) {
      g_buzzerMuted = !g_buzzerMuted;
      saveSettingsToNVS();
      updateLiveValues();
    } else if (currentMenuPage == 1) {
      if (pzem.resetEnergy()) {
        V2Serial.println("[PZEM-004T] Da Reset chi so dien nang (kWh) ve 0!");
      }
      updatePowerValues();
    } else if (currentMenuPage == 2) {
      if (settingCursor == 5) {
        g_buzzerMuted = !g_buzzerMuted;
        isEditingValue = false;
        saveSettingsToNVS();
      } else if (settingCursor == 7) {
        g_lightTheme = !g_lightTheme;
        isEditingValue = false;
        saveSettingsToNVS();
      } else {
        isEditingValue = !isEditingValue;
        if (!isEditingValue)
          saveSettingsToNVS(); // Lưu vào Flash ngay khi bấm SEL xác nhận!
      }
      drawSettingsUI();
    } else if (currentMenuPage == 3) {
      g_maxTempCabinet = -99.0f;
      g_maxTempCable = -99.0f;
      g_maxCurrent = 0.0f;
      g_maxGasAdc = 0;
      g_maxTempSlopeCpm = 0.0f;
      g_alarmCount = 0;
      resetDisplayCache();
      updateStatsValues();
    } else if (currentMenuPage == 4) {
      if (g_histCount > 0) {
        uint32_t nowMs = millis();
        if (g_histClearConfirmMs != 0 && nowMs <= g_histClearConfirmMs) {
          clearHistoryNVS();
          g_histClearConfirmMs = 0;
          startBeep(2, 60, 45);
          tft.fillRect(0, 16, 160, 86, COL_BG);
        } else {
          g_histClearConfirmMs = nowMs + 4000UL;
        }
        drawHistoryUI();
      }
    } else if (currentMenuPage == 5) {
      if (testCursor == 0)
        startBeep(3, 120, 60);
      else if (testCursor == 1)
        g_fanActive = !g_fanActive;
      else if (testCursor == 2) {
        pzem.resetEnergy();
        V2Serial.println("[PZEM-004T] Reset Energy OK!");
      } else if (testCursor == 3)
        triggerEmailAlert("Test thu cong tu Menu 6/6", true);
      else if (testCursor == 4) {
        g_showingWifiInfo = true;
        drawWifiInfoUI();
        return;
      } else if (testCursor == 5) {
        clearHistoryNVS();
        startBeep(2, 60, 45);
      } else if (testCursor == 6)
        resetThresholdsDefault();
      drawTestControlUI();
    }
  } else if (btnIdx == 4) {
    // NÚT 4: LÊN / CỘNG (+) (GPIO 26 — ĐÃ ĐỔI TỪ NÚT SELECT SANG +!)
    V2Serial.println("[BTN4 PLUS - GPIO26]");
    if (currentMenuPage == 2) {
      if (!isEditingValue) {
        settingCursor = (settingCursor == 0) ? 7 : (settingCursor - 1);
      } else {
        if (settingCursor == 0)
          g_threshCableTemp = min(90.0f, g_threshCableTemp + 2.0f);
        else if (settingCursor == 1)
          g_threshCabinetTemp = min(70.0f, g_threshCabinetTemp + 2.0f);
        else if (settingCursor == 2)
          g_threshCurrent = min(100.0f, g_threshCurrent + 0.5f);
        else if (settingCursor == 3)
          g_threshGas = min(3500, g_threshGas + 100);
        else if (settingCursor == 4)
          g_threshHumidity = min(95.0f, g_threshHumidity + 5.0f);
        else if (settingCursor == 5)
          g_buzzerMuted = !g_buzzerMuted;
        else if (settingCursor == 6) {
          g_tftBrightness = (g_tftBrightness < 100) ? (g_tftBrightness + 10) : 100;
          applyTftBrightness();
        } else if (settingCursor == 7) {
          g_lightTheme = !g_lightTheme;
        }
      }
      drawSettingsUI();
    } else if (currentMenuPage == 4) {
      if (g_histCount > 0) {
        g_histCursor = (g_histCursor == 0) ? (g_histCount - 1) : (g_histCursor - 1);
        g_histClearConfirmMs = 0;
        drawHistoryUI();
      }
    } else if (currentMenuPage == 5) {
      testCursor = (testCursor == 0) ? 6 : (testCursor - 1);
      drawTestControlUI();
    } else if (currentMenuPage == 0 || currentMenuPage == 1) {
      currentMenuPage = 2; // Vào nhanh trang Cài đặt
      drawCurrentPage();
    }
  }

  drawButtonBar(b1, b2, b3, b4, btnIdx);
  sendTelemetryToSimulator();
  if (fromPhysical) {
    g_btnHighlightActive = true;
    g_btnHighlightEndMs = millis() + 160;
  } else {
    drawButtonBar(false, false, false, false, 0);
  }
}

void drawCurrentPage() {
  resetDisplayCache();
  if (currentMenuPage == 0) {
    drawDashboardUI();
  } else if (currentMenuPage == 1) {
    drawPowerUI();
  } else if (currentMenuPage == 2) {
    tft.fillRect(0, 16, 160, 86, COL_BG);
    drawSettingsUI();
  } else if (currentMenuPage == 3) {
    drawStatsUI();
  } else if (currentMenuPage == 4) {
    tft.fillRect(0, 16, 160, 86, COL_BG);
    drawHistoryUI();
  } else {
    tft.fillRect(0, 16, 160, 86, COL_BG);
    drawTestControlUI();
  }
}

void resetDisplayCache() {
  g_cache.status = "";
  g_cache.cabTemp = "";
  g_cache.cabHum = "";
  g_cache.cableTemp = "";
  g_cache.gas = "";
  g_cache.pzemLine1L = "";
  g_cache.pzemLine1R = "";
  g_cache.pzemLine2L = "";
  g_cache.pzemLine2R = "";
  g_cache.pzemLine3L = "";
  g_cache.pzemLine3R = "";
  g_cache.pzemOnline = -1;
  g_cache.alarmDot = -1;
  g_cache.riskPct = "";
  g_cache.riskTier = "";
  g_cache.dtSlope = "";
  g_cache.riskBarW = -1;
  g_cache.riskBarCol = 0;
  g_cache.pwrU = "";
  g_cache.pwrI = "";
  g_cache.pwrHz = "";
  g_cache.pwrP = "";
  g_cache.pwrE = "";
  g_cache.pwrPF = "";
  g_cache.pwrOnline = -1;
  g_cache.stMaxCab = "";
  g_cache.stMaxCable = "";
  g_cache.stMaxI = "";
  g_cache.stAlarms = "";
  g_cache.stUp = "";
  g_cache.stIp = "";
  g_cache.stRisk = "";
  g_cache.stSlope = "";
  g_cache.stFactors = "";
}

// =========================================================================
// 14. MÀN HÌNH KHỞI ĐỘNG "Electrical Cabinet"
// =========================================================================
void drawBootSplash() {
  tft.fillScreen(COL_PURE_BLACK);
  tft.drawRect(0, 0, 160, 128, COL_CYAN);
  tft.drawRect(1, 1, 158, 126, COL_CYAN);

  // Biểu tượng tia sét điện nổi bật
  tft.fillCircle(80, 17, 9, 0x0214);
  tft.drawCircle(80, 17, 9, COL_YELLOW);
  drawBoltIcon(78, 12, COL_YELLOW);

  // Chữ lớn "Electrical Cabinet" tương phản tuyệt đối giống test_tft_colors
  tft.setTextSize(2);
  tft.setTextColor(COL_PURE_WHITE, COL_PURE_BLACK);
  tft.setCursor(20, 32);
  tft.print("Electrical");

  tft.setTextColor(COL_CYAN, COL_PURE_BLACK);
  tft.setCursor(38, 52);
  tft.print("Cabinet");

  tft.drawFastHLine(14, 72, 132, COL_CYAN);
  tft.setTextSize(1);
  tft.setTextColor(COL_YELLOW, COL_PURE_BLACK);
  tft.setCursor(26, 76);
  tft.print("RISK MONITOR V6.0");

  tft.drawRoundRect(16, 90, 128, 10, 3, COL_CYAN);
  tft.fillRect(18, 92, 124, 6, COL_PURE_BLACK);
}

void drawBootProgress(int pct, const char *msg) {
  pct = constrain(pct, 0, 100);
  int fillW = (124 * pct) / 100;
  if (fillW > 0)
    tft.fillRect(18, 92, fillW, 6, COL_GREEN);

  tft.fillRect(10, 105, 140, 14, COL_PURE_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(COL_PURE_WHITE, COL_PURE_BLACK);
  int len = strlen(msg);
  int x = max(8, (160 - len * 6) / 2);
  tft.setCursor(x, 108);
  tft.print(msg);
}

// =========================================================================
// 15. ĐỒNG BỘ SERIAL (TƯƠNG THÍCH NGƯỢC GIẢ LẬP PC)
// =========================================================================
void sendTelemetryToSimulator() {
  uint32_t uptimeSec = millis() / 1000;
  V2Serial.printf(
      "[SIM:DATA:%.1f:%.1f:%.2f:%d:%d:%d:%.1f:%.1f:%d:%.1f:%d:%d:%d:%d:%.1f:%."
      "2f:%d:%lu:%d:%lu:%.1f:%.3f:%.1f:%.3f:%.1f:%.2f]\n",
      isnan(g_tempCabinet) ? -999.0f : g_tempCabinet,
      isnan(g_humCabinet) ? -999.0f : g_humCabinet,
      (g_tempCable == DEVICE_DISCONNECTED_C) ? -999.0f : g_tempCable, g_mq2Adc,
      g_mq2Alert ? 1 : 0, currentMenuPage, g_threshCableTemp,
      g_threshCabinetTemp, g_threshGas, g_threshHumidity, g_buzzerMuted ? 1 : 0,
      settingCursor, isEditingValue ? 1 : 0, testCursor,
      (g_maxTempCabinet < -50.0f) ? 0.0f : g_maxTempCabinet,
      (g_maxTempCable < -50.0f) ? 0.0f : g_maxTempCable, g_maxGasAdc,
      (unsigned long)g_alarmCount, g_fanActive ? 1 : 0,
      (unsigned long)uptimeSec, isnan(g_pzemV) ? -1.0f : g_pzemV,
      isnan(g_pzemI) ? -1.0f : g_pzemI, isnan(g_pzemP) ? -1.0f : g_pzemP,
      isnan(g_pzemE) ? -1.0f : g_pzemE, isnan(g_pzemHz) ? -1.0f : g_pzemHz,
      isnan(g_pzemPF) ? -1.0f : g_pzemPF);
}

void checkSerialCommands() {
  if (V2Serial.available()) {
    String cmd = V2Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd == "CMD:BTN1")
      handleButtonAction(1, false);
    else if (cmd == "CMD:BTN2")
      handleButtonAction(2, false);
    else if (cmd == "CMD:BTN3")
      handleButtonAction(3, false);
    else if (cmd == "CMD:BTN4")
      handleButtonAction(4, false);
    else if (cmd == "CMD:TESTMAIL" || cmd == "TESTMAIL")
      triggerEmailAlert("Kiem tra thu cong qua Serial", true);
    else if (cmd == "CMD:IP") {
      V2Serial.printf(
          "[WEB] AP: %s (Pass: %s) -> http://%s | STA (%s): http://%s\n",
          AP_SETUP_SSID, AP_SETUP_PASS, WiFi.softAPIP().toString().c_str(),
          g_wifiSsid.c_str(), WiFi.localIP().toString().c_str());
    }
  }
}

// =========================================================================
// 16. TRANG 0: DASHBOARD MÔI TRƯỜNG & AC (1/5) — CHỐNG NHẤP NHÁY 100%
// =========================================================================
// Vẽ chữ IN ĐẬM 2px siêu rõ + chống nhấp nháy tuyệt đối
static void drawBoldText(int x, int y, const char *txt, uint16_t fg, uint8_t sz = 1) {
  tft.setTextSize(sz);
  tft.setTextColor(fg);
  tft.setCursor(x, y);
  tft.print(txt);
  tft.setCursor(x + 1, y);
  tft.print(txt);
}

// Chỉ vẽ lại ô chữ KHI GIÁ TRỊ THỰC SỰ THAY ĐỔI, và khi vẽ thì in đè trực tiếp kèm nền
// (không gọi fillRect xóa đen toàn bộ ô chữ trước khi in) -> Đứng yên 0% nháy, đổi số 0% chớp!
static void drawCachedBoldText(int x, int y, int boxW, int boxH, const char *txt,
                               uint16_t fg, uint16_t bg, String &prevKey, uint8_t sz = 1) {
  String key = String(fg) + "|" + String(bg) + "|" + String(sz) + "|" + String(txt);
  if (key == prevKey)
    return; // Giá trị không đổi -> Tuyệt đối không vẽ đè lại để chữ đứng yên 100% không rung/nháy!
  prevKey = key;

  // In chữ nét đơn rõ nét kèm nền trực tiếp (setTextColor(fg, bg)) giống hệt test_tft_colors!
  // Và chỉ xóa phần đuôi bên phải nếu chuỗi mới ngắn hơn boxW -> Không bao giờ nháy chữ!
  int charW = 6 * sz;
  int curPx = strlen(txt) * charW;
  tft.setTextSize(sz);
  tft.setTextColor(fg, bg);
  tft.setCursor(x, y);
  tft.print(txt);
  if (curPx < boxW) {
    tft.fillRect(x + curPx, y, boxW - curPx, boxH, bg);
  }
}

void drawDashboardUI() {
  tft.fillScreen(COL_BG);

  tft.fillRect(0, 0, 160, 15, COL_HDR_DASH);
  tft.drawFastHLine(0, 15, 160, COL_CYAN);

  drawBoltIcon(4, 2, COL_YELLOW);
  drawBoldText(15, 4, "TU DIEN 1/6", COL_WHITE);

  // Thanh Chỉ số Nguy cơ Tích lũy 0-100% (Y=17..30 — CHỈ HIỂN THỊ)
  tft.fillRoundRect(2, 17, 156, 13, 2, COL_CARD_BG);
  tft.drawRoundRect(2, 17, 156, 13, 2, COL_CARD_BD);
  tft.drawRect(50, 19, 48, 9, COL_CARD_BD);

  // Card 1 (Y=32..62): Cảm biến Môi trường & An toàn
  tft.fillRoundRect(2, 32, 156, 30, 3, COL_CARD_BG);
  tft.drawRoundRect(2, 32, 156, 30, 3, COL_CARD_BD);
  drawThermometerIcon(4, 34, TH_CYAN);
  drawBoldText(13, 35, "TU:", TH_WHITE);
  drawDropletIcon(84, 34, TH_CYAN);
  drawBoldText(93, 35, "AM:", TH_WHITE);

  drawCableIcon(4, 48, TH_ORANGE);
  drawBoldText(13, 49, "DAY:", TH_ORANGE);
  drawGasIcon(84, 48, TH_YELLOW);
  drawBoldText(93, 49, "GAS:", TH_YELLOW);

  // Card 2 (Y=64..101): Điện năng AC PZEM-004T & dT/dt
  tft.fillRoundRect(2, 64, 156, 37, 3, COL_CARD_BG);
  tft.drawRoundRect(2, 64, 156, 37, 3, COL_CARD_BD);
  drawBoldText(6, 67, "AC PZEM", TH_CYAN);

  updateLiveValues();
  drawButtonBar(false, false, false, false, 0);
}

void updateLiveValues() {
  char buf[28];
  bool cabHot = (!isnan(g_tempCabinet) && g_tempCabinet >= g_threshCabinetTemp);
  bool humHigh = (!isnan(g_humCabinet) && g_humCabinet > g_threshHumidity);
  bool cableHot = (g_tempCable != DEVICE_DISCONNECTED_C &&
                   g_tempCable >= g_threshCableTemp);
  bool overCurrent = (!isnan(g_pzemI) && g_pzemI >= g_threshCurrent);

  const char *stTxt = "READY";
  uint16_t stCol = COL_GREEN;
  if (g_mq2Alert) {
    stTxt = "GAS!";
    stCol = COL_RED;
  } else if (overCurrent) {
    stTxt = "OV-I!";
    stCol = COL_RED;
  } else if (g_buzzerMuted) {
    stTxt = "MUTE";
    stCol = COL_ORANGE;
  } else if (g_bootAnomalyActive) {
    stTxt = "BOOT!";
    stCol = COL_YELLOW;
  } else if (g_fanActive) {
    stTxt = "FAN";
    stCol = COL_CYAN;
  }
  drawCachedBoldText(92, 4, 48, 8, stTxt, stCol, COL_HDR_DASH, g_cache.status);

  // 0. Thanh Chỉ số Nguy cơ Tích lũy 0-100% (CHỈ HIỂN THỊ, KHÔNG KÍCH BÁO ĐỘNG)
  int rPct = constrain((int)roundf(g_riskIndex), 0, 100);
  uint16_t rCol = getRiskTierThemeColor(g_riskTier);
  snprintf(buf, sizeof(buf), "RK:%d%%", rPct);
  drawCachedBoldText(4, 20, 45, 8, buf, rCol, COL_CARD_BG, g_cache.riskPct);

  int16_t barW = (46 * rPct) / 100;
  if (barW != g_cache.riskBarW || rCol != g_cache.riskBarCol) {
    g_cache.riskBarW = barW;
    g_cache.riskBarCol = rCol;
    tft.fillRect(51, 20, 46, 7, COL_CARD_BG);
    if (barW > 0)
      tft.fillRect(51, 20, barW, 7, rCol);
  }
  drawCachedBoldText(100, 20, 56, 8, getRiskTierName(g_riskTier), rCol,
                     COL_CARD_BG, g_cache.riskTier);

  // 1. Nhiệt độ tủ & Độ ẩm tủ
  if (!isnan(g_tempCabinet))
    snprintf(buf, sizeof(buf), "%.1fC", g_tempCabinet);
  else
    snprintf(buf, sizeof(buf), "ERR");
  drawCachedBoldText(33, 35, 48, 9, buf,
                     isnan(g_tempCabinet) || cabHot ? TH_RED : TH_GREEN,
                     COL_CARD_BG, g_cache.cabTemp);

  if (!isnan(g_humCabinet))
    snprintf(buf, sizeof(buf), "%.0f%%", g_humCabinet);
  else
    snprintf(buf, sizeof(buf), "ERR");
  drawCachedBoldText(113, 35, 42, 9, buf,
                     isnan(g_humCabinet) ? TH_RED : (humHigh ? TH_ORANGE : TH_CYAN),
                     COL_CARD_BG, g_cache.cabHum);

  // 2. Nhiệt độ dây & Khí Gas
  if (g_tempCable != DEVICE_DISCONNECTED_C)
    snprintf(buf, sizeof(buf), "%.1fC", g_tempCable);
  else
    snprintf(buf, sizeof(buf), "ERR");
  drawCachedBoldText(39, 49, 42, 9, buf,
                     (g_tempCable == DEVICE_DISCONNECTED_C || cableHot) ? TH_RED : TH_YELLOW,
                     COL_CARD_BG, g_cache.cableTemp);

  if (g_mq2Alert)
    snprintf(buf, sizeof(buf), "GAS!");
  else
    snprintf(buf, sizeof(buf), "%d", g_mq2Adc);
  drawCachedBoldText(119, 49, 36, 9, buf, g_mq2Alert ? TH_RED : TH_GREEN,
                     COL_CARD_BG, g_cache.gas);

  // 3. Tốc độ tăng nhiệt dT/dt ở góc phải Card 2
  snprintf(buf, sizeof(buf), "dT:%+.1f/m", g_tempSlopeCpm);
  uint16_t dtCol = (g_tempSlopeCpm >= 3.5f) ? TH_RED
                   : (g_tempSlopeCpm >= 1.5f ? TH_ORANGE : TH_CYAN);
  drawCachedBoldText(80, 67, 74, 8, buf, dtCol, COL_CARD_BG, g_cache.dtSlope);

  // 4. PZEM-004T AC 100A
  int8_t onlineNow = isnan(g_pzemV) ? 0 : 1;
  if (onlineNow != g_cache.pzemOnline) {
    g_cache.pzemOnline = onlineNow;
    tft.fillRect(5, 76, 150, 23, COL_CARD_BG);
    g_cache.pzemLine1L = "";
    g_cache.pzemLine1R = "";
    g_cache.pzemLine2L = "";
    g_cache.pzemLine2R = "";
  }
  if (onlineNow == 0) {
    drawCachedBoldText(8, 78, 144, 9, "CHUA CO AC 220V", TH_RED, COL_CARD_BG,
                       g_cache.pzemLine1L);
    drawCachedBoldText(8, 89, 144, 9, "HOAC LOI RX/TX PZEM", TH_RED, COL_CARD_BG,
                       g_cache.pzemLine2L);
  } else {
    snprintf(buf, sizeof(buf), "U:%.1fV", g_pzemV);
    drawCachedBoldText(6, 78, 74, 9, buf, TH_YELLOW, COL_CARD_BG, g_cache.pzemLine1L);

    snprintf(buf, sizeof(buf), "I:%.2fA", g_pzemI);
    drawCachedBoldText(84, 78, 70, 9, buf, overCurrent ? TH_RED : TH_CYAN,
                       COL_CARD_BG, g_cache.pzemLine1R);

    snprintf(buf, sizeof(buf), "P:%.1fW", g_pzemP);
    drawCachedBoldText(6, 89, 74, 9, buf, TH_GREEN, COL_CARD_BG, g_cache.pzemLine2L);

    snprintf(buf, sizeof(buf), "E:%.2fkWh", g_pzemE);
    drawCachedBoldText(84, 89, 72, 9, buf, TH_ORANGE, COL_CARD_BG, g_cache.pzemLine2R);
  }

  // Đèn chấm trên góc phải giữ theo CẢNH BÁO NGƯỠNG THỰC TẾ của V4
  int8_t dotNow =
      (cabHot || humHigh || cableHot || g_mq2Alert || overCurrent) ? 1 : 0;
  if (dotNow != g_cache.alarmDot) {
    g_cache.alarmDot = dotNow;
    tft.fillCircle(150, 7, 3, dotNow ? COL_RED : COL_GREEN);
  }
}

// =========================================================================
// 17. TRANG 1: ĐIỆN NĂNG AC PZEM-004T 100A (2/5) — CHỮ TO SIZE 2 SIÊU RÕ!
// =========================================================================
void drawPowerUI() {
  tft.fillScreen(COL_BG);

  tft.fillRect(0, 0, 160, 15, g_lightTheme ? 0x03DF : 0x0295);
  tft.drawFastHLine(0, 15, 160, COL_YELLOW);
  drawBoltIcon(4, 2, COL_YELLOW);
  drawBoldText(15, 4, "DIEN AC PZEM 2/6", COL_WHITE);

  tft.fillRoundRect(2, 17, 156, 83, 3, COL_CARD_BG);
  tft.drawRoundRect(2, 17, 156, 83, 3, COL_CARD_BD);

  drawBoldText(7, 24, "U:", TH_WHITE);
  drawBoldText(7, 45, "I:", TH_WHITE);
  drawBoldText(7, 66, "P:", TH_WHITE);
  tft.drawFastHLine(6, 84, 148, COL_CARD_BD);

  updatePowerValues();
  drawButtonBar(false, false, false, false, 0);
}

void updatePowerValues() {
  char buf[24];
  int8_t onlineNow = isnan(g_pzemV) ? 0 : 1;
  if (onlineNow != g_cache.pwrOnline) {
    g_cache.pwrOnline = onlineNow;
    tft.fillRect(24, 19, 132, 64, COL_CARD_BG);
    tft.fillRect(6, 86, 148, 12, COL_CARD_BG);
    g_cache.pwrU = "";
    g_cache.pwrI = "";
    g_cache.pwrHz = "";
    g_cache.pwrP = "";
    g_cache.pwrE = "";
    g_cache.pwrPF = "";
    tft.fillCircle(150, 7, 3, onlineNow ? COL_GREEN : COL_RED);
  }

  if (onlineNow == 0) {
    drawCachedBoldText(25, 22, 128, 17, "NO AC 220V", TH_RED, COL_CARD_BG, g_cache.pwrU, 2);
    drawCachedBoldText(25, 46, 128, 10, "Kiem tra AC 220V", TH_ORANGE, COL_CARD_BG, g_cache.pwrI, 1);
    drawCachedBoldText(25, 62, 128, 10, "va day RX/TX PZEM", TH_ORANGE, COL_CARD_BG, g_cache.pwrP, 1);
  } else {
    bool overI = (!isnan(g_pzemI) && g_pzemI >= g_threshCurrent);
    snprintf(buf, sizeof(buf), "%.1f V", g_pzemV);
    drawCachedBoldText(25, 20, 128, 17, buf, TH_YELLOW, COL_CARD_BG, g_cache.pwrU, 2);

    snprintf(buf, sizeof(buf), "%.2f A", g_pzemI);
    drawCachedBoldText(25, 41, 128, 17, buf, overI ? TH_RED : TH_CYAN, COL_CARD_BG,
                       g_cache.pwrI, 2);

    snprintf(buf, sizeof(buf), "%.1f W", g_pzemP);
    drawCachedBoldText(25, 62, 128, 17, buf, TH_GREEN, COL_CARD_BG, g_cache.pwrP, 2);

    snprintf(buf, sizeof(buf), "E:%.2fkWh", g_pzemE);
    drawCachedBoldText(7, 88, 74, 9, buf, TH_ORANGE, COL_CARD_BG, g_cache.pwrE, 1);
  }

  snprintf(buf, sizeof(buf), "Imax:%.0fA", g_threshCurrent);
  drawCachedBoldText(86, 88, 68, 9, buf, TH_CYAN, COL_CARD_BG, g_cache.pwrPF, 1);
}

// =========================================================================
// 18. TRANG 2: CÀI ĐẶT NGƯỠNG BẢO VỆ (3/5) — 8 MỤC (KHÔNG CHỚP KHI DI CHUYỂN)
// =========================================================================
void drawSettingsUI() {
  static uint8_t prevCursor = 255;
  static bool prevEdit = false;
  bool cursorMoved = (prevCursor != settingCursor) || (prevEdit != isEditingValue);
  prevCursor = settingCursor;
  prevEdit = isEditingValue;

  tft.fillRect(0, 0, 160, 15, 0x8800);
  tft.drawFastHLine(0, 15, 160, COL_YELLOW);
  drawBoldText(6, 4, isEditingValue ? "SUA GIA TRI [SEL=LUU]" : "CAI DAT 3/6 [SEL=SUA]", COL_WHITE);

  uint8_t startIdx = (settingCursor >= 4) ? (settingCursor - 3) : 0;

  for (uint8_t i = 0; i < 4; i++) {
    uint8_t item = startIdx + i;
    if (item >= 8)
      break;
    int y = 20 + i * 20;
    bool sel = (item == settingCursor);
    uint16_t rowBg = sel ? (g_lightTheme ? 0xCE79 : 0x18E5) : COL_BG;

    if (cursorMoved) {
      if (sel) {
        uint16_t bd = isEditingValue ? COL_RED : TH_YELLOW;
        tft.fillRoundRect(3, y - 2, 154, 17, 3, rowBg);
        tft.drawRoundRect(3, y - 2, 154, 17, 3, bd);
      } else {
        tft.fillRect(2, y - 2, 156, 18, COL_BG);
      }
    } else if (sel) {
      uint16_t bd = isEditingValue ? COL_RED : TH_YELLOW;
      tft.drawRoundRect(3, y - 2, 154, 17, 3, bd);
    }

    const char *label = "";
    char valBuf[16];
    if (item == 0) {
      label = "NHIET DAY :";
      snprintf(valBuf, sizeof(valBuf), "%.0f C", g_threshCableTemp);
    } else if (item == 1) {
      label = "NHIET TU  :";
      snprintf(valBuf, sizeof(valBuf), "%.0f C", g_threshCabinetTemp);
    } else if (item == 2) {
      label = "DONG MAX  :";
      snprintf(valBuf, sizeof(valBuf), "%.1f A", g_threshCurrent);
    } else if (item == 3) {
      label = "NGUONG GAS:";
      snprintf(valBuf, sizeof(valBuf), "%d", g_threshGas);
    } else if (item == 4) {
      label = "DO AM MAX :";
      snprintf(valBuf, sizeof(valBuf), "%.0f%%", g_threshHumidity);
    } else if (item == 5) {
      label = "CHE DO COI:";
      snprintf(valBuf, sizeof(valBuf), "%s", g_buzzerMuted ? "MUTE" : "BAT");
    } else if (item == 6) {
      label = "DO SANG   :";
      snprintf(valBuf, sizeof(valBuf), "%u%%", (unsigned)g_tftBrightness);
    } else {
      label = "NEN MAN   :";
      snprintf(valBuf, sizeof(valBuf), "%s", g_lightTheme ? "TRANG" : "TOI");
    }

    tft.setTextSize(1);
    tft.setTextColor(TH_WHITE, rowBg);
    tft.setCursor(8, y + 3);
    tft.print(sel ? "> " : "  ");
    tft.print(label);
    if (sel) {
      tft.setTextColor(TH_WHITE);
      tft.setCursor(9, y + 3);
      tft.print("> ");
      tft.print(label);
    }

    char outBuf[20];
    if (sel && isEditingValue)
      snprintf(outBuf, sizeof(outBuf), "[%s]  ", valBuf);
    else
      snprintf(outBuf, sizeof(outBuf), "%s   ", valBuf);
    uint16_t vCol = sel ? (isEditingValue ? TH_RED : TH_CYAN) : TH_YELLOW;
    tft.setTextColor(vCol, rowBg);
    tft.setCursor(98, y + 3);
    tft.print(outBuf);
    tft.setTextColor(vCol);
    tft.setCursor(99, y + 3);
    tft.print(outBuf);
  }
}

// =========================================================================
// 19. TRANG 3: PHÂN TÍCH NGUY CƠ (HIỂN THỊ), dT/dt & THỐNG KÊ (4/6)
// =========================================================================
void drawStatsUI() {
  tft.fillScreen(COL_BG);

  tft.fillRect(0, 0, 160, 15, 0x03E0);
  tft.drawFastHLine(0, 15, 160, COL_GREEN);
  drawBoldText(6, 4, "NGUY CO & TK 4/6", COL_WHITE);

  tft.fillRoundRect(3, 18, 154, 82, 3, COL_CARD_BG);
  tft.drawRoundRect(3, 18, 154, 82, 3, COL_CARD_BD);

  drawBoldText(8, 22, "NGUY CO :", TH_WHITE);
  drawBoldText(8, 35, "dT/dt   :", TH_WHITE);
  drawBoldText(8, 48, "T/GAS/I :", TH_WHITE);
  drawBoldText(8, 61, "DINH D/I:", TH_WHITE);
  drawBoldText(8, 74, "RTC / BD:", TH_WHITE);
  drawBoldText(8, 87, "WEB IP  :", TH_WHITE);

  updateStatsValues();
  drawButtonBar(false, false, false, false, 0);
}

void updateStatsValues() {
  char buf[28];
  uint16_t rCol = getRiskTierThemeColor(g_riskTier);
  snprintf(buf, sizeof(buf), "%.0f%% %s", g_riskIndex, getRiskTierName(g_riskTier));
  drawCachedBoldText(66, 22, 88, 9, buf, rCol, COL_CARD_BG, g_cache.stRisk);

  snprintf(buf, sizeof(buf), "%+.1fC/m (%+.0fC)", g_tempSlopeCpm, g_deltaTempEnv);
  drawCachedBoldText(66, 35, 88, 9, buf,
                     g_tempSlopeCpm >= 3.0f ? TH_RED : TH_CYAN, COL_CARD_BG,
                     g_cache.stSlope);

  snprintf(buf, sizeof(buf), "%.0f / %.0f / %.0f%%", g_riskThermal, g_riskGas,
           g_riskCurrent);
  drawCachedBoldText(66, 48, 88, 9, buf, TH_YELLOW, COL_CARD_BG,
                     g_cache.stFactors);

  float maxT = (g_maxTempCable > -50.0f) ? g_maxTempCable : 0.0f;
  snprintf(buf, sizeof(buf), "%.1fC / %.1fA", maxT, g_maxCurrent);
  drawCachedBoldText(66, 61, 88, 9, buf, TH_ORANGE, COL_CARD_BG,
                     g_cache.stMaxCable);

  if (g_rtcAvailable) {
    RtcDateTime dt = rtc.GetDateTime();
    snprintf(buf, sizeof(buf), "%02u:%02u (%luL)", dt.Hour(), dt.Minute(),
             (unsigned long)g_alarmCount);
  } else {
    uint32_t s = millis() / 1000;
    snprintf(buf, sizeof(buf), "%02lu:%02lu (%luL)", (unsigned long)(s / 3600),
             (unsigned long)((s % 3600) / 60), (unsigned long)g_alarmCount);
  }
  drawCachedBoldText(66, 74, 88, 9, buf,
                     g_alarmCount > 0 ? TH_RED : TH_GREEN, COL_CARD_BG,
                     g_cache.stUp);

  String ipStr = getActiveWebIP();
  snprintf(buf, sizeof(buf), "%s", ipStr.c_str());
  drawCachedBoldText(66, 87, 88, 9, buf,
                     WiFi.status() == WL_CONNECTED ? TH_GREEN : TH_YELLOW,
                     COL_CARD_BG, g_cache.stIp);
}

// =========================================================================
// 19B. TRANG 4: LỊCH SỬ CẢNH BÁO BỀN VỮNG (5/6) — ĐỌC TỪ FLASH NVS
// =========================================================================
void drawHistoryUI() {
  bool confirmClr = (g_histClearConfirmMs != 0 && millis() <= g_histClearConfirmMs);
  tft.fillRect(0, 0, 160, 15, confirmClr ? 0xC000 : 0x8200);
  tft.drawFastHLine(0, 15, 160, confirmClr ? COL_RED : COL_ORANGE);

  char hdr[28];
  if (confirmClr) {
    snprintf(hdr, sizeof(hdr), "BAM SEL LAN NUA DE XOA!");
  } else {
    snprintf(hdr, sizeof(hdr), "LICH SU 5/6 (%d) [SEL]", g_histCount);
  }
  drawBoldText(5, 4, hdr, COL_WHITE);

  if (g_histCount <= 0) {
    tft.fillRect(0, 16, 160, 86, COL_BG);
    tft.fillRoundRect(4, 22, 152, 74, 3, COL_CARD_BG);
    tft.drawRoundRect(4, 22, 152, 74, 3, COL_CARD_BD);
    drawBoldText(18, 42, "CHUA CO CANH BAO NAO", TH_GREEN);
    drawBoldText(14, 58, "He thong hoat dong tot", TH_CYAN);
    return;
  }

  g_histCursor = constrain(g_histCursor, 0, g_histCount - 1);
  int startIdx = (g_histCursor >= 3) ? (g_histCursor - 2) : 0;

  // Vẽ 3 dòng tóm tắt phía trên (Y = 18..59)
  for (int i = 0; i < 3; ++i) {
    int item = startIdx + i;
    int y = 18 + i * 14;
    if (item >= g_histCount) {
      tft.fillRect(2, y, 156, 14, COL_BG);
      continue;
    }
    int slot = (g_histHead - 1 - item + MAX_HISTORY) % MAX_HISTORY;
    const HistoryEntry &e = g_history[slot];

    bool sel = (item == g_histCursor);
    uint16_t rowBg = sel ? (g_lightTheme ? 0xCE79 : 0x18E5) : COL_BG;
    uint16_t tCol = (e.sev >= 2) ? TH_RED : TH_ORANGE;
    if (sel) {
      tft.fillRoundRect(3, y, 154, 13, 2, rowBg);
      tft.drawRoundRect(3, y, 154, 13, 2, tCol);
    } else {
      tft.fillRect(2, y, 156, 14, COL_BG);
    }

    String shortT = e.timeStr;
    if (shortT.length() >= 11)
      shortT = shortT.substring(6, 11); // HH:MM
    char rowBuf[28];
    snprintf(rowBuf, sizeof(rowBuf), "%s%d:%s %s", sel ? ">" : " ", item + 1,
             shortT.c_str(), e.tag.substring(0, 14).c_str());
    tft.setTextSize(1);
    tft.setTextColor(sel ? tCol : TH_WHITE, rowBg);
    tft.setCursor(6, y + 3);
    tft.print(rowBuf);
  }

  // Khung chi tiết bản ghi đang chọn (Y = 62..100)
  int selSlot = (g_histHead - 1 - g_histCursor + MAX_HISTORY) % MAX_HISTORY;
  const HistoryEntry &cur = g_history[selSlot];
  uint16_t bdCol = (cur.sev >= 2) ? TH_RED : TH_ORANGE;
  tft.fillRoundRect(3, 62, 154, 38, 3, COL_CARD_BG);
  tft.drawRoundRect(3, 62, 154, 38, 3, bdCol);

  drawBoldText(7, 65, (cur.timeStr + " RK:" + String(cur.riskPct) + "%").substring(0, 24).c_str(), TH_YELLOW);
  drawBoldText(7, 77, cur.tag.substring(0, 24).c_str(), bdCol);
  drawBoldText(7, 89, cur.detail.substring(0, 24).c_str(), TH_CYAN);
}

// =========================================================================
// 20. TRANG 5: TEST & ĐIỀU KHIỂN (6/6) + MÀN HÌNH XEM WIFI SETUP
// =========================================================================
void drawTestControlUI() {
  static uint8_t prevTestCur = 255;
  bool cursorMoved = (prevTestCur != testCursor);
  prevTestCur = testCursor;

  tft.fillRect(0, 0, 160, 15, 0x580F);
  tft.drawFastHLine(0, 15, 160, COL_PINK);
  tft.setTextSize(1);
  tft.setTextColor(COL_WHITE);
  tft.setCursor(6, 4);
  tft.print("TEST & DIEU KHIEN 6/6");

  const char *items[7] = {"TEST COI (CHUONG)",
                          g_fanActive ? "QUAT TU : DANG BAT"
                                      : "QUAT TU : DANG TAT",
                          "RESET kWh PZEM-004T",
                          "TEST GUI CANH BAO MAIL",
                          "XEM WIFI & IP WEB",
                          "XOA LICH SU CANH BAO",
                          "KHOI PHUC MAC DINH"};

  uint8_t startIdx = (testCursor >= 4) ? (testCursor - 3) : 0;
  for (uint8_t i = 0; i < 4; i++) {
    uint8_t item = startIdx + i;
    if (item >= 7)
      break;
    int y = 20 + i * 20;
    bool sel = (item == testCursor);
    uint16_t rowBg = sel ? (g_lightTheme ? 0xCE79 : 0x2010) : COL_BG;
    uint16_t txtCol = sel ? TH_YELLOW : TH_WHITE;

    if (cursorMoved) {
      if (sel) {
        tft.fillRoundRect(3, y - 2, 154, 17, 3, rowBg);
        tft.drawRoundRect(3, y - 2, 154, 17, 3, COL_PINK);
      } else {
        tft.fillRect(2, y - 2, 156, 18, COL_BG);
      }
    } else if (sel) {
      tft.drawRoundRect(3, y - 2, 154, 17, 3, COL_PINK);
    }

    char lineBuf[32];
    snprintf(lineBuf, sizeof(lineBuf), "%s%-20s", sel ? "> " : "  ", items[item]);
    tft.setTextSize(1);
    tft.setTextColor(txtCol, rowBg);
    tft.setCursor(8, y + 3);
    tft.print(lineBuf);
    tft.setTextColor(txtCol);
    tft.setCursor(9, y + 3);
    tft.print(lineBuf);
  }
}

void drawWifiInfoUI() {
  tft.fillScreen(COL_BG);
  tft.fillRect(0, 0, 160, 15, COL_HDR_DASH);
  tft.drawFastHLine(0, 15, 160, COL_CYAN);
  tft.setTextSize(1);
  tft.setTextColor(COL_WHITE);
  tft.setCursor(10, 4);
  tft.print("THONG TIN WEB SETUP");

  tft.fillRoundRect(3, 18, 154, 92, 3, COL_CARD_BG);
  tft.drawRoundRect(3, 18, 154, 92, 3, COL_CYAN);

  drawBoldText(7, 23, "1. WiFi Phat (AP):", TH_YELLOW);
  drawBoldText(7, 34, "Electrical_Cabinet_Setup", TH_WHITE);
  drawBoldText(7, 45, "Pass: 12345678", TH_CYAN);
  drawBoldText(7, 56, "Web: http://192.168.4.1", TH_GREEN);

  tft.drawFastHLine(7, 68, 146, COL_CARD_BD);
  drawBoldText(7, 73, "2. WiFi Router (STA):", TH_YELLOW);
  drawBoldText(7, 84, g_wifiSsid.substring(0, 23).c_str(), TH_WHITE);
  if (WiFi.status() == WL_CONNECTED) {
    String ipTxt = "IP: " + WiFi.localIP().toString();
    drawBoldText(7, 96, ipTxt.c_str(), TH_GREEN);
  } else {
    drawBoldText(7, 96, "Chua ket noi Router", TH_ORANGE);
  }

  drawBoldText(18, 115, "Bam nut bat ky de thoat", TH_WHITE);
}

// =========================================================================
// 21. THANH 4 NÚT DƯỚI CÙNG (HIỂN THỊ: MENU | - v | + ^ | SEL)
// =========================================================================
// Vẽ 4 nút bấm phía dưới KHÔNG dùng fillRect xóa đen toàn dải -> Bấm nút KHÔNG BAO GIỜ CHỚP MÀN!
void drawButtonBar(bool b1, bool b2, bool b3, bool b4, uint8_t beepType) {
  constexpr int Y_BAR = 104;
  constexpr int H_BAR = 22;

  tft.drawFastHLine(0, 102, 160, COL_CARD_BD);

  auto drawBtn = [](int x, int w, const char *label, bool active) {
    uint16_t boxColor = active ? COL_YELLOW : (g_lightTheme ? 0x0298 : 0x18E5);
    uint16_t txtColor = active ? COL_PURE_BLACK : COL_PURE_WHITE;
    tft.fillRoundRect(x, Y_BAR, w, H_BAR, 3, boxColor);
    tft.drawRoundRect(x, Y_BAR, w, H_BAR, 3, active ? COL_PURE_WHITE : COL_CARD_BD);
    tft.setTextColor(txtColor, boxColor);
    tft.setTextSize(1);
    tft.setCursor(x + 5, Y_BAR + 7);
    tft.print(label);
    tft.setTextColor(txtColor);
    tft.setCursor(x + 6, Y_BAR + 7);
    tft.print(label);
  };

  drawBtn(3, 36, "MENU", b1);   // Vị trí 1: MENU (GPIO 14)
  drawBtn(42, 36, " - v", b2);  // Vị trí 2: - v  (GPIO 27)
  drawBtn(81, 36, " + ^", b4);  // Vị trí 3: + ^  (GPIO 26 - đổi ngược lên trước SEL)
  drawBtn(120, 37, "SEL ", b3); // Vị trí 4: SEL  (GPIO 25 - đổi ngược ra cuối)

  V2Serial.printf("[SIM:CTRL:%d:%d:%d:%d:%d]\n", b1 ? 1 : 0, b2 ? 1 : 0,
                b3 ? 1 : 0, b4 ? 1 : 0, beepType);
}

// =========================================================================
// 22. CÁC HÀM VẼ ICON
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
// 23. CÒI BUZZER KHÔNG CHẶN (NON-BLOCKING)
// =========================================================================
void startBeep(int times, uint16_t onMs, uint16_t offMs) {
  if (times <= 0)
    return;
  g_beepRemaining = times;
  g_beepOnMs = onMs;
  g_beepOffMs = offMs;
  g_beepIsOn = true;
  digitalWrite(COI1_PIN, HIGH);
  g_beepNextMs = millis() + onMs;
}

void updateBuzzer() {
  if (!g_beepIsOn && g_beepRemaining <= 0)
    return;
  uint32_t now = millis();
  if (now < g_beepNextMs)
    return;

  if (g_beepIsOn) {
    digitalWrite(COI1_PIN, LOW);
    g_beepIsOn = false;
    g_beepRemaining--;
    if (g_beepRemaining > 0) {
      g_beepNextMs = now + g_beepOffMs;
    }
  } else if (g_beepRemaining > 0) {
    digitalWrite(COI1_PIN, HIGH);
    g_beepIsOn = true;
    g_beepNextMs = now + g_beepOnMs;
  }
}

void beepKey(uint8_t btnIdx) {
  if (btnIdx == 3)
    startBeep(2, 26, 35); // SELECT (GPIO 25): 2 tiếng bíp gọn
  else if (btnIdx == 1)
    startBeep(1, 40, 35); // MENU (GPIO 14)
  else
    startBeep(1, 24, 35); // - / +
}

// =========================================================================
// 23B. ĐỘNG CƠ CHỈ SỐ NGUY CƠ TÍCH LŨY (CHỈ HIỂN THỊ), dT/dt & BOOT DIAGNOSTICS
// =========================================================================
const char *getRiskTierName(uint8_t tier) {
  switch (tier) {
  case RISK_DANGER:
    return "NGUY HIEM";
  case RISK_WARN:
    return "CANH BAO";
  case RISK_WATCH:
    return "THEO DOI";
  default:
    return "AN TOAN";
  }
}

uint16_t getRiskTierThemeColor(uint8_t tier) {
  switch (tier) {
  case RISK_DANGER:
    return TH_RED;
  case RISK_WARN:
    return TH_ORANGE;
  case RISK_WATCH:
    return TH_YELLOW;
  default:
    return TH_GREEN;
  }
}

void updateThermalRateOfRise(float rawCable, uint32_t now) {
  bool cableValid = (rawCable != DEVICE_DISCONNECTED_C && rawCable > -50.0f &&
                     rawCable < 125.0f && rawCable != 85.0f);

  if (cableValid) {
    if (isnan(g_tempCableSmooth)) {
      g_tempCableSmooth = rawCable;
    } else {
      g_tempCableSmooth = 0.45f * rawCable + 0.55f * g_tempCableSmooth;
    }

    g_dtHist[g_dtHead] = {now, g_tempCableSmooth};
    g_dtHead = (g_dtHead + 1) % DT_HIST_LEN;
    if (g_dtCount < DT_HIST_LEN)
      g_dtCount++;

    // So sánh với mẫu ~15-28s trước để loại nhiễu 0.06°C tức thời
    int oldestOffset = min(g_dtCount - 1, 14);
    if (oldestOffset >= 5) {
      int oldIdx = (g_dtHead - 1 - oldestOffset + DT_HIST_LEN) % DT_HIST_LEN;
      float dtMin = (float)(now - g_dtHist[oldIdx].ms) / 60000.0f;
      if (dtMin >= 0.12f) {
        float slope = (g_tempCableSmooth - g_dtHist[oldIdx].tempC) / dtMin;
        g_tempSlopeCpm = constrain(slope, -15.0f, 60.0f);
        if (g_tempSlopeCpm > g_maxTempSlopeCpm)
          g_maxTempSlopeCpm = g_tempSlopeCpm;
      }
    }

    if (!isnan(g_tempCabinet)) {
      g_deltaTempEnv = g_tempCableSmooth - g_tempCabinet;
    }
  } else {
    g_tempSlopeCpm *= 0.7f;
  }
}

void evaluateCumulativeRisk(uint32_t now) {
  float dtSec = (g_lastRiskUpdateMs == 0)
                    ? 1.6f
                    : constrain((float)(now - g_lastRiskUpdateMs) / 1000.0f,
                                0.2f, 6.0f);
  g_lastRiskUpdateMs = now;

  // 1. Nhân tố Nhiệt độ & Tốc độ tăng nhiệt (dT/dt + chênh lệch môi trường)
  float rCable = 0.0f;
  if (!isnan(g_tempCableSmooth) && g_tempCable != DEVICE_DISCONNECTED_C) {
    float spanC = max(8.0f, g_threshCableTemp - 34.0f);
    rCable = constrain((g_tempCableSmooth - 34.0f) / spanC, 0.0f, 1.35f) * 65.0f;
  }
  float rSlope = constrain((g_tempSlopeCpm - 0.8f) / 5.2f, 0.0f, 1.35f) * 55.0f;
  float rDelta = (g_tempCable != DEVICE_DISCONNECTED_C && !isnan(g_tempCabinet))
                     ? constrain((g_deltaTempEnv - 8.0f) / 18.0f, 0.0f, 1.0f) * 24.0f
                     : 0.0f;

  float rCab = 0.0f;
  if (!isnan(g_tempCabinet)) {
    float spanCab = max(8.0f, g_threshCabinetTemp - 33.0f);
    rCab = constrain((g_tempCabinet - 33.0f) / spanCab, 0.0f, 1.25f) * 60.0f;
  }
  float rHum = (!isnan(g_humCabinet) && g_humCabinet > g_threshHumidity) ? 18.0f : 0.0f;
  g_riskThermal = constrain(max(rCable + rSlope + rDelta * 0.6f, rCab) + rHum * 0.5f,
                            0.0f, 100.0f);

  // 2. Nhân tố Khí Gas / Khói (MQ-2)
  float gasSpan = max(250.0f, (float)(g_threshGas - g_mq2Baseline));
  float gasRatio = constrain((float)(g_mq2Adc - (g_mq2Baseline + 80)) / gasSpan,
                             0.0f, 1.4f);
  g_riskGas = gasRatio * 82.0f;
  if (g_mq2Alert) {
    g_riskGas = max(g_riskGas, g_mq2DoActive ? 92.0f : 86.0f);
    g_riskGas = min(100.0f, g_riskGas);
  }

  // 3. Nhân tố Dòng điện AC (PZEM-004T)
  if (!isnan(g_pzemI)) {
    float iRatio = g_pzemI / max(0.5f, g_threshCurrent);
    if (iRatio <= 0.55f) {
      g_riskCurrent = iRatio * 20.0f;
    } else if (iRatio <= 1.0f) {
      g_riskCurrent = 11.0f + ((iRatio - 0.55f) / 0.45f) * 64.0f;
    } else {
      g_riskCurrent = constrain(75.0f + (iRatio - 1.0f) * 100.0f, 75.0f, 100.0f);
    }
  } else {
    g_riskCurrent = 0.0f;
  }

  // Tổng hợp đa nhân tố + Tích lũy / Hồi phục (CHỈ ĐỂ HIỂN THỊ!)
  float rMax = max(g_riskThermal, max(g_riskGas, g_riskCurrent));
  float rSubSum = (g_riskThermal + g_riskGas + g_riskCurrent) - rMax;
  g_riskTarget = constrain(rMax + rSubSum * 0.35f, 0.0f, 100.0f);

  if (g_riskTarget > g_riskIndex) {
    bool fastRise = g_mq2Alert || (g_tempSlopeCpm >= 4.5f) || (g_riskTarget >= 80.0f);
    float tau = fastRise ? 2.4f : 7.0f;
    float alpha = 1.0f - expf(-dtSec / tau);
    g_riskIndex += (g_riskTarget - g_riskIndex) * alpha;
  } else {
    float alphaDecay = 1.0f - expf(-dtSec / 9.5f);
    g_riskIndex += (g_riskTarget - g_riskIndex) * alphaDecay;
  }
  g_riskIndex = constrain(g_riskIndex, 0.0f, 100.0f);

  if (g_riskIndex >= 75.0f)
    g_riskTier = RISK_DANGER;
  else if (g_riskIndex >= 50.0f)
    g_riskTier = RISK_WARN;
  else if (g_riskIndex >= 25.0f)
    g_riskTier = RISK_WATCH;
  else
    g_riskTier = RISK_SAFE;
}

const char *resetReasonText(esp_reset_reason_t r) {
  switch (r) {
  case ESP_RST_POWERON:
    return "Power-On binh thuong";
  case ESP_RST_SW:
    return "Software Restart";
  case ESP_RST_PANIC:
    return "CPU Panic / Crash!";
  case ESP_RST_INT_WDT:
  case ESP_RST_TASK_WDT:
  case ESP_RST_WDT:
    return "Watchdog Treo Chip!";
  case ESP_RST_BROWNOUT:
    return "Sut Ap Nguon (Brownout)!";
  default:
    return "Reset He Thong";
  }
}

void evaluateBootAnomalies() {
  g_bootDiagEvaluated = true;
  String issues = "";

  if (g_bootResetReason == ESP_RST_BROWNOUT)
    issues += "[SUT AP NGUON BROWNOUT] ";
  else if (g_bootResetReason == ESP_RST_PANIC ||
           g_bootResetReason == ESP_RST_INT_WDT ||
           g_bootResetReason == ESP_RST_TASK_WDT ||
           g_bootResetReason == ESP_RST_WDT)
    issues += "[TREO CHIP / WATCHDOG RESET] ";

  if (!g_rtcAvailable || g_rtcWasInvalidAtBoot)
    issues += "[LOI RTC DS3231 / MAT GIO] ";
  if (isnan(g_tempCabinet) || isnan(g_humCabinet))
    issues += "[LOI CAM BIEN DHT22] ";
  if (g_dsDeviceCountAtBoot == 0 || g_tempCable == DEVICE_DISCONNECTED_C)
    issues += "[MAT KET NOI DS18B20] ";
  if (g_mq2Alert)
    issues += "[KHI GAS/KHOI CAO LUC KHOI DONG] ";
  if (!isnan(g_tempCabinet) && g_tempCabinet >= g_threshCabinetTemp)
    issues += "[NHIET DO TU CAO LUC KHOI DONG] ";
  if (g_tempCable != DEVICE_DISCONNECTED_C && g_tempCable >= g_threshCableTemp)
    issues += "[NHIET DO DAY CAO LUC KHOI DONG] ";
  if (g_prevSessionAlarm)
    issues += "[TRUOC KHI TAT NGUON DANG CO BAO DONG] ";

  if (issues.length() == 0)
    return;

  g_bootAnomalyActive = true;
  g_bootAnomalyReasons = issues;
  g_bootMailPending = true;

  char detBuf[56];
  snprintf(detBuf, sizeof(detBuf), "RST:%d RTC:%d DS:%d GAS:%d",
           (int)g_bootResetReason, g_rtcAvailable ? 1 : 0,
           (int)g_dsDeviceCountAtBoot, g_mq2Adc);
  addHistoryEntry((uint8_t)roundf(g_riskIndex), 3, "NGHI LOI KHOI DONG",
                  String(detBuf));
}

void triggerBootAnomalyEmail(const String &reasons) {
  if (!isEmailConfigured() || WiFi.status() != WL_CONNECTED || g_isSendingMail)
    return;
  g_isSendingMail = true;
  g_lastEmailMs = millis();
  g_lastMailStatus = "Đang gửi mail Boot...";

  g_mailSmtpEmail = g_authorEmail;
  g_mailSmtpPass = g_authorPass;
  g_mailRecipient = g_recipientEmail;

  g_pendingSubject = "[NGHI NGO LOI KHOI DONG] " + g_deviceName + " (" +
                     String(DEVICE_ID) + ")";

  g_pendingBody = "========================================================\n";
  g_pendingBody += "   ELECTRICAL CABINET V6 — CHẨN ĐOÁN BẤT THƯỜNG KHI KHỞI ĐỘNG\n";
  g_pendingBody += "========================================================\n\n";
  g_pendingBody += "• Thiết bị      : " + g_deviceName + " (" + g_deviceLocation + ")\n";
  g_pendingBody += "• Thời gian     : " + getFormattedDateTime() + "\n";
  g_pendingBody += "• Lý do Reset   : " + String(resetReasonText(g_bootResetReason)) + "\n";
  g_pendingBody += "• Bất thường    : " + reasons + "\n";
  if (g_lastOutageFrom.length() > 0 && g_lastOutageTo.length() > 0) {
    g_pendingBody += "• Cúp điện lúc  : " + g_lastOutageFrom + " -> Có lại: " + g_lastOutageTo + "\n";
  }
  g_pendingBody += "\nTHÔNG SỐ CẢM BIẾN NGAY KHI LÊN NGUỒN:\n";
  g_pendingBody += "• Nhiệt Tủ DHT22: " + (isnan(g_tempCabinet) ? String("LỖI ĐỌC") : String(g_tempCabinet, 1) + "°C") + "\n";
  g_pendingBody += "• Nhiệt Dây DS18: " + (g_tempCable == DEVICE_DISCONNECTED_C ? String("MẤT KẾT NỐI") : String(g_tempCable, 2) + "°C") + "\n";
  g_pendingBody += "• Khí Gas MQ-2  : ADC " + String(g_mq2Adc) + " (DO=" + String(digitalRead(MQ2_DO) == LOW ? "LOW/KÍCH" : "HIGH") + ")\n";
  g_pendingBody += "• Nguồn AC PZEM : " + (isnan(g_pzemV) ? String("Chưa có AC 220V / chưa nhận") : String(g_pzemV, 1) + "V | " + String(g_pzemI, 2) + "A") + "\n";
  g_pendingBody += "• RTC DS3231    : " + String(g_rtcAvailable ? "OK" : "LỖI / KHÔNG TÌM THẤY") + "\n";
  g_pendingBody += "• Risk hiển thị : " + String(g_riskIndex, 0) + "% (" + String(getRiskTierName(g_riskTier)) + ")\n";
  g_pendingBody += "\nVui lòng kiểm tra phần cứng tủ điện, nguồn cấp và giắc cảm biến!\n";
  g_pendingBody += "Truy cập Web: http://" + WiFi.localIP().toString() + "\n";
  g_pendingBody += "========================================================\n";

  xTaskCreatePinnedToCore(emailSenderTask, "EmailBootTask", 8192, NULL, 1, NULL, 0);
}

// =========================================================================
// 24. GỬI EMAIL CẢNH BÁO QUA GMAIL SMTP (CHẠY NỀN TRÊN CORE 0)
// =========================================================================
bool isEmailConfigured() {
  return (g_authorEmail.length() > 5 && g_authorPass.length() >= 8 &&
          g_recipientEmail.length() > 5 &&
          g_authorEmail != "email_gui@gmail.com" &&
          g_recipientEmail != "email_nhan@gmail.com");
}

String getFormattedDateTime() {
  if (g_rtcAvailable) {
    RtcDateTime dt = rtc.GetDateTime();
    if (dt.Year() >= 2024 && dt.Year() <= 2099) {
      char buf[32];
      snprintf(buf, sizeof(buf), "%02u/%02u/%04u %02u:%02u:%02u (DS3231)",
               dt.Day(), dt.Month(), dt.Year(), dt.Hour(), dt.Minute(), dt.Second());
      return String(buf);
    }
  }
  struct tm timeinfo;
  if (getLocalTime(&timeinfo, 100)) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%02d/%02d/%04d %02d:%02d:%02d",
             timeinfo.tm_mday, timeinfo.tm_mon + 1, timeinfo.tm_year + 1900,
             timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
    return String(buf);
  }
  uint32_t s = millis() / 1000;
  char upBuf[44];
  snprintf(upBuf, sizeof(upBuf), "Chua dong bo NTP (Uptime %02lu:%02lu:%02lu)",
           (unsigned long)(s / 3600), (unsigned long)((s % 3600) / 60),
           (unsigned long)(s % 60));
  return String(upBuf);
}

void triggerEmailAlert(const String &reason, bool forceTest) {
  if (!isEmailConfigured()) {
    g_lastMailStatus = "Chưa cấu hình Email";
    if (forceTest)
      V2Serial.println("[MAIL] Chua cau hinh Email / App Password (vao Web "
                     "192.168.4.1 de cai dat)!");
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    g_lastMailStatus = "Mất WiFi";
    V2Serial.println("[MAIL] Chua ket noi duoc WiFi -> Khong the gui mail!");
    return;
  }
  if (g_isSendingMail) {
    V2Serial.println("[MAIL] Dang co tac vu gui mail khac dang chay...");
    return;
  }

  g_isSendingMail = true;
  g_lastEmailMs = millis();
  g_lastMailStatus = "Đang gửi...";

  bool cabHot = (!isnan(g_tempCabinet) && g_tempCabinet >= g_threshCabinetTemp);
  bool humHigh = (!isnan(g_humCabinet) && g_humCabinet > g_threshHumidity);
  bool cableHot = (g_tempCable != DEVICE_DISCONNECTED_C &&
                   g_tempCable >= g_threshCableTemp);
  bool overCurrent = (!isnan(g_pzemI) && g_pzemI >= g_threshCurrent);
  int issueCount = (cabHot ? 1 : 0) + (humHigh ? 1 : 0) + (cableHot ? 1 : 0) +
                   (g_mq2Alert ? 1 : 0) + (overCurrent ? 1 : 0);

  bool isCritical =
      g_mq2Alert || (overCurrent && (g_pzemI >= g_threshCurrent * 1.2f)) ||
      (cabHot && (g_tempCabinet - g_threshCabinetTemp >= 10.0f)) ||
      (cableHot && (g_tempCable - g_threshCableTemp >= 10.0f)) ||
      (issueCount >= 2);

  String severity =
      forceTest ? "INFO / TEST"
                : (isCritical ? "CRITICAL - KHẨN CẤP" : "WARNING - CẢNH BÁO");
  String sevTag =
      forceTest ? "[TEST]" : (isCritical ? "[CRITICAL]" : "[WARNING]");

  String headlineVal = "";
  if (overCurrent)
    headlineVal = "Dòng " + String(g_pzemI, 2) + "A";
  else if (cableHot)
    headlineVal = String(g_tempCable, 1) + "°C dây";
  else if (cabHot)
    headlineVal = String(g_tempCabinet, 1) + "°C tủ";
  else if (g_mq2Alert)
    headlineVal = "Gas ADC " + String(g_mq2Adc);
  else if (humHigh)
    headlineVal = "Ẩm " + String(g_humCabinet, 0) + "%";

  // Snapshot thông tin đăng nhập SMTP để Core 0 đọc an toàn
  g_mailSmtpEmail = g_authorEmail;
  g_mailSmtpPass = g_authorPass;
  g_mailRecipient = g_recipientEmail;

  g_pendingSubject =
      forceTest ? (sevTag + " Báo cáo trạng thái - " + g_deviceName + " (" +
                   String(DEVICE_ID) + ")")
                : (sevTag + " Cảnh báo " + reason + "- " + g_deviceName +
                   (headlineVal.length() ? " (" + headlineVal + ")" : ""));

  String timeStr = getFormattedDateTime();
  uint32_t upSec = millis() / 1000;
  char upStr[36];
  snprintf(upStr, sizeof(upStr), "%02lu giờ %02lu phút %02lu giây",
           (unsigned long)(upSec / 3600), (unsigned long)((upSec % 3600) / 60),
           (unsigned long)(upSec % 60));

  String cabTrend = "Chưa đủ dữ liệu";
  if (!isnan(g_tempCabinet) && !isnan(g_refTempCabinet)) {
    float diff = g_tempCabinet - g_refTempCabinet;
    cabTrend =
        (diff >= 0 ? "+" : "") + String(diff, 1) + "°C so với 3 phút trước";
  }
  String cableTrend = "Chưa đủ dữ liệu";
  if (g_tempCable != DEVICE_DISCONNECTED_C && !isnan(g_refTempCable)) {
    float diff = g_tempCable - g_refTempCable;
    cableTrend =
        (diff >= 0 ? "+" : "") + String(diff, 2) + "°C so với 3 phút trước";
  }

  g_pendingBody = "========================================================\n";
  g_pendingBody += "   ELECTRICAL CABINET — HỆ THỐNG GIÁM SÁT TỦ ĐIỆN\n";
  g_pendingBody +=
      "========================================================\n\n";

  g_pendingBody += "1. TỔNG QUAN SỰ CỐ:\n";
  g_pendingBody += "   • Mức độ cảnh báo : " + severity + "\n";
  g_pendingBody += "   • Risk hiển thị    : " + String(g_riskIndex, 0) + "% (" + String(getRiskTierName(g_riskTier)) + ") | dT/dt: " + String(g_tempSlopeCpm, 2) + " °C/phút\n";
  g_pendingBody += "   • Nguyên nhân      : " + reason + "\n";
  g_pendingBody += "   • Thời gian ghi nhận: " + timeStr + "\n";
  if (g_lastOutageFrom.length() > 0 && g_lastOutageTo.length() > 0) {
    g_pendingBody += "   • Cúp điện gần nhất : " + g_lastOutageFrom + " -> Có lại: " + g_lastOutageTo + "\n";
  }
  g_pendingBody += "   • Số lần báo động  : Lần thứ #" +
                   String((unsigned long)g_alarmCount) + "\n\n";

  g_pendingBody += "2. THÔNG TIN THIẾT BỊ & VỊ TRÍ:\n";
  g_pendingBody += "   • Tên thiết bị     : " + g_deviceName + "\n";
  g_pendingBody += "   • Khu vực lắp đặt  : " + g_deviceLocation + "\n";
  g_pendingBody += "   • Mã thiết bị (ID) : " + String(DEVICE_ID) +
                   " (MAC: " + WiFi.macAddress() + ")\n";
  g_pendingBody += "   • Mạng WiFi / IP   : " + g_wifiSsid +
                   " | IP: " + WiFi.localIP().toString() + " (" +
                   String(WiFi.RSSI()) + " dBm)\n";
  g_pendingBody += "   • Thời gian chạy   : " + String(upStr) + "\n\n";

  g_pendingBody += "3. CHI TIẾT THÔNG SỐ NHIỆT ĐỘ, ĐỘ ẨM & KHÍ GAS:\n";
  if (!isnan(g_tempCabinet)) {
    float overCab = g_tempCabinet - g_threshCabinetTemp;
    g_pendingBody +=
        "   • Nhiệt độ TỦ (DHT22)    : " + String(g_tempCabinet, 1) +
        "°C (Ngưỡng: " + String(g_threshCabinetTemp, 0) + "°C)";
    if (cabHot)
      g_pendingBody += " -> VƯỢT +" + String(overCab, 1) + "°C!";
    g_pendingBody += "\n     └─ Xu hướng tủ       : " + cabTrend + "\n";
  } else {
    g_pendingBody += "   • Nhiệt độ TỦ (DHT22)    : LỖI ĐỌC CẢM BIẾN\n";
  }

  if (g_tempCable != DEVICE_DISCONNECTED_C) {
    float overCable = g_tempCable - g_threshCableTemp;
    g_pendingBody += "   • Nhiệt độ DÂY (DS18B20) : " + String(g_tempCable, 2) +
                     "°C (Ngưỡng: " + String(g_threshCableTemp, 0) + "°C)";
    if (cableHot)
      g_pendingBody += " -> VƯỢT +" + String(overCable, 2) + "°C!";
    g_pendingBody += "\n     └─ Xu hướng dây      : " + cableTrend + "\n";
  } else {
    g_pendingBody += "   • Nhiệt độ DÂY (DS18B20) : MẤT KẾT NỐI\n";
  }

  if (!isnan(g_humCabinet)) {
    g_pendingBody +=
        "   • Độ ẩm trong tủ (DHT22) : " + String(g_humCabinet, 1) +
        "% (Ngưỡng: " + String(g_threshHumidity, 0) + "%)";
    if (humHigh)
      g_pendingBody += " -> ẨM CAO!";
    g_pendingBody += "\n";
  }

  g_pendingBody += "   • Khí Gas / Khói (MQ-2)  : ADC = " + String(g_mq2Adc) +
                   " (Ngưỡng: " + String(g_threshGas) + ")";
  if (g_mq2Alert)
    g_pendingBody += " -> PHÁT HIỆN KHÍ GAS / KHÓI!";
  g_pendingBody += "\n\n";

  g_pendingBody += "4. THÔNG SỐ ĐIỆN NĂNG AC (PZEM-004T 100A):\n";
  if (!isnan(g_pzemV)) {
    g_pendingBody += "   • Điện áp (U)      : " + String(g_pzemV, 1) + " V\n";
    g_pendingBody += "   • Dòng điện (I)    : " + String(g_pzemI, 3) +
                     " A (Ngưỡng cài đặt: " + String(g_threshCurrent, 1) +
                     " A)";
    if (overCurrent)
      g_pendingBody +=
          " -> QUÁ DÒNG TẢI +" + String(g_pzemI - g_threshCurrent, 2) + " A!";
    g_pendingBody += "\n";
    g_pendingBody += "   • Công suất (P)    : " + String(g_pzemP, 1) +
                     " W (PF = " + String(g_pzemPF, 2) + ")\n";
    g_pendingBody += "   • Điện năng (E)    : " + String(g_pzemE, 3) +
                     " kWh | Tần số: " + String(g_pzemHz, 1) + " Hz\n\n";
  } else {
    g_pendingBody += "   • Trạng thái PZEM  : Chưa có nguồn AC 220V hoặc chưa "
                     "đọc được dữ liệu\n\n";
  }

  g_pendingBody += "5. TRẠNG THÁI ĐIỀU KHIỂN & ĐỈNH GHI NHẬN:\n";
  g_pendingBody += "   • Quạt làm mát tủ  : " +
                   String(g_fanActive ? "ĐANG BẬT" : "ĐANG TẮT") + "\n";
  g_pendingBody +=
      "   • Còi báo tại chỗ  : " +
      String(g_buzzerMuted ? "ĐANG TẮT (MUTE)" : "SẴN SÀNG / BÁO ĐỘNG") + "\n";
  g_pendingBody +=
      "   • Đỉnh cao nhất    : Tủ " +
      String(g_maxTempCabinet > -50 ? g_maxTempCabinet : 0, 1) + "°C | Dây " +
      String(g_maxTempCable > -50 ? g_maxTempCable : 0, 2) + "°C | Dòng " +
      String(g_maxCurrent, 2) + "A | Gas " + String(g_maxGasAdc) + "\n\n";

  g_pendingBody += "6. HƯỚNG DẪN XỬ LÝ NHANH:\n";
  if (overCurrent)
    g_pendingBody += "   [!] QUÁ DÒNG TẢI: Kiểm tra ngay phụ tải công suất "
                     "lớn, nguy cơ nhảy CB / nóng chảy dây dẫn và giảm tải!\n";
  if (g_mq2Alert)
    g_pendingBody += "   [!] KHÍ GAS / KHÓI: Kiểm tra ngay mùi khét, nguy cơ "
                     "chập cháy trong tủ và ngắt CB tổng nếu thấy khói!\n";
  if (cableHot)
    g_pendingBody += "   [!] QUÁ NHIỆT DÂY DẪN: Kiểm tra lực siết đầu cos, "
                     "thanh cái/CB và dòng tải (I).\n";
  if (cabHot)
    g_pendingBody += "   [!] QUÁ NHIỆT TỦ: Kiểm tra quạt hút/lọc bụi cửa tủ và "
                     "nhiệt độ môi trường.\n";
  if (humHigh)
    g_pendingBody += "   [!] ĐỘ ẨM CAO: Kiểm tra gioăng cửa tủ, túi hút ẩm "
                     "hoặc điện trở sấy.\n";
  if (forceTest)
    g_pendingBody += "   [i] Hệ thống giám sát & Web cấu hình hoạt động ổn "
                     "định, sẵn sàng cảnh báo 24/7.\n";
  g_pendingBody += "   • Truy cập Web quản trị: http://" +
                   WiFi.localIP().toString() +
                   " (hoặc WiFi AP: " + String(AP_SETUP_SSID) + ")\n";
  g_pendingBody += "========================================================\n";

  xTaskCreatePinnedToCore(emailSenderTask, "EmailTask", 8192, NULL, 1, NULL, 0);
}

void emailSenderTask(void *pvParameters) {
  (void)pvParameters;
  V2Serial.println("[MAIL] Dang ket noi SMTP Gmail...");

  MailClient.networkReconnect(true);
  smtp.debug(0); // Tắt debug ra UART0 để không làm chớp chân TX (GPIO 1) đèn nền TFT
  smtp.callback(smtpCallback);

  Session_Config config;
  config.server.host_name = SMTP_HOST;
  config.server.port = SMTP_PORT;
  config.login.email = g_mailSmtpEmail.c_str();
  config.login.password = g_mailSmtpPass.c_str();
  config.login.user_domain = F("127.0.0.1");
  config.time.ntp_server = F("pool.ntp.org,time.nist.gov");
  config.time.gmt_offset = 7;
  config.time.day_light_offset = 0;

  SMTP_Message message;
  message.sender.name = F("Electrical Cabinet Monitor");
  message.sender.email = g_mailSmtpEmail.c_str();
  message.subject = g_pendingSubject;
  message.addRecipient(F("Quan Tri Vien"), g_mailRecipient.c_str());

  message.text.content = g_pendingBody;
  message.text.charSet = F("utf-8");
  message.text.transfer_encoding = "base64";
  message.priority = esp_mail_smtp_priority::esp_mail_smtp_priority_high;

  if (!smtp.connect(&config)) {
    g_lastMailStatus = "Lỗi SMTP (" + String(smtp.errorCode()) + ")";
    V2Serial.printf("[MAIL] Loi ket noi SMTP (%d): %s\n", smtp.errorCode(),
                  smtp.errorReason().c_str());
  } else if (!MailClient.sendMail(&smtp, &message)) {
    g_lastMailStatus = "Gửi thất bại";
    V2Serial.printf("[MAIL] Loi gui mail (%d): %s\n", smtp.errorCode(),
                  smtp.errorReason().c_str());
  } else {
    g_lastMailStatus = "Gửi thành công!";
  }

  smtp.closeSession();
  g_isSendingMail = false;
  vTaskDelete(NULL);
}

void smtpCallback(SMTP_Status status) {
  if (status.success()) {
    g_lastMailStatus = "Gửi thành công!";
    V2Serial.printf("[MAIL] Gui thanh cong (%d mail)!\n",
                  status.completedCount());
    smtp.sendingResult.clear();
  }
}
