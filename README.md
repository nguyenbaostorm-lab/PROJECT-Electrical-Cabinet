# DỰ ÁN: HỆ THỐNG GIÁM SÁT TỦ ĐIỆN HẠ THẾ THÔNG MINH (ESP32)

**Phiên bản Firmware mới nhất:** `V6.0` (`cabinet_v6_risk_display`)  
**Đơn vị:** Trường Đại học Sư phạm Kỹ thuật – Đại học Đà Nẵng (Khoa Cơ khí – Ngành Công nghệ Kỹ thuật Cơ điện tử)

---

## Cấu trúc thư mục dự án

```text
PROJECT Electrical Cabinet/
├── 01_Firmware_ESP32/                  # Toàn bộ mã nguồn, dự án PlatformIO & công cụ nạp code
│   ├── PlatformIO_Project/             # Dự án PlatformIO chính (src/main.cpp, examples/, platformio.ini)
│   ├── Arduino_IDE_Sketches/           # Các bản .ino độc lập mở trực tiếp bằng Arduino IDE
│   │   ├── cabinet_v6_risk_display/    # ★ Bản mới nhất V6.0 (Risk 0-100%, Lịch sử NVS, Mail Boot, Còi Gas)
│   │   ├── cabinet_v4_ultra_bright/    # Bản V4.0 siêu sáng chống nháy
│   │   └── ESP32_ST7735_DHT22_MQ2/     # Bản thử nghiệm ban đầu
│   ├── Code_Test_Linh_Kien/            # Các sketch test rời từng module (PZEM, TFT, Nút nhấn, Còi...)
│   ├── Tham_Khao_va_Backup/            # Các file sao lưu .bak và ghi chú cấu hình tham khảo cũ
│   ├── nap_code_esp32.bat              # ★ Công cụ nạp nhanh ESP32 qua PlatformIO (chọn [13] cho V6.0)
│   └── tat_cong_com_ao.bat             # Công cụ tắt cổng COM Bluetooth ảo khi lỗi nhận cổng nạp
│
├── 02_Thiet_Ke_3D_va_PCB/              # Toàn bộ file thiết kế cơ khí 3D & mạch PCB
│   ├── SolidWorks_Assembly/            # Bộ lắp ghép SolidWorks hoàn chỉnh (mở `Tu dien.SLDASM`)
│   ├── File_3D_PCB_OBJ/                # File 3D mạch PCB xuất từ EasyEDA (.obj / .mtl)
│   ├── File_In_3D_STL_va_CAD/          # Các file .stl in 3D vỏ hộp & bo mạch mẫu
│   ├── Thu_Vien_3D_Linh_Kien_ZIP/      # Thư viện mô hình 3D gốc của các linh kiện (.zip)
│   └── Video_Mo_Phong_3D/              # Video mô phỏng chuyển động lắp ghép 3D (.mp4)
│
├── 03_Hinh_Anh/                        # Kho hình ảnh thiết kế & thực tế
│   ├── Anh_3D_Thiet_Ke/                # Ảnh 3D hộp, PCB mặt trên/dưới và sơ đồ khối chức năng
│   └── Anh_San_Pham_Thuc_Te/           # Ảnh hộp in 3D và bo mạch đồng thực tế sau gia công
│
├── 04_Tai_Lieu_va_Bao_Cao/             # Tài liệu hướng dẫn, báo cáo đồ án & chứng từ
│   ├── HUONG_DAN_SU_DUNG_MAY_GIAM_SAT_TU_DIEN_ESP32.docx   # ★ TÀI LIỆU HƯỚNG DẪN SỬ DỤNG MÁY (BẢN V6.0)
│   ├── TONG_HOP_VIDEO_HUONG_DAN_TEST_VA_THUAT_TOAN_ESP32.docx # ★ Thư viện 34 video YouTube (EN) test & thuật toán
│   ├── Bao_Cao_Do_An/                  # Các bản báo cáo đồ án Vi điều khiển (.docx)
│   ├── Bao_Gia_va_Quyet_Toan/          # Bảng dự toán – quyết toán chi phí & thư mục Minh_Chung_Hoa_Don/
│   └── So_Do_Chan_va_Ky_Thuat/         # Tài liệu sơ đồ chân ESP32 tham khảo (SO_DO_CHAN_ESP32.md)
│
└── README.md                           # File giới thiệu & bản đồ thư mục này
```

---

## Truy cập nhanh

- **Hướng dẫn sử dụng & vận hành máy:** Mở [`04_Tai_Lieu_va_Bao_Cao/HUONG_DAN_SU_DUNG_MAY_GIAM_SAT_TU_DIEN_ESP32.docx`](04_Tai_Lieu_va_Bao_Cao/HUONG_DAN_SU_DUNG_MAY_GIAM_SAT_TU_DIEN_ESP32.docx)
- **Tổng hợp 34 video YouTube test & thuật toán (EN):** Mở [`04_Tai_Lieu_va_Bao_Cao/TONG_HOP_VIDEO_HUONG_DAN_TEST_VA_THUAT_TOAN_ESP32.docx`](04_Tai_Lieu_va_Bao_Cao/TONG_HOP_VIDEO_HUONG_DAN_TEST_VA_THUAT_TOAN_ESP32.docx)
- **Nạp lại Firmware mới nhất (V6.0):** Chạy [`01_Firmware_ESP32/nap_code_esp32.bat`](01_Firmware_ESP32/nap_code_esp32.bat) và chọn mục **`[13]`**
- **Web cấu hình trên điện thoại (AP Setup):**
  - Wi-Fi: **`Electrical_Cabinet_Setup`**
  - Mật khẩu: **`12345678`**
  - Địa chỉ Web: **`http://192.168.4.1`**
