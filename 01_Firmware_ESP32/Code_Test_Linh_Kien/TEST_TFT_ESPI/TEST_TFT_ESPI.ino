#include <TFT_eSPI.h>
#include <SPI.h>

TFT_eSPI tft = TFT_eSPI();

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n[BAT DAU] Dang khoi tao man hinh TFT ST7735...");

  // 1. Khoi tao man hinh
  tft.init();
  tft.setRotation(1); // 0: Doc, 1: Ngang, 2: Dao doc, 3: Dao ngang

  // 2. Chay test doi mau toan man hinh (de biet ngay man hinh co nhan lenh khong)
  Serial.println("[TEST] Mau DO (RED)...");
  tft.fillScreen(TFT_RED);
  delay(1000);

  Serial.println("[TEST] Mau XANH LA (GREEN)...");
  tft.fillScreen(TFT_GREEN);
  delay(1000);

  Serial.println("[TEST] Mau XANH DUONG (BLUE)...");
  tft.fillScreen(TFT_BLUE);
  delay(1000);

  Serial.println("[TEST] Mau DEN (BLACK)...");
  tft.fillScreen(TFT_BLACK);
  delay(500);

  // 3. Ve khung va hien thi chu
  // Khung viền ngoài
  tft.drawRect(0, 0, tft.width(), tft.height(), TFT_WHITE);
  tft.drawRect(2, 2, tft.width() - 4, tft.height() - 4, TFT_YELLOW);

  // Dòng 1: Tiêu đề nền xanh chữ trắng
  tft.fillRect(5, 5, tft.width() - 10, 24, TFT_NAVY);
  tft.setTextColor(TFT_WHITE, TFT_NAVY);
  tft.setTextSize(2);
  tft.setCursor(15, 9);
  tft.print("ESP32 DEVKIT");

  // Dòng 2: Chữ vàng nền đen to rõ
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.setTextSize(2);
  tft.setCursor(15, 38);
  tft.print("TFT ST7735S");

  // Dòng 3: Chữ xanh lá
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.setTextSize(2);
  tft.setCursor(15, 65);
  tft.print("HELLO THY!");

  // Dòng 4: Chữ xanh cyan
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.setTextSize(1);
  tft.setCursor(15, 95);
  tft.print("Test OK! GPIO 23,18,5,16,17");

  Serial.println("[XONG] Da gui toan bo lenh ve chu len man hinh!");
}

void loop() {
  static uint32_t count = 0;
  count++;

  // In số đếm chạy liên tục ở góc dưới để thấy màn hình đang chạy
  tft.setTextColor(TFT_MAGENTA, TFT_BLACK);
  tft.setTextSize(1);
  tft.setCursor(15, 110);
  tft.printf("Dem: %lu giay", count);

  Serial.printf("[LOOP] Dang chay giay thu: %lu\n", count);
  delay(1000);
}
