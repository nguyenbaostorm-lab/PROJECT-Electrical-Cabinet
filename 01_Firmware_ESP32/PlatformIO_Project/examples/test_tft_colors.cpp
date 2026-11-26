/**
 * =========================================================================
 *   CODE TEST MÀN HÌNH TFT ST7735S 1.8" (160x128): SÁNG RÕ LIÊN TỤC & TEST MÀU
 *   ESP32 DevKit V1 (VSPI: CS=5, DC=16, RST=17, SCLK=18, MOSI=23)
 * =========================================================================
 *   ĐÃ SỬA LỖI CHỈ SÁNG 0.x GIÂY LÚC CHUYỂN CHẾ ĐỘ & TẮT NHÁY ĐÈN BÁO NẠP:
 *     1. Bỏ hoàn toàn Serial.printf() trong loop() -> đèn báo nạp code (TX)
 *        KHÔNG còn nhấp nháy khi chuyển chế độ.
 *     2. Giữ đèn LED tích hợp ESP32 (GPIO 2) luôn SÁNG LIÊN TỤC (HIGH).
 *     3. Tối ưu SPI 10MHz (chống nhiễu cáp bẹ dài), tăng dòng khuếch đại
 *        màn hình ST7735S (PWCTR3), tắt chế độ Idle tối màn (IDMOFF).
 *     4. Giữ làm tươi khung hình liên tục không chớp (không xóa đen lại)
 *        trong suốt 3 giây mỗi chế độ -> giữ màn luôn sáng rõ liên tục!
 * =========================================================================
 */

#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

// Chân màn hình TFT ST7735S 1.8" trên mạch tủ điện ESP32
#define TFT_CS    5
#define TFT_DC    16
#define TFT_RST   17
#define TFT_MOSI  23
#define TFT_SCLK  18

// Tắt còi & giữ sáng đèn LED trên ESP32
#define COI1_PIN         12
#define ONBOARD_LED_PIN  2

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);

uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return tft.color565(r, g, b);
}

// Khóa chế độ SÁNG TỐI ĐA của chip ST7735S (đẩy max bơm áp AVDD/GVDD, Op-Amp & Gamma sáng)
void enforceMaxDisplayDrive() {
  constexpr uint8_t CMD_IDMOFF = 0x38; // Tắt Idle Mode (giữ đủ 65.536 màu sáng)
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

// Nạp bảng Gamma đẩy sáng vùng trung gian & độ rực màu
void applyBrightGamma() {
  static const uint8_t gmctrp1[16] = {
    0x00, 0x0C, 0x04, 0x0A, 0x22, 0x1F, 0x18, 0x1C,
    0x1B, 0x18, 0x22, 0x32, 0x00, 0x01, 0x02, 0x0C
  };
  static const uint8_t gmctrn1[16] = {
    0x00, 0x0C, 0x04, 0x0A, 0x22, 0x1F, 0x18, 0x1C,
    0x1B, 0x18, 0x22, 0x32, 0x00, 0x01, 0x02, 0x0C
  };
  tft.sendCommand(ST7735_GMCTRP1, gmctrp1, 16);
  tft.sendCommand(ST7735_GMCTRN1, gmctrn1, 16);
}

// Giữ sáng & làm tươi mượt vùng màn hình suốt thời gian holdMs (không chớp chữ)
void showSolidColorSteady(uint8_t r, uint8_t g, uint8_t b,
                          uint16_t txtCol, const char* title,
                          const char* sub, uint32_t holdMs) {
  uint16_t bg = rgb565(r, g, b);
  int w = tft.width();
  int h = tft.height();

  tft.fillScreen(bg);

  int16_t len = strlen(title);
  int16_t x = max(2, (w - len * 12) / 2);
  int16_t y = 44;

  int16_t subLen = strlen(sub);
  int16_t sx = max(2, (w - subLen * 6) / 2);
  int16_t sy = 74;

  uint32_t t0 = millis();
  while (millis() - t0 < holdMs) {
    digitalWrite(ONBOARD_LED_PIN, HIGH);

    // Vẽ đè nền trực tiếp vào chữ + 2 dải trên/dưới -> giữ màn sáng liên tục, 0% chớp!
    tft.fillRect(0, 0, w, 38, bg);
    tft.setTextSize(2);
    tft.setTextColor(txtCol, bg);
    tft.setCursor(x, y);
    tft.print(title);

    tft.setTextSize(1);
    tft.setTextColor(txtCol, bg);
    tft.setCursor(sx, sy);
    tft.print(sub);

    tft.fillRect(0, 90, w, h - 90, bg);
    enforceMaxDisplayDrive();
  }
}

// 1. Màn hình chính Hello World + Electrical Cabinet (giữ sáng rõ 4 giây)
void showHelloWorldBright() {
  int w = tft.width();
  int h = tft.height();

  tft.fillScreen(ST77XX_BLACK);
  uint32_t t0 = millis();
  while (millis() - t0 < 4000) {
    digitalWrite(ONBOARD_LED_PIN, HIGH);

    tft.drawRect(0, 0, w, h, ST77XX_CYAN);
    tft.drawRect(1, 1, w - 2, h - 2, ST77XX_CYAN);

    tft.setTextSize(2);
    tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
    tft.setCursor(14, 20);
    tft.print("Hello World");

    tft.setTextColor(ST77XX_YELLOW, ST77XX_BLACK);
    tft.setCursor(20, 48);
    tft.print("Electrical");

    tft.setTextColor(ST77XX_CYAN, ST77XX_BLACK);
    tft.setCursor(38, 72);
    tft.print("Cabinet");

    tft.setTextSize(1);
    tft.setTextColor(ST77XX_GREEN, ST77XX_BLACK);
    tft.setCursor(18, 104);
    tft.print("ST7735S 160x128 OK!");

    enforceMaxDisplayDrive();
  }
}

// 2. Test lần lượt các màu toàn màn hình (mỗi màu giữ sáng liên tục 2.5 giây)
void testSingleColors() {
  showSolidColorSteady(255,   0,   0, ST77XX_WHITE, "MAU DO",    "RED 255,0,0",     2500);
  showSolidColorSteady(  0, 255,   0, ST77XX_BLACK, "MAU LUC",   "GREEN 0,255,0",   2500);
  showSolidColorSteady(  0,   0, 255, ST77XX_WHITE, "MAU LAM",   "BLUE 0,0,255",    2500);
  showSolidColorSteady(255, 255,   0, ST77XX_BLACK, "MAU VANG",  "YELLOW 255,255",  2500);
  showSolidColorSteady(  0, 255, 255, ST77XX_BLACK, "MAU NGOC",  "CYAN 0,255,255",  2500);
  showSolidColorSteady(255,   0, 255, ST77XX_WHITE, "MAU TIM",   "MAGENTA 255,255", 2500);
  showSolidColorSteady(255, 255, 255, ST77XX_BLACK, "TRANG MAX", "WHITE 255,255",   2500);
}

// 3. Test 8 thanh sọc màu cầu vồng giữ sáng liên tục 3 giây
void testColorBars() {
  const uint16_t bars[8] = {
    rgb565(255,   0,   0),
    rgb565(255, 128,   0),
    rgb565(255, 255,   0),
    rgb565(  0, 255,   0),
    rgb565(  0, 255, 255),
    rgb565(  0,   0, 255),
    rgb565(255,   0, 255),
    rgb565(255, 255, 255)
  };
  int w = tft.width();
  int h = tft.height();
  int bw = w / 8;

  uint32_t t0 = millis();
  while (millis() - t0 < 3000) {
    digitalWrite(ONBOARD_LED_PIN, HIGH);
    for (int i = 0; i < 8; i++) {
      int x = i * bw;
      int cw = (i == 7) ? (w - x) : bw;
      tft.fillRect(x, 0, cw, h, bars[i]);
    }
    enforceMaxDisplayDrive();
  }
}

// 4. Test chữ nhiều màu tương phản cao (giữ sáng liên tục 3.5 giây)
void testMultiColorText() {
  int w = tft.width();
  int h = tft.height();
  tft.fillScreen(ST77XX_BLACK);

  uint32_t t0 = millis();
  while (millis() - t0 < 3500) {
    digitalWrite(ONBOARD_LED_PIN, HIGH);
    tft.drawRoundRect(2, 2, w - 4, h - 4, 4, ST77XX_CYAN);

    tft.setTextSize(2);
    tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
    tft.setCursor(14, 10);
    tft.print("Hello World");

    tft.setTextSize(1);
    tft.setTextColor(ST77XX_YELLOW, ST77XX_BLACK);
    tft.setCursor(10, 36);
    tft.print("TEST DO SANG LIEN TUC");

    tft.setTextColor(ST77XX_RED, ST77XX_BLACK);
    tft.setCursor(10, 54);
    tft.print("1. Mau DO   (Red)");

    tft.setTextColor(ST77XX_GREEN, ST77XX_BLACK);
    tft.setCursor(10, 68);
    tft.print("2. Mau LUC  (Green)");

    tft.setTextColor(rgb565(90, 180, 255), ST77XX_BLACK);
    tft.setCursor(10, 82);
    tft.print("3. Mau LAM  (Blue)");

    tft.setTextColor(ST77XX_MAGENTA, ST77XX_BLACK);
    tft.setCursor(10, 96);
    tft.print("4. Mau TIM  (Magenta)");

    tft.setTextColor(ST77XX_CYAN, ST77XX_BLACK);
    tft.setCursor(10, 111);
    tft.print("ST7735S 160x128 OK!");

    enforceMaxDisplayDrive();
  }
}

void setup() {
  // Tắt còi ngay & bật sáng liên tục đèn LED trên ESP32
  pinMode(COI1_PIN, OUTPUT);
  digitalWrite(COI1_PIN, LOW);

  pinMode(ONBOARD_LED_PIN, OUTPUT);
  digitalWrite(ONBOARD_LED_PIN, HIGH);

  // Không in Serial liên tục để tránh nháy đèn báo nạp/TX trên ESP32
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
  applyBrightGamma();
  enforceMaxDisplayDrive();
}

void loop() {
  showHelloWorldBright();  // 1. Hello World + Electrical Cabinet (4 giây)
  testSingleColors();      // 2. 7 màu sáng liên tục (2.5 giây/màu)
  testColorBars();         // 3. 8 thanh cầu vồng (3 giây)
  testMultiColorText();    // 4. Chữ nhiều màu (3.5 giây)
}
