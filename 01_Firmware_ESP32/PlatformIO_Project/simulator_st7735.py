"""
=============================================================================
  ST7735S 1.8" RGB TFT VIRTUAL LCD & INTERACTIVE HARDWARE SIMULATOR PRO
  Dành cho dự án: TỦ ĐIỆN THÔNG MINH (Smart Electrical Cabinet Monitor)
  ĐỒNG BỘ 1:1 CHÍNH XÁC VỚI MÀN HÌNH VẬT LÝ ST7735S (160x128)
=============================================================================
  4 Nút nhấn (Luôn phát tiếng bíp phản hồi mỗi lần nhấn):
    - BTN 1: MENU   (GPIO 14) -> Chuyển 4 trang (1/4 -> 4/4)
    - BTN 2: - / v  (GPIO 27) -> Di chuyển XUỐNG / Giảm giá trị
    - BTN 3: + / ^  (GPIO 25) -> Di chuyển LÊN  / Tăng giá trị
    - BTN 4: SELECT (GPIO 26) -> Chọn/Sửa/Lưu | MUTE nhanh | Reset MAX
=============================================================================
"""

import threading
import tkinter as tk
from tkinter import ttk, messagebox
import serial
import serial.tools.list_ports

try:
    import winsound
    HAS_WINSOUND = True
except ImportError:
    HAS_WINSOUND = False

TFT_W = 160
TFT_H = 128
SCALE = 3.8
CANVAS_W = int(TFT_W * SCALE)
CANVAS_H = int(TFT_H * SCALE)


class CabinetSimulatorApp:
    def __init__(self, root):
        self.root = root
        self.root.title("Màn Hình Giả Lập ST7735S 1.8\" RGB TFT (160x128) - Đồng Bộ 1:1 ESP32 PRO")
        self.root.geometry("1060x730")
        self.root.configure(bg="#1A1B22")

        self.ser = None
        self.is_connected = False
        self.rx_thread = None
        self.sound_enabled = True

        # Trạng thái đồng bộ 100% với ESP32
        self.temp_cabinet = 29.5
        self.hum_cabinet = 62.0
        self.temp_cable = 33.4
        self.mq2_adc = 410
        self.mq2_alert = False

        self.thresh_cable = 50.0
        self.thresh_cabinet = 60.0
        self.thresh_gas = 2200
        self.thresh_hum = 80.0
        self.buzzer_muted = False
        self.fan_active = False

        self.current_page = 0    # 0..3
        self.setting_cursor = 0  # 0..4
        self.is_editing = False
        self.test_cursor = 0     # 0..3

        self.max_temp_cabinet = 29.5
        self.max_temp_cable = 33.4
        self.max_gas_adc = 410
        self.alarm_count = 0
        self.uptime_sec = 0

        # Điện năng AC PZEM-004T
        self.pzem_v = -1.0
        self.pzem_i = -1.0
        self.pzem_p = -1.0
        self.pzem_e = -1.0
        self.pzem_hz = -1.0
        self.pzem_pf = -1.0

        self.btn_active = [False, False, False, False]

        self.build_ui()
        self.refresh_ports()
        self.start_render_loop()

    def build_ui(self):
        top_bar = tk.Frame(self.root, bg="#262835", pady=8, padx=12)
        top_bar.pack(fill=tk.X, side=tk.TOP)

        tk.Label(top_bar, text="Cổng COM:", font=("Segoe UI", 10, "bold"), fg="#E0E0E0", bg="#262835").pack(side=tk.LEFT, padx=(0, 5))
        self.cb_ports = ttk.Combobox(top_bar, width=12, state="readonly")
        self.cb_ports.pack(side=tk.LEFT, padx=5)

        tk.Button(top_bar, text="🔄 Quét", command=self.refresh_ports, bg="#3A3D52", fg="white", relief=tk.FLAT, padx=6).pack(side=tk.LEFT, padx=5)

        tk.Label(top_bar, text="Baud:", font=("Segoe UI", 10), fg="#E0E0E0", bg="#262835").pack(side=tk.LEFT, padx=(12, 5))
        self.cb_baud = ttk.Combobox(top_bar, width=9, values=["115200", "9600"], state="readonly")
        self.cb_baud.set("115200")
        self.cb_baud.pack(side=tk.LEFT, padx=5)

        self.btn_connect = tk.Button(top_bar, text="🔌 KẾT NỐI ESP32", command=self.toggle_connection, bg="#00C853", fg="white", font=("Segoe UI", 10, "bold"), padx=12, relief=tk.FLAT)
        self.btn_connect.pack(side=tk.LEFT, padx=15)

        self.btn_sound = tk.Button(top_bar, text="🔔 Âm phím/còi: BẬT", command=self.toggle_sound, bg="#00838F", fg="white", font=("Segoe UI", 9), padx=8, relief=tk.FLAT)
        self.btn_sound.pack(side=tk.LEFT, padx=5)

        tk.Button(top_bar, text="📧 Test Gửi Mail", command=self.send_test_mail_cmd, bg="#E65100", fg="white", font=("Segoe UI", 9, "bold"), padx=8, relief=tk.FLAT).pack(side=tk.LEFT, padx=5)

        tk.Label(top_bar, text="● ĐỒNG BỘ 1:1 VỚI MÀN HÌNH THẬT", font=("Segoe UI", 9, "bold"), fg="#00E5FF", bg="#262835").pack(side=tk.RIGHT, padx=10)

        main_body = tk.Frame(self.root, bg="#1A1B22", padx=12, pady=10)
        main_body.pack(fill=tk.BOTH, expand=True)

        left_frame = tk.Frame(main_body, bg="#101116", padx=15, pady=15, relief=tk.RIDGE, bd=3)
        left_frame.pack(side=tk.LEFT, fill=tk.BOTH, expand=True, padx=(0, 10))

        board_hdr = tk.Frame(left_frame, bg="#C62828", pady=4)
        board_hdr.pack(fill=tk.X, side=tk.TOP)
        tk.Label(board_hdr, text="★ ST7735S 1.8\" RGB TFT LCD (160x128) - SMART CABINET PRO ★", font=("Consolas", 10, "bold"), fg="white", bg="#C62828").pack()

        self.canvas = tk.Canvas(left_frame, width=CANVAS_W, height=CANVAS_H, bg="black", highlightthickness=2, highlightbackground="#37394A")
        self.canvas.pack(pady=10)

        right_frame = tk.Frame(main_body, bg="#262835", width=360, padx=15, pady=15, relief=tk.RIDGE, bd=2)
        right_frame.pack(side=tk.RIGHT, fill=tk.Y)
        right_frame.pack_propagate(False)

        tk.Label(right_frame, text="BẢNG ĐIỀU KHIỂN & 4 NÚT NHẤN", font=("Segoe UI", 12, "bold"), fg="#00E5FF", bg="#262835").pack(anchor="w", pady=(0, 4))
        tk.Label(right_frame, text="Mỗi lần bấm đều phát tiếng bíp phản hồi!\nNút +/- vừa Lên/Xuống vừa Tăng/Giảm.", font=("Segoe UI", 8), fg="#90A4AE", bg="#262835", justify=tk.LEFT).pack(anchor="w", pady=(0, 12))

        btn_grid = tk.Frame(right_frame, bg="#262835")
        btn_grid.pack(fill=tk.X, pady=4)

        self.btn1_ui = tk.Button(btn_grid, text="NÚT 1: [ MENU ]\n(GPIO 14)\nĐổi 4 trang", command=lambda: self.send_btn_cmd(1), bg="#3F51B5", fg="white", font=("Segoe UI", 9, "bold"), height=3, relief=tk.RAISED)
        self.btn1_ui.grid(row=0, column=0, padx=4, pady=4, sticky="nsew")

        self.btn2_ui = tk.Button(btn_grid, text="NÚT 2: [ - / ▼ ]\n(GPIO 27)\nXuống / Giảm", command=lambda: self.send_btn_cmd(2), bg="#455A64", fg="white", font=("Segoe UI", 9, "bold"), height=3, relief=tk.RAISED)
        self.btn2_ui.grid(row=0, column=1, padx=4, pady=4, sticky="nsew")

        self.btn3_ui = tk.Button(btn_grid, text="NÚT 3: [ + / ▲ ]\n(GPIO 25)\nLên / Tăng", command=lambda: self.send_btn_cmd(3), bg="#455A64", fg="white", font=("Segoe UI", 9, "bold"), height=3, relief=tk.RAISED)
        self.btn3_ui.grid(row=1, column=0, padx=4, pady=4, sticky="nsew")

        self.btn4_ui = tk.Button(btn_grid, text="NÚT 4: [ SELECT ]\n(GPIO 26)\nChọn/Sửa/Mute", command=lambda: self.send_btn_cmd(4), bg="#00897B", fg="white", font=("Segoe UI", 9, "bold"), height=3, relief=tk.RAISED)
        self.btn4_ui.grid(row=1, column=1, padx=4, pady=4, sticky="nsew")

        btn_grid.columnconfigure(0, weight=1)
        btn_grid.columnconfigure(1, weight=1)

        tk.Label(right_frame, text="TRẠNG THÁI TỦ ĐIỆN:", font=("Segoe UI", 10, "bold"), fg="#FFD54F", bg="#262835").pack(anchor="w", pady=(14, 6))
        coi_box = tk.Frame(right_frame, bg="#262835")
        coi_box.pack(fill=tk.X)

        self.led_coi1 = tk.Label(coi_box, text="CÒI: BẬT", bg="#37474F", fg="white", font=("Segoe UI", 9, "bold"), width=10, pady=6)
        self.led_coi1.pack(side=tk.LEFT, padx=3, expand=True)

        self.led_fan = tk.Label(coi_box, text="QUẠT: TẮT", bg="#37474F", fg="white", font=("Segoe UI", 9, "bold"), width=10, pady=6)
        self.led_fan.pack(side=tk.LEFT, padx=3, expand=True)

        self.led_alarm = tk.Label(coi_box, text="AN TOÀN", bg="#2E7D32", fg="white", font=("Segoe UI", 9, "bold"), width=10, pady=6)
        self.led_alarm.pack(side=tk.RIGHT, padx=3, expand=True)

        tk.Label(right_frame, text="TEST GIẢ LẬP NHIỆT ĐỘ & KHÍ GAS:", font=("Segoe UI", 10, "bold"), fg="#FF8A65", bg="#262835").pack(anchor="w", pady=(16, 4))

        tk.Label(right_frame, text="Nhiệt độ dây dẫn (°C):", font=("Segoe UI", 8), fg="#CFD8DC", bg="#262835").pack(anchor="w")
        self.scale_cable = tk.Scale(right_frame, from_=25, to=85, orient=tk.HORIZONTAL, bg="#262835", fg="white", highlightthickness=0, command=self.on_cable_slider)
        self.scale_cable.set(33)
        self.scale_cable.pack(fill=tk.X)

        tk.Label(right_frame, text="Nồng độ Gas MQ-2 (ADC):", font=("Segoe UI", 8), fg="#CFD8DC", bg="#262835").pack(anchor="w", pady=(4, 0))
        self.scale_gas = tk.Scale(right_frame, from_=200, to=3000, orient=tk.HORIZONTAL, bg="#262835", fg="white", highlightthickness=0, command=self.on_gas_slider)
        self.scale_gas.set(410)
        self.scale_gas.pack(fill=tk.X)

        bot_frame = tk.Frame(self.root, bg="#121318", height=130)
        bot_frame.pack(fill=tk.X, side=tk.BOTTOM, padx=12, pady=(0, 10))
        bot_frame.pack_propagate(False)

        bot_hdr = tk.Frame(bot_frame, bg="#21222C", pady=2, padx=8)
        bot_hdr.pack(fill=tk.X)
        tk.Label(bot_hdr, text="SERIAL TELEMETRY LOG", font=("Consolas", 9, "bold"), fg="#80D8FF", bg="#21222C").pack(side=tk.LEFT)
        tk.Button(bot_hdr, text="Xóa Log", command=self.clear_log, bg="#37474F", fg="white", font=("Segoe UI", 8), relief=tk.FLAT, padx=6).pack(side=tk.RIGHT)

        self.txt_log = tk.Text(bot_frame, bg="#0A0B0E", fg="#00E676", font=("Consolas", 9), relief=tk.FLAT, wrap=tk.CHAR)
        self.txt_log.pack(fill=tk.BOTH, expand=True)

    # =========================================================================
    # VẼ MÀN HÌNH ĐỒNG BỘ 1:1 VỚI MAIN.CPP (160 x 128)
    # =========================================================================
    def sx(self, val): return int(val * SCALE)
    def sy(self, val): return int(val * SCALE)

    def start_render_loop(self):
        self.render_screen()
        self.root.after(30, self.start_render_loop)

    def render_screen(self):
        self.canvas.delete("all")
        if self.current_page == 0:
            self.draw_dashboard()
        elif self.current_page == 1:
            self.draw_power()
        elif self.current_page == 2:
            self.draw_settings()
        elif self.current_page == 3:
            self.draw_stats()
        else:
            self.draw_test_control()

        self.draw_bottom_bar()

        cab_hot = (self.temp_cabinet is not None and self.temp_cabinet > self.thresh_cabinet)
        hum_high = (self.hum_cabinet is not None and self.hum_cabinet > self.thresh_hum)
        cable_hot = (self.temp_cable is not None and self.temp_cable > self.thresh_cable)
        in_alarm = cab_hot or hum_high or cable_hot or self.mq2_alert or (self.mq2_adc > self.thresh_gas)

        self.led_coi1.config(text="CÒI: MUTE" if self.buzzer_muted else "CÒI: BẬT", bg="#EF6C00" if self.buzzer_muted else "#37474F")
        self.led_fan.config(text="QUẠT: BẬT" if self.fan_active else "QUẠT: TẮT", bg="#0277BD" if self.fan_active else "#37474F")
        self.led_alarm.config(text="CẢNH BÁO!" if in_alarm else "AN TOÀN", bg="#D32F2F" if in_alarm else "#2E7D32")

    def draw_progress_bar(self, x, y, w, h, val, min_v, max_v, col):
        self.canvas.create_rectangle(self.sx(x), self.sy(y), self.sx(x + w), self.sy(y + h), fill="#182030", outline="#425068")
        ratio = max(0.0, min(1.0, (val - min_v) / (max_v - min_v)))
        fill_w = int(ratio * (w - 2))
        if fill_w > 0:
            self.canvas.create_rectangle(self.sx(x + 1), self.sy(y + 1), self.sx(x + 1 + fill_w), self.sy(y + h - 1), fill=col, outline="")

    def draw_dashboard(self):
        self.canvas.create_rectangle(0, 0, CANVAS_W, self.sy(15), fill="#003060", outline="")
        self.canvas.create_line(0, self.sy(15), CANVAS_W, self.sy(15), fill="#00E5FF", width=2)

        self.draw_lightning_icon(self.sx(4), self.sy(2), "#FFEA00")
        f_hdr = ("Consolas", int(8 * SCALE * 0.40), "bold")
        self.canvas.create_text(self.sx(15), self.sy(7), text="TU DIEN 1/5", fill="white", font=f_hdr, anchor="w")

        f_lbl = ("Consolas", int(8 * SCALE * 0.34))
        f_val = ("Consolas", int(8 * SCALE * 0.39), "bold")

        if self.buzzer_muted:
            self.canvas.create_text(self.sx(89), self.sy(7), text="MUTE", fill="#FF9800", font=f_lbl, anchor="w")
        elif self.fan_active:
            self.canvas.create_text(self.sx(89), self.sy(7), text="FAN ", fill="#00E5FF", font=f_lbl, anchor="w")
        else:
            self.canvas.create_text(self.sx(89), self.sy(7), text="READY", fill="#00E676", font=f_lbl, anchor="w")

        cab_hot = (self.temp_cabinet is not None and self.temp_cabinet > self.thresh_cabinet)
        hum_high = (self.hum_cabinet is not None and self.hum_cabinet > self.thresh_hum)
        cable_hot = (self.temp_cable is not None and self.temp_cable > self.thresh_cable)
        has_alarm = cab_hot or hum_high or cable_hot or self.mq2_alert or (self.mq2_adc > self.thresh_gas)
        self.canvas.create_oval(self.sx(147), self.sy(4), self.sx(153), self.sy(10), fill="#FF1744" if has_alarm else "#00E676", outline="")

        # Card 1 (Y=17..45): Cảm biến Môi trường & An toàn (2x2)
        self.canvas.create_rectangle(self.sx(2), self.sy(17), self.sx(158), self.sy(45), fill="#08101E", outline="#2A5488", width=1)
        self.draw_thermometer_icon(self.sx(4), self.sy(18), "#00E5FF")
        self.canvas.create_text(self.sx(13), self.sy(23), text="TU:", fill="#9CF3FF", font=f_lbl, anchor="w")
        t_str = f"{self.temp_cabinet:.1f}C" if self.temp_cabinet is not None else "ERR"
        t_col = "#FF1744" if (cab_hot or self.temp_cabinet is None) else "#00E676"
        self.canvas.create_text(self.sx(32), self.sy(23), text=t_str, fill=t_col, font=f_val, anchor="w")

        self.draw_droplet_icon(self.sx(84), self.sy(19), "#29B6F6")
        self.canvas.create_text(self.sx(93), self.sy(23), text="AM:", fill="#9CF3FF", font=f_lbl, anchor="w")
        h_str = f"{self.hum_cabinet:.0f}%" if self.hum_cabinet is not None else "ERR"
        h_col = "#FF9800" if hum_high else ("#00E5FF" if self.hum_cabinet is not None else "#FF1744")
        self.canvas.create_text(self.sx(112), self.sy(23), text=h_str, fill=h_col, font=f_val, anchor="w")

        self.draw_cable_icon(self.sx(4), self.sy(33), "#FF9800")
        self.canvas.create_text(self.sx(13), self.sy(36), text="DAY:", fill="#FFA726", font=f_lbl, anchor="w")
        c_str = f"{self.temp_cable:.1f}C" if self.temp_cable is not None else "ERR"
        c_col = "#FF1744" if (cable_hot or self.temp_cable is None) else "#FFEA00"
        self.canvas.create_text(self.sx(37), self.sy(36), text=c_str, fill=c_col, font=f_val, anchor="w")

        self.draw_gas_icon(self.sx(84), self.sy(32), "#FFD54F")
        self.canvas.create_text(self.sx(93), self.sy(36), text="GAS:", fill="#FFE082", font=f_lbl, anchor="w")
        gas_alarm = self.mq2_alert or (self.mq2_adc > self.thresh_gas)
        g_col = "#FF1744" if gas_alarm else "#00E676"
        g_str = "GAS!" if gas_alarm else f"{self.mq2_adc}"
        self.canvas.create_text(self.sx(117), self.sy(36), text=g_str, fill=g_col, font=f_val, anchor="w")

        # Card 2 (Y=48..99): Điện năng AC PZEM-004T 100A ngay trên Dashboard chính
        self.canvas.create_rectangle(self.sx(2), self.sy(48), self.sx(158), self.sy(99), fill="#08101E", outline="#00E5FF", width=1)
        self.canvas.create_text(self.sx(6), self.sy(54), text="PZEM-004T AC 100A", fill="#00E5FF", font=f_lbl, anchor="w")

        if self.pzem_v is None or self.pzem_v < 0:
            self.canvas.create_text(self.sx(8), self.sy(70), text="CHUA CO AC 220V", fill="#FF1744", font=f_val, anchor="w")
            self.canvas.create_text(self.sx(8), self.sy(83), text="HOAC LOI DAY RX/TX", fill="#FF1744", font=f_val, anchor="w")
        else:
            self.canvas.create_text(self.sx(6),  self.sy(66), text=f"U:{self.pzem_v:.1f}V",   fill="#FFEA00", font=f_val, anchor="w")
            self.canvas.create_text(self.sx(84), self.sy(66), text=f"I:{self.pzem_i:.2f}A",   fill="#00E5FF", font=f_val, anchor="w")
            self.canvas.create_text(self.sx(6),  self.sy(78), text=f"P:{self.pzem_p:.1f}W",   fill="#00E676", font=f_val, anchor="w")
            self.canvas.create_text(self.sx(84), self.sy(78), text=f"PF:{self.pzem_pf:.2f}",  fill="white",   font=f_val, anchor="w")
            self.canvas.create_text(self.sx(6),  self.sy(90), text=f"E:{self.pzem_e:.2f}kWh", fill="#FF9800", font=f_val, anchor="w")
            self.canvas.create_text(self.sx(84), self.sy(90), text=f"{self.pzem_hz:.1f}Hz",   fill="#9CF3FF", font=f_lbl, anchor="w")

    def draw_power(self):
        self.canvas.create_rectangle(0, 0, CANVAS_W, self.sy(15), fill="#005070", outline="")
        self.canvas.create_line(0, self.sy(15), CANVAS_W, self.sy(15), fill="#FFEA00", width=2)
        self.draw_lightning_icon(self.sx(4), self.sy(2), "#FFEA00")
        f_hdr = ("Consolas", int(8 * SCALE * 0.40), "bold")
        self.canvas.create_text(self.sx(15), self.sy(7), text="DIEN AC PZEM 2/5", fill="white", font=f_hdr, anchor="w")

        ok = (self.pzem_v is not None and self.pzem_v >= 0)
        self.canvas.create_oval(self.sx(147), self.sy(4), self.sx(153), self.sy(10), fill="#00E676" if ok else "#FF1744", outline="")

        self.canvas.create_rectangle(self.sx(2), self.sy(18), self.sx(158), self.sy(56), fill="#08101E", outline="#2A5488", width=1)
        self.canvas.create_rectangle(self.sx(2), self.sy(59), self.sx(158), self.sy(99), fill="#08101E", outline="#2A5488", width=1)

        f_lbl = ("Consolas", int(8 * SCALE * 0.34))
        f_val = ("Consolas", int(8 * SCALE * 0.37), "bold")

        self.canvas.create_text(self.sx(8), self.sy(26), text="AP (U) :", fill="#9CF3FF", font=f_lbl, anchor="w")
        self.canvas.create_text(self.sx(8), self.sy(38), text="DONG(I):", fill="#9CF3FF", font=f_lbl, anchor="w")
        self.canvas.create_text(self.sx(8), self.sy(49), text="TAN SO :", fill="#9CF3FF", font=f_lbl, anchor="w")
        self.canvas.create_text(self.sx(8), self.sy(67), text="CONG SUAT:", fill="#9CF3FF", font=f_lbl, anchor="w")
        self.canvas.create_text(self.sx(8), self.sy(79), text="DIEN NANG:", fill="#9CF3FF", font=f_lbl, anchor="w")
        self.canvas.create_text(self.sx(8), self.sy(91), text="HE SO PF :", fill="#9CF3FF", font=f_lbl, anchor="w")

        if not ok:
            self.canvas.create_text(self.sx(68), self.sy(32), text="CHUA CO AC", fill="#FF1744", font=f_val, anchor="w")
            self.canvas.create_text(self.sx(68), self.sy(44), text="HOAC LOI DAY", fill="#FF1744", font=f_val, anchor="w")
            self.canvas.create_text(self.sx(72), self.sy(78), text="NO SIGNAL", fill="#FF1744", font=f_val, anchor="w")
        else:
            self.canvas.create_text(self.sx(68), self.sy(26), text=f"{self.pzem_v:.1f} V", fill="#FFEA00", font=f_val, anchor="w")
            self.canvas.create_text(self.sx(68), self.sy(38), text=f"{self.pzem_i:.3f} A", fill="#00E5FF", font=f_val, anchor="w")
            self.canvas.create_text(self.sx(68), self.sy(49), text=f"{self.pzem_hz:.1f} Hz", fill="white", font=f_val, anchor="w")
            self.canvas.create_text(self.sx(72), self.sy(67), text=f"{self.pzem_p:.1f} W", fill="#00E676", font=f_val, anchor="w")
            self.canvas.create_text(self.sx(72), self.sy(79), text=f"{self.pzem_e:.3f} kWh", fill="#FF9800", font=f_val, anchor="w")
            self.canvas.create_text(self.sx(72), self.sy(91), text=f"{self.pzem_pf:.2f}", fill="#00E5FF", font=f_val, anchor="w")

    def draw_settings(self):
        self.canvas.create_rectangle(0, 0, CANVAS_W, self.sy(15), fill="#880000", outline="")
        self.canvas.create_line(0, self.sy(15), CANVAS_W, self.sy(15), fill="#FFEA00", width=2)
        f_hdr = ("Consolas", int(8 * SCALE * 0.40), "bold")
        hdr_txt = "SUA GIA TRI (3/5)" if self.is_editing else "CAI DAT 3/5 [+/-]"
        self.canvas.create_text(self.sx(6), self.sy(7), text=hdr_txt, fill="white", font=f_hdr, anchor="w")

        f_row = ("Consolas", int(8 * SCALE * 0.35), "bold")
        items = [
            ("NHIET DAY :", f"{self.thresh_cable:.1f} C"),
            ("NHIET TU  :", f"{self.thresh_cabinet:.1f} C"),
            ("NGUONG GAS:", f"{self.thresh_gas}"),
            ("DO AM MAX :", f"{self.thresh_hum:.0f} %"),
            ("CHE DO COI:", "IM LANG" if self.buzzer_muted else "BAT"),
        ]
        start_idx = 1 if self.setting_cursor >= 4 else 0
        for i in range(4):
            idx = start_idx + i
            y = 20 + i * 20
            lbl, val = items[idx]
            sel = (idx == self.setting_cursor)
            if sel:
                bd = "#FF1744" if self.is_editing else "#FFEA00"
                self.canvas.create_rectangle(self.sx(3), self.sy(y - 2), self.sx(157), self.sy(y + 15), fill="#182238", outline=bd, width=2)
            prefix = "> " if sel else "  "
            self.canvas.create_text(self.sx(8), self.sy(y + 6), text=prefix + lbl, fill="white" if sel else "#9CF3FF", font=f_row, anchor="w")
            val_txt = f"[{val}]" if (sel and self.is_editing) else val
            val_col = ("#FFEA00" if self.is_editing else "#00E5FF") if sel else "white"
            self.canvas.create_text(self.sx(98), self.sy(y + 6), text=val_txt, fill=val_col, font=f_row, anchor="w")

    def draw_stats(self):
        self.canvas.create_rectangle(0, 0, CANVAS_W, self.sy(15), fill="#004D00", outline="")
        self.canvas.create_line(0, self.sy(15), CANVAS_W, self.sy(15), fill="#00E676", width=2)
        f_hdr = ("Consolas", int(8 * SCALE * 0.40), "bold")
        self.canvas.create_text(self.sx(6), self.sy(7), text="THONG KE DINH 4/5", fill="white", font=f_hdr, anchor="w")

        self.canvas.create_rectangle(self.sx(3), self.sy(19), self.sx(157), self.sy(99), fill="#08101E", outline="#2A5488", width=1)

        f_lbl = ("Consolas", int(8 * SCALE * 0.35))
        f_val = ("Consolas", int(8 * SCALE * 0.37), "bold")

        self.canvas.create_text(self.sx(10), self.sy(27), text="MAX T.TU  :", fill="#9CF3FF", font=f_lbl, anchor="w")
        self.canvas.create_text(self.sx(10), self.sy(41), text="MAX T.DAY :", fill="#9CF3FF", font=f_lbl, anchor="w")
        self.canvas.create_text(self.sx(10), self.sy(55), text="MAX GAS   :", fill="#9CF3FF", font=f_lbl, anchor="w")
        self.canvas.create_text(self.sx(10), self.sy(69), text="SO BAO DONG:", fill="#9CF3FF", font=f_lbl, anchor="w")
        self.canvas.create_text(self.sx(10), self.sy(83), text="THOI GIAN :", fill="#9CF3FF", font=f_lbl, anchor="w")

        self.canvas.create_text(self.sx(92), self.sy(27), text=f"{self.max_temp_cabinet:.1f} C", fill="#00E5FF", font=f_val, anchor="w")
        self.canvas.create_text(self.sx(92), self.sy(41), text=f"{self.max_temp_cable:.2f} C", fill="#FFEA00", font=f_val, anchor="w")
        self.canvas.create_text(self.sx(92), self.sy(55), text=f"{self.max_gas_adc}", fill="#FF9800", font=f_val, anchor="w")
        self.canvas.create_text(self.sx(92), self.sy(69), text=f"{self.alarm_count} lan", fill="#FF1744" if self.alarm_count > 0 else "#00E676", font=f_val, anchor="w")
        self.canvas.create_text(self.sx(92), self.sy(83), text=f"{self.uptime_sec // 60:02d}:{self.uptime_sec % 60:02d}", fill="white", font=f_val, anchor="w")

    def draw_test_control(self):
        self.canvas.create_rectangle(0, 0, CANVAS_W, self.sy(15), fill="#4A0080", outline="")
        self.canvas.create_line(0, self.sy(15), CANVAS_W, self.sy(15), fill="#FF00FF", width=2)
        f_hdr = ("Consolas", int(8 * SCALE * 0.40), "bold")
        self.canvas.create_text(self.sx(6), self.sy(7), text="TEST & DIEU KHIEN 5/5", fill="white", font=f_hdr, anchor="w")

        f_row = ("Consolas", int(8 * SCALE * 0.35), "bold")
        items = [
            "TEST COI (CHUONG)",
            "QUAT TU : DANG BAT" if self.fan_active else "QUAT TU : DANG TAT",
            "RESET kWh PZEM-004T",
            "TEST GUI CANH BAO MAIL",
            "KHOI PHUC MAC DINH"
        ]
        start_idx = 1 if self.test_cursor >= 4 else 0
        for i in range(4):
            idx = start_idx + i
            txt = items[idx]
            y = 20 + i * 20
            sel = (idx == self.test_cursor)
            if sel:
                self.canvas.create_rectangle(self.sx(3), self.sy(y - 2), self.sx(157), self.sy(y + 15), fill="#200030", outline="#FF00FF", width=2)
            self.canvas.create_text(self.sx(8), self.sy(y + 6), text=("> " if sel else "  ") + txt, fill="#FFEA00" if sel else "#9CF3FF", font=f_row, anchor="w")

    def draw_bottom_bar(self):
        y_bar = self.sy(102)
        h_bar = self.sy(24)

        self.canvas.create_rectangle(0, y_bar, CANVAS_W, CANVAS_H, fill="#121622", outline="")
        self.canvas.create_line(0, y_bar, CANVAS_W, y_bar, fill="#2A5488", width=1)

        labels = ["MENU", " - v", " + ^", "SEL "]
        coords = [self.sx(3), self.sx(42), self.sx(81), self.sx(120)]
        widths = [self.sx(36), self.sx(36), self.sx(36), self.sx(37)]
        f_btn = ("Consolas", int(8 * SCALE * 0.38), "bold")

        for i in range(4):
            x = coords[i]
            w_btn = widths[i]
            active = self.btn_active[i]
            box_bg = "#FFEA00" if active else "#242B3D"
            txt_col = "black" if active else "white"
            bd_col = "white" if active else "#4A6988"

            self.canvas.create_rectangle(x, y_bar + 2, x + w_btn, y_bar + h_bar - 2, fill=box_bg, outline=bd_col)
            self.canvas.create_text(x + w_btn // 2, y_bar + h_bar // 2, text=labels[i], fill=txt_col, font=f_btn)

    # --- ICONS ---
    def draw_thermometer_icon(self, x, y, col):
        self.canvas.create_rectangle(x + 2, y, x + 5, y + 8, outline=col, fill="")
        self.canvas.create_oval(x, y + 6, x + 7, y + 13, fill=col, outline="")

    def draw_droplet_icon(self, x, y, col):
        self.canvas.create_polygon([x + 3, y, x, y + 6, x + 7, y + 6], fill=col, outline="")
        self.canvas.create_oval(x, y + 4, x + 7, y + 11, fill=col, outline="")

    def draw_cable_icon(self, x, y, col):
        self.canvas.create_rectangle(x, y + 2, x + 8, y + 8, fill=col, outline="")
        self.canvas.create_line(x, y + 5, x + 8, y + 5, fill="#D50000", width=2)

    def draw_gas_icon(self, x, y, col):
        self.canvas.create_oval(x + 1, y + 5, x + 4, y + 8, fill=col, outline="")
        self.canvas.create_oval(x + 5, y + 5, x + 8, y + 8, fill=col, outline="")
        self.canvas.create_polygon([x + 4, y, x + 1, y + 7, x + 8, y + 7], fill=col, outline="")

    def draw_lightning_icon(self, x, y, col):
        pts = [x + 4, y, x + 1, y + 6, x + 5, y + 6, x + 2, y + 12, x + 7, y + 5, x + 3, y + 5]
        self.canvas.create_polygon(pts, fill=col, outline="")

    # =========================================================================
    # XỬ LÝ NÚT BẤM & ÂM THANH PHẢN HỒI PHÍM
    # =========================================================================
    def send_btn_cmd(self, btn_idx):
        self.btn_active[btn_idx - 1] = True
        self.root.after(200, lambda: self.reset_btn_active(btn_idx - 1))

        # LUÔN kêu bíp phản hồi mỗi lần nhấn nút trên PC!
        self.play_key_beep(btn_idx)

        if btn_idx == 1:
            self.is_editing = False
            self.current_page = (self.current_page + 1) % 5
        elif btn_idx == 2:
            if self.current_page == 2:
                if not self.is_editing:
                    self.setting_cursor = (self.setting_cursor + 1) % 5
                else:
                    if self.setting_cursor == 0: self.thresh_cable = max(35.0, self.thresh_cable - 2.0)
                    elif self.setting_cursor == 1: self.thresh_cabinet = max(30.0, self.thresh_cabinet - 2.0)
                    elif self.setting_cursor == 2: self.thresh_gas = max(800, self.thresh_gas - 100)
                    elif self.setting_cursor == 3: self.thresh_hum = max(50.0, self.thresh_hum - 5.0)
                    elif self.setting_cursor == 4: self.buzzer_muted = not self.buzzer_muted
            elif self.current_page == 4:
                self.test_cursor = (self.test_cursor + 1) % 5
            elif self.current_page == 0:
                self.current_page = 1
            elif self.current_page == 1:
                self.current_page = 0
        elif btn_idx == 3:
            if self.current_page == 2:
                if not self.is_editing:
                    self.setting_cursor = 4 if self.setting_cursor == 0 else self.setting_cursor - 1
                else:
                    if self.setting_cursor == 0: self.thresh_cable = min(90.0, self.thresh_cable + 2.0)
                    elif self.setting_cursor == 1: self.thresh_cabinet = min(70.0, self.thresh_cabinet + 2.0)
                    elif self.setting_cursor == 2: self.thresh_gas = min(3500, self.thresh_gas + 100)
                    elif self.setting_cursor == 3: self.thresh_hum = min(95.0, self.thresh_hum + 5.0)
                    elif self.setting_cursor == 4: self.buzzer_muted = not self.buzzer_muted
            elif self.current_page == 4:
                self.test_cursor = 4 if self.test_cursor == 0 else self.test_cursor - 1
            elif self.current_page == 0:
                self.current_page = 2
            elif self.current_page == 1:
                self.current_page = 2
        elif btn_idx == 4:
            if self.current_page == 0:
                self.buzzer_muted = not self.buzzer_muted
            elif self.current_page == 2:
                if self.setting_cursor == 4:
                    self.buzzer_muted = not self.buzzer_muted
                    self.is_editing = False
                else:
                    self.is_editing = not self.is_editing
            elif self.current_page == 3:
                self.max_temp_cabinet = 0.0
                self.max_temp_cable = 0.0
                self.max_gas_adc = 0
                self.alarm_count = 0
            elif self.current_page == 4:
                if self.test_cursor == 0:
                    self.play_beep(2200, 150)
                elif self.test_cursor == 1:
                    self.fan_active = not self.fan_active
                elif self.test_cursor == 3:
                    self.log("[INFO] Dang yeu cau ESP32 gui Email test...\n")
                elif self.test_cursor == 4:
                    self.thresh_cable = 50.0
                    self.thresh_cabinet = 60.0
                    self.thresh_gas = 2200
                    self.thresh_hum = 80.0
                    self.buzzer_muted = False

        if self.is_connected and self.ser and self.ser.is_open:
            try:
                cmd = f"CMD:BTN{btn_idx}\n"
                self.ser.write(cmd.encode('utf-8'))
                self.log(f"[SENT -> ESP32] {cmd}")
            except Exception as e:
                self.log(f"[ERROR] {e}\n")

    def reset_btn_active(self, idx):
        self.btn_active[idx] = False

    def play_key_beep(self, btn_idx):
        if not self.sound_enabled or not HAS_WINSOUND:
            return
        if btn_idx == 4:
            threading.Thread(target=lambda: (winsound.Beep(2800, 40), winsound.Beep(3200, 40)), daemon=True).start()
        elif btn_idx == 1:
            threading.Thread(target=lambda: winsound.Beep(2500, 50), daemon=True).start()
        else:
            threading.Thread(target=lambda: winsound.Beep(2000, 35), daemon=True).start()

    def play_beep(self, freq, dur):
        if self.sound_enabled and HAS_WINSOUND:
            threading.Thread(target=lambda: winsound.Beep(freq, dur), daemon=True).start()

    def on_cable_slider(self, val):
        self.temp_cable = float(val)
        if self.temp_cable > self.max_temp_cable:
            self.max_temp_cable = self.temp_cable
        if self.temp_cable >= self.thresh_cable and not self.buzzer_muted:
            self.play_beep(2400, 100)

    def on_gas_slider(self, val):
        self.mq2_adc = int(val)
        if self.mq2_adc > self.max_gas_adc:
            self.max_gas_adc = self.mq2_adc
        self.mq2_alert = (self.mq2_adc > self.thresh_gas)
        if self.mq2_alert and not self.buzzer_muted:
            self.play_beep(2400, 150)

    def toggle_sound(self):
        self.sound_enabled = not self.sound_enabled
        self.btn_sound.config(text=f"🔔 Âm phím/còi: {'BẬT' if self.sound_enabled else 'TẮT'}", bg="#00838F" if self.sound_enabled else "#455A64")

    def send_test_mail_cmd(self):
        if self.is_connected and self.ser and self.ser.is_open:
            try:
                self.ser.write(b"CMD:TESTMAIL\n")
                self.log("[SENT -> ESP32] CMD:TESTMAIL\n")
            except Exception as e:
                self.log(f"[ERROR] {e}\n")
        else:
            messagebox.showwarning("Chưa kết nối", "Hãy kết nối cổng COM với ESP32 trước khi test gửi mail!")

    def refresh_ports(self):
        port_infos = list(serial.tools.list_ports.comports())
        ports = [p.device for p in port_infos]
        self.cb_ports['values'] = ports
        usb_port = next((p.device for p in port_infos if any(k in p.description.upper() for k in ["CP210", "CH340", "USB", "UART"])), None)
        if usb_port:
            self.cb_ports.set(usb_port)
        elif "COM4" in ports:
            self.cb_ports.set("COM4")
        elif "COM6" in ports:
            self.cb_ports.set("COM6")
        elif ports:
            self.cb_ports.set(ports[0])
        else:
            self.cb_ports.set("")

    def toggle_connection(self):
        if not self.is_connected:
            port = self.cb_ports.get()
            if not port:
                messagebox.showerror("Lỗi", "Chưa cắm ESP32 hoặc không tìm thấy cổng COM!")
                return
            baud = int(self.cb_baud.get())
            try:
                self.ser = serial.Serial(port, baud, timeout=0.1)
                self.is_connected = True
                self.btn_connect.config(text="❌ NGẮT KẾT NỐI", bg="#D32F2F")
                self.log(f"[INFO] Kết nối thành công {port} @ {baud} bps\n")
                self.rx_thread = threading.Thread(target=self.serial_reader_thread, daemon=True)
                self.rx_thread.start()
            except Exception as e:
                messagebox.showerror("Lỗi cổng Serial", f"Không thể mở cổng {port}:\n{str(e)}")
        else:
            self.is_connected = False
            if self.ser:
                try: self.ser.close()
                except: pass
            self.btn_connect.config(text="🔌 KẾT NỐI ESP32", bg="#00C853")
            self.log("[INFO] Đã ngắt kết nối cổng Serial.\n")

    def serial_reader_thread(self):
        while self.is_connected and self.ser and self.ser.is_open:
            try:
                line = self.ser.readline().decode('utf-8', errors='ignore').strip()
                if line:
                    self.root.after(0, self.handle_incoming_line, line)
            except Exception:
                break
        self.is_connected = False

    def handle_incoming_line(self, line):
        self.log(line + "\n")

        if line.startswith("[SIM:DATA:"):
            parts = line[10:-1].split(":")
            if len(parts) >= 20:
                try:
                    self.temp_cabinet = float(parts[0]) if parts[0] != "-999.0" else None
                    self.hum_cabinet = float(parts[1]) if parts[1] != "-999.0" else None
                    self.temp_cable = float(parts[2]) if parts[2] != "-999.0" else None
                    self.mq2_adc = int(parts[3])
                    self.mq2_alert = (parts[4] == "1")
                    self.current_page = int(parts[5])
                    self.thresh_cable = float(parts[6])
                    self.thresh_cabinet = float(parts[7])
                    self.thresh_gas = int(parts[8])
                    self.thresh_hum = float(parts[9])
                    self.buzzer_muted = (parts[10] == "1")
                    self.setting_cursor = int(parts[11])
                    self.is_editing = (parts[12] == "1")
                    self.test_cursor = int(parts[13])
                    self.max_temp_cabinet = float(parts[14])
                    self.max_temp_cable = float(parts[15])
                    self.max_gas_adc = int(parts[16])
                    self.alarm_count = int(parts[17])
                    self.fan_active = (parts[18] == "1")
                    self.uptime_sec = int(parts[19])
                    if len(parts) >= 26:
                        self.pzem_v = float(parts[20])
                        self.pzem_i = float(parts[21])
                        self.pzem_p = float(parts[22])
                        self.pzem_e = float(parts[23])
                        self.pzem_hz = float(parts[24])
                        self.pzem_pf = float(parts[25])
                except Exception:
                    pass
        elif line.startswith("[SIM:CTRL:"):
            parts = line[10:-1].split(":")
            if len(parts) >= 5:
                try:
                    self.btn_active = [parts[0] == "1", parts[1] == "1", parts[2] == "1", parts[3] == "1"]
                    beep_type = int(parts[4])
                    if beep_type > 0:
                        self.play_key_beep(beep_type)
                except Exception:
                    pass

    def log(self, text):
        self.txt_log.insert(tk.END, text)
        self.txt_log.see(tk.END)

    def clear_log(self):
        self.txt_log.delete("1.0", tk.END)


if __name__ == "__main__":
    root = tk.Tk()
    app = CabinetSimulatorApp(root)
    root.mainloop()
