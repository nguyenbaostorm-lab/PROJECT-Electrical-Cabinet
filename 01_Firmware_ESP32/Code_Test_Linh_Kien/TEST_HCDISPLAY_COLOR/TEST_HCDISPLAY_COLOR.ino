/*
 * =========================================================================
 *   CODE TEST MÀN HÌNH TFT VỚI THƯ VIỆN HCDisplay.h
 *   Chức năng:
 *     1. Test sáng toàn màn hình từng màu (Đỏ, Lục, Lam, Vàng, Cyan, Tím, Trắng, Đen)
 *     2. Test 8 thanh sọc màu cầu vồng (kiểm tra đều màu & độ sáng)
 *     3. Test vẽ khung viền 4 cạnh + 2 đường chéo (kiểm tra lệch mép màn hình)
 *     4. Test hiển thị chữ nhiều màu & độ phân giải thực tế
 *     5. Test bật/tắt đèn nền Backlight (BL_PIN)
 * =========================================================================
 */

#include "HCDisplay.h"

#define CS_PIN  10
#define DC_PIN  9
#define RST_PIN 8
#define BL_PIN  7

HCDisplay HCDisplay; // Khởi tạo đối tượng thư viện

// Hàm hiển thị toàn màn hình 1 màu kèm nhãn màu ở giữa
void testFullColor(uint8_t r, uint8_t g, uint8_t b,
                   uint8_t txtR, uint8_t txtG, uint8_t txtB,
                   const char* colorName, uint16_t holdMs)
{
  HCDisplay.SetBG(r, g, b);
  HCDisplay.Clear();

  HCDisplay.SetFG(txtR, txtG, txtB);
  int cx = (HCDisplay.ResX() / 2) - 42;
  int cy = (HCDisplay.ResY() / 2) - 4;
  if (cx < 4) cx = 4;
  if (cy < 4) cy = 4;

  HCDisplay.Pos(cx, cy);
  HCDisplay.Print((char*)colorName);
  delay(holdMs);
}

// Test 1: Chạy lần lượt 8 màu cơ bản toàn màn hình
void runSingleColorTests()
{
  testFullColor(255,   0,   0, 255, 255, 255, "RED (DO)",       1000);
  testFullColor(  0, 255,   0,   0,   0,   0, "GREEN (LUC)",    1000);
  testFullColor(  0,   0, 255, 255, 255, 255, "BLUE (LAM)",     1000);
  testFullColor(255, 255,   0,   0,   0,   0, "YELLOW (VANG)",  1000);
  testFullColor(  0, 255, 255,   0,   0,   0, "CYAN (NGOC)",    1000);
  testFullColor(255,   0, 255, 255, 255, 255, "MAGENTA (TIM)",  1000);
  testFullColor(255, 255, 255,   0,   0,   0, "WHITE (TRANG)",  1000);
  testFullColor(  0,   0,   0, 255, 255, 255, "BLACK (DEN)",    1000);
}

// Test 2: Vẽ 8 dải sọc màu cầu vồng dọc kín màn hình
void runColorBarsTest()
{
  const uint8_t bars[8][3] = {
    {255,   0,   0}, // Đỏ
    {255, 128,   0}, // Cam
    {255, 255,   0}, // Vàng
    {  0, 255,   0}, // Xanh lá
    {  0, 255, 255}, // Cyan
    {  0,   0, 255}, // Xanh dương
    {255,   0, 255}, // Tím
    {255, 255, 255}  // Trắng
  };

  int w = HCDisplay.ResX();
  int h = HCDisplay.ResY();
  int barW = w / 8;

  for (int i = 0; i < 8; i++) {
    int x1 = i * barW;
    int x2 = (i == 7) ? (w - 1) : ((i + 1) * barW - 1);
    HCDisplay.SetBG(bars[i][0], bars[i][1], bars[i][2]);
    HCDisplay.Erase(x1, 0, x2, h - 1);
  }
  delay(2000);
}

// Test 3: Vẽ khung viền nhiều màu & 2 đường chéo kiểm tra mép màn hình
void runBorderAndLinesTest()
{
  int w = HCDisplay.ResX();
  int h = HCDisplay.ResY();

  HCDisplay.SetBG(0, 0, 0);
  HCDisplay.Clear();

  // Khung ngoài cùng màu Trắng sát mép
  HCDisplay.SetFG(255, 255, 255);
  HCDisplay.Rect(0, 0, w - 1, h - 1, OUTLINE, 1);

  // Các khung màu lồng nhau
  HCDisplay.SetFG(255, 0, 0);
  HCDisplay.Rect(4, 4, w - 5, h - 5, OUTLINE, 1);

  HCDisplay.SetFG(0, 255, 0);
  HCDisplay.Rect(8, 8, w - 9, h - 9, OUTLINE, 1);

  HCDisplay.SetFG(0, 128, 255);
  HCDisplay.Rect(12, 12, w - 13, h - 13, OUTLINE, 1);

  // 2 đường chéo chữ X
  HCDisplay.SetFG(255, 255, 0);
  HCDisplay.Line(0, 0, w - 1, h - 1);
  HCDisplay.Line(w - 1, 0, 0, h - 1);

  delay(2000);
}

// Test 4: Hiển thị chữ nhiều màu sắc
void runMultiColorTextTest()
{
  HCDisplay.SetBG(0, 0, 0);
  HCDisplay.Clear();

  HCDisplay.SetFG(255, 255, 255);
  HCDisplay.Pos(10, 12);
  HCDisplay.Print("Hello World!");

  HCDisplay.SetFG(0, 255, 255);
  HCDisplay.Pos(10, 30);
  HCDisplay.Print("Electrical");

  HCDisplay.SetFG(255, 255, 0);
  HCDisplay.Pos(10, 46);
  HCDisplay.Print("Cabinet Test");

  HCDisplay.SetFG(255, 0, 0);
  HCDisplay.Pos(10, 66);
  HCDisplay.Print("Mau DO (Red)");

  HCDisplay.SetFG(0, 255, 0);
  HCDisplay.Pos(10, 82);
  HCDisplay.Print("Mau LUC (Green)");

  HCDisplay.SetFG(80, 160, 255);
  HCDisplay.Pos(10, 98);
  HCDisplay.Print("Mau LAM (Blue)");

  // In độ phân giải thực tế của màn hình
  HCDisplay.SetFG(255, 0, 255);
  HCDisplay.Pos(10, 114);
  HCDisplay.Print("Res: ");
  HCDisplay.Print(HCDisplay.ResX());
  HCDisplay.Print("x");
  HCDisplay.Print(HCDisplay.ResY());

  delay(2500);
}

// Test 5: Nháy thử đèn nền Backlight (kiểm tra chân BL_PIN)
void runBacklightTest()
{
  HCDisplay.SetBG(0, 40, 120);
  HCDisplay.Clear();
  HCDisplay.SetFG(255, 255, 255);
  HCDisplay.Pos(12, 56);
  HCDisplay.Print("TEST BACKLIGHT");
  delay(800);

  for (int i = 0; i < 2; i++) {
    HCDisplay.Backlight(OFF);
    delay(400);
    HCDisplay.Backlight(ON);
    delay(600);
  }
}

void setup()
{
  HCDisplay.Init(CS_PIN, DC_PIN, RST_PIN, BL_PIN); // Khởi tạo màn hình
  HCDisplay.Backlight(ON);                         // Bật đèn nền

  // Màn hình chào ban đầu
  HCDisplay.SetBG(0, 0, 0);
  HCDisplay.Clear();
  HCDisplay.SetFG(255, 255, 255);
  HCDisplay.Pos(36, 60);
  HCDisplay.Print("Hello World!");
  delay(1500);
}

void loop()
{
  runSingleColorTests();    // 1. Sáng từng màu toàn màn hình
  runColorBarsTest();       // 2. 8 thanh màu cầu vồng
  runBorderAndLinesTest();  // 3. Khung viền & đường chéo
  runMultiColorTextTest();  // 4. Chữ nhiều màu + độ phân giải
  runBacklightTest();       // 5. Test tắt/bật đèn nền
}
