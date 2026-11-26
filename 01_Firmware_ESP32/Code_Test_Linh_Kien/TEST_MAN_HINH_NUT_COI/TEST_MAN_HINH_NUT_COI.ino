/**
 * ============================================================
 *  TEST CODE — Màn hình ST7735S + 4 Nút Nhấn + 2 Còi Buzzer
 *  Dự án   : Electrical Cabinet Monitor
 *  Board   : ESP32 DevKit V1
 * ============================================================
 *  CHỨC NĂNG:
 *    - Khởi động: Màn hình hiện chữ chào, còi bíp 2 lần
 *    - BTN1 (GPIO25): Hiện "BUTTON 1" lên màn hình + còi 1 bíp ngắn
 *    - BTN2 (GPIO26): Hiện "BUTTON 2" lên màn hình + còi 2 bíp ngắn
 *    - BTN3 (GPIO27): Hiện "BUTTON 3" lên màn hình + còi 1 bíp dài
 *    - BTN4 (GPIO14): Hiện "BUTTON 4" lên màn hình + còi 2 lần dài
 *    - Trạng thái nút hiện màu khác nhau trên màn hình
 * ============================================================
 */

#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>

// ============================================================
// KHAI BÁO CHÂN
// ============================================================

// Màn hình ST7735S
#define TFT_CS    5
#define TFT_RST   17
#define TFT_DC    16

// 4 Nút nhấn (INPUT_PULLUP — nhấn = LOW)
#define BTN1  25
#define BTN2  26
#define BTN3  27
#define BTN4  14

// 2 Còi Buzzer
#define COI1  12
#define COI2  32

// ============================================================
// KHỞI TẠO MÀN HÌNH
// ============================================================

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);

// ============================================================
// DEBOUNCE ĐƠN GIẢN
// ============================================================

bool docNut(uint8_t pin) {
  if (digitalRead(pin) == LOW) {
    delay(50);                       // Chờ chống rung
    if (digitalRead(pin) == LOW) {
      while (digitalRead(pin) == LOW); // Chờ nhả nút
      return true;
    }
  }
  return false;
}

// ============================================================
// HÀM BÍP CÒI
// ============================================================

void bip(uint8_t coiPin, int soLan, int thoiGianMs) {
  for (int i = 0; i < soLan; i++) {
    digitalWrite(coiPin, HIGH);
    delay(thoiGianMs);
    digitalWrite(coiPin, LOW);
    if (i < soLan - 1) delay(80);
  }
}

// ============================================================
// HÀM VẼ KHUNG MÀN HÌNH (gọi 1 lần sau mỗi lần nhấn nút)
// ============================================================

void veKhung() {
  tft.fillScreen(ST77XX_BLACK);

  // Tiêu đề nền xanh dương
  tft.fillRect(0, 0, tft.width(), 18, ST77XX_BLUE);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(1);
  tft.setCursor(8, 5);
  tft.print("  TEST ESP32 BOARD  ");

  // Đường kẻ ngang
  tft.drawFastHLine(0, 19, tft.width(), ST77XX_WHITE);
  tft.drawFastHLine(0, tft.height() - 20, tft.width(), ST77XX_WHITE);

  // Hướng dẫn phía dưới
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(4, tft.height() - 14);
  tft.print("Nhan BTN1~4 de test");
}

// ============================================================
// HÀM HIỂN THỊ TRẠNG THÁI NÚT LÊN MÀN HÌNH
// ============================================================

void hienThi(const char* tenNut, uint16_t mauNen, uint16_t mauChu,
             const char* moTa1, const char* moTa2) {
  // Vùng nội dung chính (giữa 2 đường kẻ)
  tft.fillRect(0, 20, tft.width(), tft.height() - 40, mauNen);

  // Tên nút — chữ to
  tft.setTextSize(3);
  tft.setTextColor(mauChu);
  int16_t x = (tft.width() - strlen(tenNut) * 18) / 2;
  tft.setCursor(x > 0 ? x : 2, 32);
  tft.print(tenNut);

  // Mô tả dòng 1
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(6, 70);
  tft.print(moTa1);

  // Mô tả dòng 2
  tft.setCursor(6, 84);
  tft.print(moTa2);
}

// ============================================================
// SETUP
// ============================================================

void setup() {
  Serial.begin(115200);
  Serial.println("\n[BOOT] Test Man Hinh + Nut Nhan + Coi");

  // Nút nhấn
  pinMode(BTN1, INPUT_PULLUP);
  pinMode(BTN2, INPUT_PULLUP);
  pinMode(BTN3, INPUT_PULLUP);
  pinMode(BTN4, INPUT_PULLUP);

  // Còi
  pinMode(COI1, OUTPUT);
  pinMode(COI2, OUTPUT);
  digitalWrite(COI1, LOW);
  digitalWrite(COI2, LOW);

  // Màn hình
  tft.initR(INITR_BLACKTAB); // Đổi sang INITR_GREENTAB nếu màu sai
  tft.setRotation(1);        // Nằm ngang
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextWrap(false);

  // === MÀN HÌNH KHỞI ĐỘNG ===
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_YELLOW);
  tft.setTextSize(2);
  tft.setCursor(10, 20);
  tft.print("ESP32 READY!");

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_GREEN);
  tft.setCursor(10, 50);
  tft.print("Man hinh: OK");
  tft.setCursor(10, 65);
  tft.print("Nut nhan: OK");
  tft.setCursor(10, 80);
  tft.print("Coi 1&2 : OK");

  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(10, 100);
  tft.print("-> Nhan nut de bat dau");

  Serial.println("[BOOT] Man hinh da len!");

  // Còi bíp 2 lần khi khởi động
  bip(COI1, 2, 100);
  delay(100);
  bip(COI2, 2, 100);

  delay(2000);
  veKhung(); // Vẽ màn hình chính
}

// ============================================================
// LOOP
// ============================================================

void loop() {

  // ---- BTN1: Nền xanh lá, còi 1 bíp ngắn ----
  if (docNut(BTN1)) {
    Serial.println("[BTN1] Nhan!");
    hienThi("BTN 1", ST77XX_DARKGREEN, ST77XX_WHITE,
            "COI: 1 bip ngan",
            "GPIO25 -> COI1 (GPIO12)");
    bip(COI1, 1, 150);
  }

  // ---- BTN2: Nền xanh dương, còi 2 bíp ngắn ----
  if (docNut(BTN2)) {
    Serial.println("[BTN2] Nhan!");
    hienThi("BTN 2", ST77XX_NAVY, ST77XX_YELLOW,
            "COI: 2 bip ngan",
            "GPIO26 -> COI2 (GPIO32)");
    bip(COI2, 2, 150);
  }

  // ---- BTN3: Nền đỏ, còi 1 bíp dài ----
  if (docNut(BTN3)) {
    Serial.println("[BTN3] Nhan!");
    hienThi("BTN 3", ST77XX_RED, ST77XX_WHITE,
            "COI: 1 bip dai",
            "GPIO27 -> COI1 (GPIO12)");
    bip(COI1, 1, 600);
  }

  // ---- BTN4: Nền tím, còi 2 bíp dài ----
  if (docNut(BTN4)) {
    Serial.println("[BTN4] Nhan!");
    hienThi("BTN 4", 0x600F, ST77XX_CYAN,
            "COI: 2 bip dai",
            "GPIO14 -> COI2 (GPIO32)");
    bip(COI2, 2, 600);
  }

}
