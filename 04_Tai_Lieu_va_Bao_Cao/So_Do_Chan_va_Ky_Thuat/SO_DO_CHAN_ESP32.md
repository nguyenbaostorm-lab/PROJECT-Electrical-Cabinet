# SƠ ĐỒ ĐẤU NỐI CHÂN ESP32

**Dự án:** Electrical Cabinet Monitor
**Vi điều khiển:** ESP32 DevKit V1

> [!NOTE]
> File này tách riêng từng thiết bị để dễ lắp ráp từng bước.
> Làm xong một thiết bị rồi mới sang thiết bị tiếp theo.

---

## 📋 BẢNG TỔNG HỢP NHANH — TẤT CẢ CHÂN ĐÃ DÙNG

|       GPIO       | Thiết bị                      | Vai trò                |
| :---------------: | :------------------------------ | :---------------------- |
| **GPIO 2** | DS1302 (RTC)                    | RST / CE (Chip Enable)  |
| **GPIO 4** | DHT22                           | DATA                    |
| **GPIO 5** | ST7735S                         | CS                      |
| **GPIO 12** | Còi Buzzer 1                   | Signal OUT              |
| **GPIO 13** | MQ-2                            | DO (Digital)            |
| **GPIO 14** | Nút BTN4                       | Digital IN              |
| **GPIO 15** | DS18B20                         | DQ (1-Wire)             |
| **GPIO 16** | ST7735S                         | DC                      |
| **GPIO 17** | ST7735S                         | RST                     |
| **GPIO 18** | ST7735S                         | SCK (SPI)               |
| **GPIO 19** | DS1302 (RTC)                    | CLK (SCLK)              |
| **GPIO 21** | PZEM-004T v3.0                  | RX (Nhận từ PZEM TX)  |
| **GPIO 22** | PZEM-004T v3.0                  | TX (Gửi đến PZEM RX) |
| **GPIO 23** | ST7735S                         | MOSI (SPI)              |
| **GPIO 25** | Nút BTN1                       | Digital IN              |
| **GPIO 26** | Nút BTN2                       | Digital IN              |
| **GPIO 27** | Nút BTN3                       | Digital IN              |
| **GPIO 33** | DS1302 (RTC)                    | DAT (I/O hai chiều)    |
| **GPIO 34** | MQ-2                            | AO (Analog)             |
|  **3.3V**  | ST7735S, DHT22, DS18B20, DS1302 | Nguồn 3.3V             |
| **VIN/5V** | MQ-2, PZEM-004T, BLK (qua trở) | Nguồn 5V               |
|   **GND**   | Tất cả thiết bị             | Mass chung              |

---

---

# 🖥️ MODULE 1 — MÀN HÌNH ST7735S (TFT 128×160)

## Bảng đấu dây

| Chân trên ST7735S |                      Nối vào ESP32                      | Ghi chú                                                         |
| :------------------: | :--------------------------------------------------------: | :--------------------------------------------------------------- |
|    **GND**    |                       **GND**                       | Mass chung                                                       |
|    **VCC**    | **3.3V** *(hoặc 5V nếu có IC ổn áp & J1 hở)* | Xem mục lưu ý bên dưới                                     |
| **SCL / SCK** |                     **GPIO 18**                     | SPI Clock — phần cứng VSPI                                    |
| **SDA / MOSI** |                     **GPIO 23**                     | SPI Data — phần cứng VSPI                                     |
| **RES / RST** |                     **GPIO 17**                     | Reset màn hình                                                 |
|  **DC / A0**  |                     **GPIO 16**                     | Chọn Data / Command                                             |
|     **CS**     |                      **GPIO 5**                      | Chip Select                                                      |
| **BLK / LED** |    **3.3V** *(hoặc 5V qua trở 100Ω–220Ω)*    | Đèn nền — nối thẳng 3.3V, hoặc 5V qua trở nếu còn tối |

## Sơ đồ đấu dây

```
ESP32              ST7735S
-----              -------
3.3V  ----------- VCC
GND   ----------- GND
GPIO18 ---------- SCL/SCK
GPIO23 ---------- SDA/MOSI
GPIO17 ---------- RES/RST
GPIO16 ---------- DC/A0
GPIO5  ---------- CS
3.3V  ----------- BLK/LED  (nối thẳng 3.3V; nếu còn tối dùng 5V ---[100Ω~220Ω]--- BLK)
```

## Lưu ý nguồn & độ sáng đèn nền

- **Đèn nền (`BLK / LED`) bị sáng rất yếu — có nối qua 5V được không?**
  1. Nếu bạn đang gắn điện trở 100Ω trên dây `3.3V -> BLK`, hãy **bỏ điện trở đó, nối thẳng `BLK` vào `3.3V`** trước.
  2. Nếu nối thẳng `3.3V` vẫn tối, bạn **CÓ THỂ nối `BLK` sang `5V (VIN)`**, nhưng **BẮT BUỘC mắc nối tiếp điện trở `100Ω – 220Ω`** (`5V ---[100Ω~220Ω]--- BLK`) để hạn dòng, tránh cháy đèn LED nền.
- **Chân `VCC` của màn hình:**
  - Lật mặt sau board màn hình kiểm tra: nếu thấy IC ổn áp 3 chân (thường ghi `662K` / `U1`) và **jump `J1` đang hở** thì `VCC` dùng được **5V** (trước đây cấp 3.3V qua IC ổn áp bị sụt áp cũng làm màn và đèn tối).
  - Nếu **không có IC ổn áp** hoặc **jump `J1` đã hàn chập** → **tuyệt đối chỉ cấp `3.3V` cho `VCC`** để tránh cháy chip.
- Nếu màu hiển thị sai, đổi `INITR_BLACKTAB` → `INITR_GREENTAB` hoặc `INITR_REDTAB` trong code.
- GPIO 18, 23 là SPI phần cứng (VSPI) — không thay đổi được.

---

---

# 🌡️ MODULE 2 — CẢM BIẾN NHIỆT ĐỘ & ĐỘ ẨM DHT22

## Bảng đấu dây

|    Chân trên DHT22    | Nối vào ESP32 | Ghi chú                                      |
| :----------------------: | :--------------: | :-------------------------------------------- |
| **VCC / Chân 1** |  **3.3V**  | Nguồn                                        |
| **DATA / Chân 2** | **GPIO 4** | Tín hiệu 1-Wire                             |
|  **NC / Chân 3**  | *(Bỏ trống)* | Không nối — chỉ có ở loại 4 chân rời |
| **GND / Chân 4** |  **GND**  | Mass                                          |

## Sơ đồ đấu dây

```
ESP32              DHT22
-----              -----
3.3V  ----------- VCC (chân 1)
GPIO4 ----------- DATA (chân 2)   <-- cần trở kéo 4.7kΩ lên 3.3V
                  NC   (chân 3)   <-- bỏ trống
GND   ----------- GND  (chân 4)

Trở kéo (pull-up):
3.3V ---[4.7kΩ]--- GPIO4
```

## Lưu ý

- **DHT22 module 3 chân** (có board nhỏ): đã tích hợp pull-up sẵn → cắm trực tiếp.
- **DHT22 rời 4 chân** (vỏ trắng): **bắt buộc** hàn trở $4.7k\Omega$ hoặc $10k\Omega$ giữa chân VCC và DATA.
- Đặt DHT22 cách xa MQ-2 ít nhất **5–10 cm** (MQ-2 tỏa nhiệt làm sai số DHT22).
- Thời gian lấy mẫu tối thiểu **2 giây** / lần.

---

---

# 💨 MODULE 3 — CẢM BIẾN KHÍ GAS / KHÓI MQ-2

## Bảng đấu dây

| Chân trên MQ-2 |  Nối vào ESP32  | Ghi chú                                                |
| :--------------: | :----------------: | :------------------------------------------------------ |
|  **VCC**  | **VIN (5V)** | Bắt buộc 5V — heater ăn ~150–180mA                 |
|  **GND**  |   **GND**   | Mass                                                    |
|   **AO**   | **GPIO 34** | Analog — qua cầu phân áp bảo vệ                   |
|   **DO**   | **GPIO 13** | Digital — ngưỡng đặt bằng biến trở trên module |

## ⚠️ Cầu phân áp bảo vệ ADC (bắt buộc)

> [!CAUTION]
> Chân AO của MQ-2 chạy nguồn 5V, có thể xuất ra **4.5V–5V**.
> Chân ADC của ESP32 chỉ chịu tối đa **3.3V** — **không có cầu phân áp sẽ hỏng ESP32!**

```
MQ-2 AO ---[R1 = 1kΩ]---+---> GPIO 34 (ESP32)
                         |
                      [R2 = 2kΩ]
                         |
                        GND
```

$$
V_{out} = 5V \times \frac{2k\Omega}{1k\Omega + 2k\Omega} \approx 3.33V \quad ✅
$$

## Sơ đồ đấu dây đầy đủ

```
ESP32                   MQ-2
-----                   ----
VIN (5V) ------------- VCC
GND      ------------- GND
GPIO13   ------------- DO

                        AO ---[1kΩ]---+--- GPIO34
                                      |
                                   [2kΩ]
                                      |
                                     GND
```

## Lưu ý

- MQ-2 cần **60 giây đến 3 phút làm nóng** (preheat) sau khi cấp điện mới cho số liệu chính xác.
- Chân AO cho số đọc liên tục (ADC). Chân DO chỉ báo ngưỡng (HIGH/LOW) theo biến trở trên module.
- Đặt xa DHT22 và DS18B20 vì MQ-2 tỏa nhiệt.

---

---

# 🌡️ MODULE 4 — CẢM BIẾN NHbây

## Bảng đấu dây

|      Chân trên DS18B20      |  Nối vào ESP32  | Ghi chú                        |
| :---------------------------: | :---------------: | :------------------------------ |
|    **GND (chân 1)**    |   **GND**   | Mass                            |
| **DQ / DATA (chân 2)** | **GPIO 15** | 1-Wire — cần trở kéo 4.7kΩ |
|    **VDD (chân 3)**    |  **3.3V**  | Nguồn                          |

> [!IMPORTANT]
> DS18B20 dùng giao thức **1-Wire** — có thể treo **nhiều cảm biến trên cùng 1 dây** GPIO 15.
> **Bắt buộc** có trở kéo **4.7kΩ** giữa DQ và 3.3V — thiếu trở sẽ không đọc được.

## Sơ đồ đấu dây

```
ESP32              DS18B20
-----              -------
3.3V  ----------- VDD (chân 3)
GPIO15 ---------- DQ  (chân 2)
GND   ----------- GND (chân 1)

Trở kéo (pull-up) — BẮT BUỘC:
3.3V ---[4.7kΩ]--- GPIO15
```

## Treo nhiều DS18B20 (tùy chọn)

```
3.3V ---[4.7kΩ]---+------- GPIO15 (ESP32)
                  |
                  +--- DQ (DS18B20 #1)
                  +--- DQ (DS18B20 #2)
                  +--- DQ (DS18B20 #3) ...

GND --- GND (#1) --- GND (#2) --- GND (#3)
3.3V -- VDD (#1) -- VDD (#2) -- VDD (#3)
```

## Lưu ý

- **DS18B20 loại TO-92** (3 chân rời): nhìn mặt phẳng → chân 1 = GND | chân 2 = DQ | chân 3 = VDD.
- **DS18B20 module** (có board nhỏ): đã có pull-up sẵn → cắm trực tiếp.
- Mỗi DS18B20 có địa chỉ ROM riêng → code đọc theo `index` hoặc địa chỉ cụ thể.

---

---

# 🔘 MODULE 5 — 4 NÚT NHẤN (PUSH BUTTON)

## Bảng đấu dây

|      Nút      |    Chân ESP32    | Nối cực kia | Ghi chú                    |
| :------------: | :---------------: | :-----------: | :-------------------------- |
| **BTN1** | **GPIO 25** | **GND** | INPUT_PULLUP — nhấn = LOW |
| **BTN2** | **GPIO 26** | **GND** | INPUT_PULLUP — nhấn = LOW |
| **BTN3** | **GPIO 27** | **GND** | INPUT_PULLUP — nhấn = LOW |
| **BTN4** | **GPIO 14** | **GND** | INPUT_PULLUP — nhấn = LOW |

> [!TIP]
> Dùng **INPUT_PULLUP** nội bộ ESP32 — **không cần trở ngoài**.
> Nút không nhấn = **HIGH** | Nút nhấn = **LOW**

## Sơ đồ đấu dây

```
ESP32            NÚT NHẤN
-----            ---------
GPIO25 --- [BTN1] --- GND
GPIO26 --- [BTN2] --- GND
GPIO27 --- [BTN3] --- GND
GPIO14 --- [BTN4] --- GND
```

## Chức năng mặc định trong code

| Nút | GPIO | Chức năng                         |
| :--: | :--: | :---------------------------------- |
| BTN1 |  25  | Bật / Tắt màn hình              |
| BTN2 |  26  | Test còi — 1 tiếng bíp dài     |
| BTN3 |  27  | In dữ liệu ra Serial Monitor      |
| BTN4 |  14  | Dự phòng — tự thêm chức năng |

## Lưu ý

- Code đã tích hợp **debounce phần mềm 50ms** — không cần tụ hay trở ngoài.
- GPIO 14 có thể xuất xung PWM ngắn lúc boot — không ảnh hưởng hoạt động nút nhấn.

---

---

# 🔊 MODULE 6 — CÒI BUZZER (GPIO 12)

## Bảng đấu dây

|      Chân còi      |                Nối vào                | Ghi chú                         |
| :-------------------: | :-------------------------------------: | :------------------------------- |
| **+ (dương)** | **Collector NPN** → **5V** | Dùng transistor nếu còi >30mA |
|   **- (âm)**   |              **GND**              | Mass                             |
|  **Base NPN**  |     **GPIO 12** qua trở 1kΩ     | Tín hiệu điều khiển         |

## Sơ đồ dùng transistor NPN (BC547 / 2N2222) — Khuyến nghị

```
GPIO12 ---[1kΩ]--- Base (B)
                   │
                Transistor NPN (BC547)
                   │
          Collector (C) ---[+] Còi 1 [−]--- 5V
          Emitter   (E) --- GND
```

## Sơ đồ dùng trực tiếp — Chỉ cho còi nhỏ <30mA, 3.3V

```
GPIO12 --- [+] Còi nhỏ 3V [−] --- GND
```

## Lưu ý

> [!WARNING]
> **GPIO 12 là Strapping Pin của ESP32.**
> Nếu GPIO 12 bị kéo lên HIGH lúc boot → ESP32 sẽ chọn sai điện áp flash và có thể không khởi động.
> **Giải pháp:** Dùng transistor (còi không kéo ngược lại GPIO) hoặc đổi sang GPIO 32.

- Hàm điều khiển: `buzzBeep(BUZZER1_PIN, số_lần, thời_gian_ms)`

---

---

# ⚡ MODULE 8 — ĐO NĂNG LƯỢNG ĐIỆN PZEM-004T-100A (COIL CT)

Module PZEM-004T v3.0 đo: **Điện áp (V), Dòng điện (A), Công suất (W), Năng lượng (kWh), Tần số (Hz), Hệ số công suất (PF)**.
Module được chia làm **2 KHỐI CÁCH LY QUANG HOÀN TOÀN** để đảm bảo an toàn cho vi điều khiển.

---

## 1. KHỐI CAO ÁP AC 220V (CỰC KỲ CẨN THẬN)

> [!CAUTION]
> Khu vực này có điện áp cao **220VAC** gây nguy hiểm tính mạng!
> **Ngắt aptomat / cầu dao tổng** trước khi đấu dây. Không chạm tay vào mạch khi đang cấp điện!

| Chân trên Terminal AC | Nối vào đâu                            | Ghi chú                                                            |
| :---------------------: | :----------------------------------------- | :------------------------------------------------------------------ |
|       **L**       | **Dây Pha (Lửa) 220VAC**           | Lấy từ trước hoặc sau CB tổng để đo điện áp             |
|       **N**       | **Dây Trung tính (Nguội) 220VAC** | Nối vào thanh trung tính                                         |
|     **CT 1**     | **Dây cuộn CT (Dây 1)**           | 2 đầu dây của cuộn biến dòng (không phân biệt cực tính) |
|     **CT 2**     | **Dây cuộn CT (Dây 2)**           | Nối vào đầu dây còn lại của cuộn CT                        |

### ⚠️ QUY TẮC BẮT BUỘC KHI ĐO DÒNG BẰNG CUỘN CT:

- **CHỈ LUỒN DUY NHẤT 1 SỢI DÂY PHA (L)** của tải đi xuyên qua tâm cuộn dây CT.
- **TUYỆT ĐỐI KHÔNG** luồn cả 2 dây (L và N) đi qua cuộn CT vì từ trường ngược chiều sẽ triệt tiêu nhau, kết quả đo dòng điện sẽ luôn bằng `0.00A`.

```
              ┌──────────────────────────┐
220VAC (L) ───┤ L                        │
220VAC (N) ───┤ N      PZEM-004T v3.0    │
              │                          │
              │ CT 1 ───────┐            │
              │ CT 2 ──┐    │            │
              └────────┼────┼────────────┘
                       │    │
                     [ Cuộn Biến Dòng CT ]
                       │    │
  Dây Lửa (L) Tải ═════╡════╪═════> Ra Tải (Động cơ, thiết bị tủ điện)
                       └────┘
            (Chỉ luồn 1 sợi dây L xuyên qua tâm CT)
```

---

## 2. KHỐI TÍN HIỆU DC NỐI VỚI ESP32 (UART)

| Chân trên PZEM-004T |  Nối vào ESP32  | Ghi chú                                             |
| :-------------------: | :----------------: | :--------------------------------------------------- |
|  **5V (VCC)**  | **VIN (5V)** | Bắt buộc 5V để nuôi optocoupler bên trong PZEM |
|     **GND**     |   **GND**   | Mass chung hệ thống                                |
|     **TX**     | **GPIO 21** | ESP32 RX (Nhận dữ liệu từ PZEM)                  |
|     **RX**     | **GPIO 22** | ESP32 TX (Gửi lệnh tới PZEM)                      |

### Sơ đồ bảo vệ tín hiệu UART:

```
ESP32                   PZEM-004T
-----                   ---------
VIN (5V) -------------> 5V (VCC)
GND      -------------> GND

GPIO 22 (TX) ---------> RX (PZEM nhận tín hiệu 3.3V từ ESP32 trực tiếp OK)

GPIO 21 (RX) <---[1kΩ]-- TX (Hoặc nối trực tiếp / qua cầu phân áp bảo vệ)
```

> [!TIP]
> Tín hiệu từ TX của PZEM là mức logic 5V. Để an toàn lâu dài cho GPIO 21 của ESP32 (vốn chịu mức 3.3V), bạn có thể mắc nối tiếp 1 điện trở **1kΩ** trên dây từ TX của PZEM sang GPIO 21 của ESP32.

---

## 3. KHỞI TẠO CODE (ARDUINO / C++)

Sử dụng thư viện phổ biến **`PZEM004Tv30`** (bởi *Mandul Sar*) trên Serial phần cứng thứ 2 (HardwareSerial) của ESP32:

```cpp
#include <PZEM004Tv30.h>

// Định nghĩa chân UART cho PZEM-004T
#define PZEM_RX_PIN 21   // ESP32 RX nối vào PZEM TX
#define PZEM_TX_PIN 22   // ESP32 TX nối vào PZEM RX

// Khởi tạo đối tượng PZEM dùng HardwareSerial(2)
PZEM004Tv30 pzem(Serial2, PZEM_RX_PIN, PZEM_TX_PIN);

void setup() {
    Serial.begin(115200);
}

void loop() {
    float voltage     = pzem.voltage();     // Điện áp (V)
    float current     = pzem.current();     // Dòng điện (A)
    float power       = pzem.power();       // Công suất (W)
    float energy      = pzem.energy();      // Điện năng (kWh)
    float frequency   = pzem.frequency();   // Tần số (Hz)
    float pf          = pzem.pf();          // Hệ số công suất (Cos phi)

    if (isnan(voltage)) {
        Serial.println("Lỗi: Không đọc được dữ liệu từ PZEM!");
    } else {
        Serial.printf("U: %.1fV | I: %.2fA | P: %.1fW | E: %.3fkWh | F: %.1fHz | PF: %.2f\n",
                      voltage, current, power, energy, frequency, pf);
    }
    delay(2000);
}
```

---

---

# 🕒 MODULE 9 — MẠCH THỜI GIAN THỰC RTC DS1302

Module **DS1302** giữ ngày/giờ liên tục kể cả khi mất điện nhờ pin cúc áo CR2032.
Giao tiếp 3 dây (`CLK`, `DAT`, `RST`), dùng vừa **3.3V** vừa **5V** (bắt buộc cấp **3.3V** khi dùng với ESP32 để an toàn chân GPIO).

## Bảng đấu dây

|  Chân trên DS1302  |  Nối vào ESP32  | Chức năng          | Ghi chú                                                               |
| :------------------: | :---------------: | :------------------- | :--------------------------------------------------------------------- |
|    **VCC**    |  **3.3V**  | Nguồn nuôi         | DS1302 chạy 2.0V–5.5V; dùng 3.3V để mức logic an toàn cho ESP32 |
|    **GND**    |   **GND**   | Mass chung           | Nối Mass chung hệ thống                                             |
| **CLK (SCLK)** | **GPIO 19** | Xung Clock (Output)  | Xem lưu ý chân GPIO 19 bên dưới                                  |
| **DAT (I/O)** | **GPIO 33** | Dữ liệu 2 chiều   | Chân I/O sạch, không đụng strapping / SPI                         |
|  **RST (CE)**  | **GPIO 2** | Chip Enable (Output) | LED onboard trên GPIO 2 có thể nháy rất nhẹ khi đọc giờ       |

## Sơ đồ đấu dây

```
ESP32              DS1302
-----              ------
3.3V   ----------- VCC
GND    ----------- GND
GPIO19 ----------- CLK (SCLK)
GPIO33 ----------- DAT (I/O)
GPIO2  ----------- RST (CE)
```

## Lưu ý cực kỳ quan trọng khi dùng DS1302 với ESP32

1. **Bắt buộc cấp nguồn `3.3V` cho DS1302 (không cấp 5V):**
   - Chân `DAT` là đường truyền hai chiều. Nếu cấp 5V cho DS1302 thì chân `DAT` có thể đẩy áp 5V ngược vào `GPIO 33` của ESP32. Cấp `3.3V` giúp DS1302 chạy ổn định và an toàn 100% cho ESP32.
2. **An toàn pin CR2032 (Mạch sạc nhỏ giọt — Trickle Charge):**
   - Pin **CR2032** là pin **không sạc lại được**. Một số module DS1302 giá rẻ có sẵn diode/điện trở nối từ `VCC` sang cực dương pin để sạc (dùng cho pin sạc LIR2032).
   - **Không bật** chế độ sạc nhỏ giọt (Trickle Charge) trong code khi gắn pin CR2032 thường, vì có thể làm phồng/hỏng pin.
3. **Lưu ý chân `GPIO 19` (VSPI MISO) và `GPIO 2` (Strapping pin):**
   - **`GPIO 19`**: Nếu dùng thư viện `TFT_eSPI` (mặc định `TFT_MISO = -1`) thì `GPIO 19` hoàn toàn tự do. Nếu dùng `Adafruit_ST7735`, hãy gọi `SPI.begin(18, -1, 23, 5);` trước `tft.initR(...)` hoặc gọi `Rtc.Begin();` **sau** `tft.initR(...)` để `GPIO 19` không bị khóa vào SPI MISO.
   - **`GPIO 2`**: DS1302 có sẵn điện trở kéo xuống nội ~40kΩ trên chân `RST`, nên lúc nạp code/boot `GPIO 2` vẫn giữ mức LOW bình thường (không gây lỗi nạp code).
   - *(Tùy chọn)* Nếu bạn không dùng chân `DO` của MQ-2 (`GPIO 13`), có thể thay `GPIO 2` bằng `GPIO 13` cho chân `RST` của DS1302.

## Code test đọc/ghi giờ mẫu (Thư viện `Rtc by Makuna`)

Trong **Arduino IDE** ➔ **Library Manager** (Ctrl + Shift + I) ➔ tìm **`Rtc by Makuna`** và bấm **Install** (hoặc dùng `makuna/RTC` trong PlatformIO).

```cpp
#include <ThreeWire.h>
#include <RtcDS1302.h>

// Thứ tự tham số bắt buộc: ThreeWire(DAT/IO, CLK/SCLK, RST/CE)
#define DS1302_DAT 33
#define DS1302_CLK 19
#define DS1302_RST 2

ThreeWire myWire(DS1302_DAT, DS1302_CLK, DS1302_RST);
RtcDS1302<ThreeWire> Rtc(myWire);

void setup() {
    Serial.begin(115200);
    delay(500);

    Rtc.Begin();
    RtcDateTime compiled = RtcDateTime(__DATE__, __TIME__);

    if (Rtc.GetIsWriteProtected()) {
        Rtc.SetIsWriteProtected(false);
    }
    // Tắt hẳn sạc nhỏ giọt để bảo vệ pin CR2032 không sạc
    Rtc.SetTrickleChargeSettings(DS1302Tcr_Disabled);

    if (!Rtc.IsDateTimeValid()) {
        Serial.println("[DS1302] Mat gio/pin yeu -> Cap nhat theo gio bien dich!");
        Rtc.SetDateTime(compiled);
    }
    if (!Rtc.GetIsRunning()) {
        Rtc.SetIsRunning(true);
    }

    RtcDateTime now = Rtc.GetDateTime();
    if (now < compiled) {
        Rtc.SetDateTime(compiled);
    }
}

void loop() {
    RtcDateTime now = Rtc.GetDateTime();
    Serial.printf("[RTC] %02u/%02u/%04u %02u:%02u:%02u\n",
                  now.Day(), now.Month(), now.Year(),
                  now.Hour(), now.Minute(), now.Second());
    if (!now.IsValid()) {
        Serial.println("[DS1302] CANH BAO: Kiem tra day noi hoac pin CR2032!");
    }
    delay(1000);
}
```

---

---

# ⚡ NGUỒN CẤP CHO TOÀN HỆ THỐNG

|       Nguồn       | Cấp cho                               | Ghi chú                                            |
| :----------------: | :------------------------------------- | :-------------------------------------------------- |
| **5V (VIN)** | ESP32, MQ-2, PZEM-004T, BLK (qua trở) | Dùng nguồn tổ ong / LM2596 / adapter 5V ≥2A     |
|   **3.3V**   | ST7735S, DHT22, DS18B20, DS1302        | Lấy từ chân 3.3V của ESP32                      |
|   **GND**   | Tất cả                               | **Mass chung toàn hệ thống — bắt buộc** |

> [!IMPORTANT]
> Không dùng nguồn USB máy tính khi chạy ổn định trong tủ điện.
> MQ-2 ăn ~150–180mA riêng, cộng với các thiết bị khác cần nguồn **ít nhất 5V / 2A**.

---

---

# 📐 SƠ ĐỒ TỔNG THỂ (ASCII)

```
                    ┌─────────────────────────────┐
                    │       ESP32 DEVKIT V1        │
                    │                             │
   ST7735S ─────────┤ GPIO18 (SCK)                │
   ST7735S ─────────┤ GPIO23 (MOSI)               │
   ST7735S ─────────┤ GPIO17 (RST)                │
   ST7735S ─────────┤ GPIO16 (DC)                 │
   ST7735S ─────────┤ GPIO5  (CS)                 │
                    │                             │
   DHT22   ─────────┤ GPIO4  (DATA + pullup 4.7k) │
                    │                             │
   MQ-2 AO─[R1/R2]─┤ GPIO34 (ADC)                │
   MQ-2 DO ─────────┤ GPIO13 (Digital)            │
                    │                             │
   DS18B20 ─────────┤ GPIO15 (DQ + pullup 4.7k)   │
                    │                             │
   PZEM RX ─────────┤ GPIO21 (Nhận từ PZEM TX)   │
   PZEM TX ─────────┤ GPIO22 (Gửi đến PZEM RX)   │
                    │                             │
   DS1302 CLK ──────┤ GPIO19 (SCLK)               │
   DS1302 DAT ──────┤ GPIO33 (I/O)                │
   DS1302 RST ──────┤ GPIO2  (CE)                 │
                    │                             │
   BTN1    ─────────┤ GPIO25 ── GND               │
   BTN2    ─────────┤ GPIO26 ── GND               │
   BTN3    ─────────┤ GPIO27 ── GND               │
   BTN4    ─────────┤ GPIO14 ── GND               │
                    │                             │
   Còi     ─[1kΩ]──┤ GPIO12 (NPN → Còi → 5V)    │
                    │                             │
   5V ─────────────┤ VIN                         │
   GND ────────────┤ GND (Mass chung)             │
   3.3V ◄──────────┤ 3.3V (ra ngoài cấp module)  │
                    └─────────────────────────────┘
```
