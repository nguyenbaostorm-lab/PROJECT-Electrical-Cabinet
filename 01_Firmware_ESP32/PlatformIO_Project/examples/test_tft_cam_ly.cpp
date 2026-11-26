/**
 * =========================================================================
 *   CODE TEST MÀN HÌNH TFT ST7735S 1.8" (160x128): "YÊU CẨM LY"
 *   ESP32 DevKit V1 (VSPI: CS=5, DC=16, RST=17, SCLK=18, MOSI=23)
 * =========================================================================
 *   - Hiệu ứng trái tim đập theo nhịp tim (đồng bộ với LED GPIO 2)
 *   - Chữ "YÊU CẨM LY" sắc nét kèm dấu tiếng Việt tự vẽ + khung viền neon
 *   - Tim nhỏ bay lên hai bên + sao lấp lánh nền tối chống chớp nháy
 *   - Dòng chữ ngọt ngào tự đổi mỗi 3 giây
 * =========================================================================
 */

#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

// Chân màn hình TFT ST7735S 1.8"
#define TFT_CS    5
#define TFT_DC    16
#define TFT_RST   17
#define TFT_MOSI  23
#define TFT_SCLK  18

// Tắt còi khi khởi động & nháy LED theo nhịp tim
#define COI1_PIN         12
#define ONBOARD_LED_PIN  2

// Bảng màu RGB565 nổi bật
#define COL_BG        0x0000
#define COL_RED       0xF800
#define COL_BRIGHTRED 0xF986
#define COL_PINK      0xF81F
#define COL_HOTPINK   0xFB56
#define COL_SOFT_PINK 0xFE19
#define COL_GOLD      0xFEA0
#define COL_CYAN      0x07FF
#define COL_WHITE     0xFFFF
#define COL_DARK_PINK 0x4008

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);

// Dòng chữ ngọt ngào chạy luân phiên ở phía dưới
const char* MESSAGES[] = {
  "MAI BEN NHAU NHE!",
  "CUTE NHAT THE GIOI",
  "LOVE YOU 3000 <3",
  "CHUC EM LUON VUI!"
};
constexpr uint8_t NUM_MESSAGES = sizeof(MESSAGES) / sizeof(MESSAGES[0]);

// Trái tim mini bay lên ở 2 bên mép
struct MiniHeart {
  int16_t x;
  int16_t y;
  int8_t  speed;
  uint16_t color;
};

MiniHeart miniHearts[] = {
  {14, 110, 2, COL_PINK},
  {26,  72, 1, COL_HOTPINK},
  {134, 96, 2, COL_RED},
  {146, 56, 1, COL_SOFT_PINK}
};
constexpr uint8_t NUM_MINI = sizeof(miniHearts) / sizeof(miniHearts[0]);

// Sao lấp lánh
struct Star {
  int16_t x;
  int16_t y;
  bool    lit;
};

Star stars[] = {
  {12, 18, true},  {34, 14, false}, {126, 16, true}, {148, 22, false},
  {10, 50, false}, {150, 44, true}, {18, 92, true},  {142, 88, false},
  {38, 112, true}, {122, 114, false}
};
constexpr uint8_t NUM_STARS = sizeof(stars) / sizeof(stars[0]);

// =========================================================================
// HÀM VẼ TRÁI TIM MƯỢT (KHÔNG CHỚP NHÁY)
// =========================================================================
void drawHeart(int16_t cx, int16_t cy, int16_t r, uint16_t color) {
  // Hai nửa hình tròn phía trên
  int16_t offset = r - 1;
  tft.fillCircle(cx - offset, cy - r / 3, r, color);
  tft.fillCircle(cx + offset, cy - r / 3, r, color);

  // Phần tam giác nhọn phía dưới
  int16_t topY = cy - r / 3 + (r * 3) / 10;
  int16_t botY = cy + (r * 19) / 10;
  int16_t halfW = (r * 19) / 10;
  tft.fillTriangle(cx - halfW, topY, cx + halfW, topY, cx, botY, color);

  // Chấm sáng bóng nhỏ trên tim (nếu tim đủ lớn)
  if (r >= 7 && color != COL_BG) {
    tft.fillCircle(cx - offset - r / 3, cy - r / 2, max(1, r / 4), COL_WHITE);
  }
}

void drawMiniHeart(int16_t x, int16_t y, uint16_t color) {
  tft.fillCircle(x - 2, y, 2, color);
  tft.fillCircle(x + 2, y, 2, color);
  tft.fillTriangle(x - 4, y + 1, x + 4, y + 1, x, y + 6, color);
}

// =========================================================================
// VẼ CHỮ "YÊU CẨM LY" KÈM DẤU TIẾNG VIỆT SẮC NÉT
// =========================================================================
void drawYeuCamLy(int16_t y, uint16_t mainCol, uint16_t shadowCol) {
  const char* txt = "YEU CAM LY";
  int16_t x = 20; // 10 ký tự * 12px = 120px -> căn giữa màn 160px

  tft.setTextSize(2);
  tft.setTextWrap(false);

  // Đổ bóng nhẹ cho chữ nổi khối
  tft.setTextColor(shadowCol);
  tft.setCursor(x + 1, y + 1);
  tft.print(txt);

  // Chữ chính
  tft.setTextColor(mainCol);
  tft.setCursor(x, y);
  tft.print(txt);

  // Vẽ dấu mũ '^' trên chữ E (ký tự thứ 1 -> x = 20 + 12 = 32, tâm ~ 37)
  int16_t eCx = x + 12 + 5;
  tft.drawLine(eCx - 3, y - 2, eCx,     y - 5, mainCol);
  tft.drawLine(eCx,     y - 5, eCx + 3, y - 2, mainCol);
  tft.drawLine(eCx - 3, y - 3, eCx,     y - 6, mainCol);
  tft.drawLine(eCx,     y - 6, eCx + 3, y - 3, mainCol);

  // Vẽ dấu mũ '^' trên chữ A (ký tự thứ 5 -> x = 20 + 60 = 80, tâm ~ 85)
  int16_t aCx = x + 60 + 5;
  tft.drawLine(aCx - 3, y - 2, aCx,     y - 5, mainCol);
  tft.drawLine(aCx,     y - 5, aCx + 3, y - 2, mainCol);
  tft.drawLine(aCx - 3, y - 3, aCx,     y - 6, mainCol);
  tft.drawLine(aCx,     y - 6, aCx + 3, y - 3, mainCol);

  // Dấu hỏi nhỏ bên phải mũ chữ A -> thành "Ẩ"
  tft.drawPixel(aCx + 4, y - 7, COL_GOLD);
  tft.drawPixel(aCx + 5, y - 8, COL_GOLD);
  tft.drawPixel(aCx + 6, y - 7, COL_GOLD);
  tft.drawPixel(aCx + 5, y - 6, COL_GOLD);
  tft.drawPixel(aCx + 5, y - 4, COL_GOLD);
}

void drawBottomMessage(uint8_t idx) {
  // Xóa vùng hộp chữ dưới
  tft.fillRoundRect(16, 100, 128, 18, 4, COL_DARK_PINK);
  tft.drawRoundRect(16, 100, 128, 18, 4, COL_HOTPINK);

  const char* msg = MESSAGES[idx];
  int16_t len = strlen(msg);
  int16_t x = (160 - len * 6) / 2;

  tft.setTextSize(1);
  tft.setTextColor(COL_GOLD);
  tft.setCursor(x, 105);
  tft.print(msg);
}

void drawStaticFrame() {
  tft.fillScreen(COL_BG);
  // Khung viền đôi bo tròn
  tft.drawRoundRect(2, 2, 156, 124, 8, COL_HOTPINK);
  tft.drawRoundRect(4, 4, 152, 120, 6, COL_DARK_PINK);

  // Chữ chính "YÊU CẨM LY"
  drawYeuCamLy(72, COL_WHITE, COL_HOTPINK);

  // Đường trang trí nhỏ dưới chữ
  tft.drawFastHLine(34, 92, 92, COL_PINK);
  tft.fillCircle(34, 92, 2, COL_GOLD);
  tft.fillCircle(126, 92, 2, COL_GOLD);

  drawBottomMessage(0);
}

// =========================================================================
// SETUP & LOOP
// =========================================================================
void setup() {
  // Tắt còi ngay lập tức tránh kêu
  pinMode(COI1_PIN, OUTPUT);
  digitalWrite(COI1_PIN, LOW);

  pinMode(ONBOARD_LED_PIN, OUTPUT);
  digitalWrite(ONBOARD_LED_PIN, LOW);

  Serial.begin(115200);
  delay(200);
  Serial.println("\n=== TEST MAN HINH TFT: YEU CAM LY ===");

  SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1); // 160x128 ngang

  drawStaticFrame();
}

void loop() {
  static uint32_t lastBeatMs = 0;
  static uint32_t lastAnimMs = 0;
  static uint32_t lastMsgMs  = 0;
  static uint8_t  beatStep   = 0;
  static uint8_t  msgIdx     = 0;

  uint32_t now = millis();

  // 1. Nhịp đập trái tim lớn ở giữa trên (cx=80, cy=34)
  // Chu kỳ nhịp tim: phình to -> nhỏ -> phình nhẹ -> nghỉ
  const uint16_t beatDelays[4] = {160, 140, 160, 480};
  const int16_t  beatRadii[4]  = {12,   9,  11,   9};
  const uint16_t beatColors[4] = {COL_RED, COL_HOTPINK, COL_BRIGHTRED, COL_HOTPINK};

  if (now - lastBeatMs >= beatDelays[beatStep]) {
    lastBeatMs = now;
    beatStep = (beatStep + 1) % 4;

    // Xóa vùng trái tim lớn rồi vẽ lại theo kích thước mới
    tft.fillRect(54, 12, 52, 46, COL_BG);
    drawHeart(80, 34, beatRadii[beatStep], beatColors[beatStep]);

    // Nháy LED ESP32 đồng bộ theo nhịp tim
    digitalWrite(ONBOARD_LED_PIN, (beatStep == 0 || beatStep == 2) ? HIGH : LOW);
  }

  // 2. Hiệu ứng tim mini bay lên + sao lấp lánh (mỗi 90ms)
  if (now - lastAnimMs >= 90) {
    lastAnimMs = now;

    // Tim nhỏ bay lên ở 2 cột mép (không đè lên chữ ở giữa)
    for (uint8_t i = 0; i < NUM_MINI; i++) {
      // Xóa vị trí cũ
      drawMiniHeart(miniHearts[i].x, miniHearts[i].y, COL_BG);

      miniHearts[i].y -= miniHearts[i].speed;
      if (miniHearts[i].y < 12) {
        miniHearts[i].y = 114;
      }

      // Vẽ vị trí mới (tránh vẽ đè lên khung chữ dưới y >= 98 ở vùng x trong 16..144)
      if (!(miniHearts[i].y >= 94 && miniHearts[i].x >= 12 && miniHearts[i].x <= 148)) {
        drawMiniHeart(miniHearts[i].x, miniHearts[i].y, miniHearts[i].color);
      }
    }

    // Sao lấp lánh ngẫu nhiên 1 ngôi sao mỗi khung
    uint8_t s = random(0, NUM_STARS);
    stars[s].lit = !stars[s].lit;
    uint16_t scol = stars[s].lit ? COL_GOLD : COL_BG;
    tft.drawPixel(stars[s].x, stars[s].y, scol);
    tft.drawPixel(stars[s].x - 1, stars[s].y, stars[s].lit ? COL_SOFT_PINK : COL_BG);
    tft.drawPixel(stars[s].x + 1, stars[s].y, stars[s].lit ? COL_SOFT_PINK : COL_BG);
    tft.drawPixel(stars[s].x, stars[s].y - 1, stars[s].lit ? COL_SOFT_PINK : COL_BG);
    tft.drawPixel(stars[s].x, stars[s].y + 1, stars[s].lit ? COL_SOFT_PINK : COL_BG);
  }

  // 3. Đổi câu chúc ngọt ngào mỗi 3 giây + đổi sắc chữ nhẹ
  if (now - lastMsgMs >= 3000) {
    lastMsgMs = now;
    msgIdx = (msgIdx + 1) % NUM_MESSAGES;
    drawBottomMessage(msgIdx);

    uint16_t txtCol = (msgIdx % 2 == 0) ? COL_WHITE : COL_SOFT_PINK;
    drawYeuCamLy(72, txtCol, COL_HOTPINK);
  }
}
