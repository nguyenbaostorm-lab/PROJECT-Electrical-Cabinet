/**
 * CODE TEST MÀN HÌNH ST7735 BẰNG THƯ VIỆN ADAFRUIT (KHÔNG CẦN CẤU HÌNH FILE GÌ CẢ)
 * Dành cho bạn nếu TFT_eSPI vẫn chưa nhận.
 * Chân:
 *   SCL -> GPIO 18
 *   SDA -> GPIO 23
 *   CS  -> GPIO 5
 *   DC  -> GPIO 16
 *   RST -> GPIO 17
 *   BLK -> 3.3V
 */

#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>

#define TFT_CS   5
#define TFT_DC   16
#define TFT_RST  17

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n[ADAFRUIT] Khoi dong test ST7735...");

  // Khoi tao man hinh (Thu INITR_BLACKTAB, neu khong len thi doi thanh INITR_REDTAB)
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1); // Ngang

  // Test doi 3 mau: DO -> XANH LA -> XANH DUONG
  Serial.println("Doi mau DO...");
  tft.fillScreen(ST77XX_RED);
  delay(1000);

  Serial.println("Doi mau XANH LA...");
  tft.fillScreen(ST77XX_GREEN);
  delay(1000);

  Serial.println("Doi mau XANH DUONG...");
  tft.fillScreen(ST77XX_BLUE);
  delay(1000);

  tft.fillScreen(ST77XX_BLACK);

  // Ve chu to ro
  tft.drawRect(0, 0, tft.width(), tft.height(), ST77XX_WHITE);
  tft.drawRect(2, 2, tft.width()-4, tft.height()-4, ST77XX_YELLOW);

  tft.setTextSize(2);
  tft.setTextColor(ST77XX_YELLOW);
  tft.setCursor(15, 20);
  tft.println("ESP32 DEVKIT");

  tft.setTextColor(ST77XX_GREEN);
  tft.setCursor(15, 50);
  tft.println("ST7735 OK!");

  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(15, 80);
  tft.println("HELLO THY!");

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(15, 110);
  tft.println("GPIO: 23, 18, 5, 16, 17");
}

void loop() {
  // Nhap nhay text
  tft.fillRect(15, 80, 130, 20, ST77XX_BLACK);
  delay(500);
  tft.setTextSize(2);
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(15, 80);
  tft.println("HELLO THY!");
  delay(500);
}
