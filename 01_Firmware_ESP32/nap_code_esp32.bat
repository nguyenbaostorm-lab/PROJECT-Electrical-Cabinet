@echo off
chcp 65001 >nul
title NAP CODE ESP32 - TU DIEN THONG MINH
cd /d "%~dp0PlatformIO_Project"
set PIO="C:\Users\MR_STORM\.platformio\penv\Scripts\platformio.exe"
set AUTO_MON=1

:MENU
cls
if "%AUTO_MON%"=="1" (
    set MON_TEXT=BAT ^(Tu dong mo Serial sau khi nap xong^)
) else (
    set MON_TEXT=TAT ^(Tam dung sau khi nap xong^)
)
echo ====================================================================
echo          CONG CU CHON PHIEN BAN NAP CODE ESP32 (PLATFORMIO)
echo ====================================================================
echo.
echo   [1]  Code TU DIEN CHINH (src/main.cpp)
echo        - Man khoi dong "Electrical Cabinet", LED ESP32 (GPIO2) sang lien tuc
echo        - Web Config AP/STA (192.168.4.1), set dong canh bao, email, chong doi nut
echo.
echo   [2]  Code TU DIEN V2 (examples/cabinet_v2_web_rtc.cpp)
echo        - Co Web Config (192.168.4.1), DS3231 (19/33), Chinh sang PWM
echo.
echo   [3]  Code TEST GUI MAIL (examples/test_gui_mail.cpp)
echo        - Gui thu test + hien ket qua len TFT
echo.
echo   [4]  Code TEST COI NHAC HAPPY BIRTHDAY (examples/test_buzzer_happy_birthday.cpp)
echo.
echo   [5]  Code TU DIEN CU NGAY HOM QUA (examples/cabinet_v1_original.cpp)
echo        - Ban goc nguyen ban truoc khi chinh sua (backup 21/11)
echo.
echo   [6]  Code TEST MAN HINH TFT: YEU CAM LY (examples/test_tft_cam_ly.cpp)
echo        - Hieu ung trai tim dap + chu "YEU CAM LY" + tim bay + sao lap lanh
echo.
echo   [7]  Code TEST MAN HINH TFT: HELLO WORLD + SANG TUNG MAU (examples/test_tft_colors.cpp)
echo        - Hello World + 8 mau toan man + cau vong + gradient + khung vien + ban co
echo.
echo   [8]  Code TU DIEN V3 - MAX SANG + WEB + DS3231 (examples/cabinet_v3_max_bright.cpp)
echo        - Ban V2 nang cap KICH SANG MAX ST7735S (PWCTR1/Op-Amp/Gamma/SPI 10MHz)
echo        - Web Config (192.168.4.1) co thanh chinh sang PWM, DS3231 (19/33), chong nhay
echo.
echo   [9]  Code TU DIEN V4 - SANG DEP TOI DA + CHU DAM + NEN DEN/TRANG (examples/cabinet_v4_ultra_bright.cpp)
echo        - Toan bo tinh hoa kich sang tu ban test_tft_colors + Chu IN DAM + Size 2 trang AC
echo        - Doi duoc NEN DEN TUYEN / NEN TRANG CHUYEN DUNG tren TFT + Web (192.168.4.1)
echo.
echo   [10] Code TEST PZEM-004T RA SERIAL (examples/test_pzem_serial.cpp)
echo        - Dung RX=GPIO 16 (TX PZEM) + TX=GPIO 17 (RX PZEM), in dien ap/dong/cong suat
echo.
echo   [11] Code TEST CAM BIEN KHI GAS MQ-2 RA SERIAL (examples/test_mq2_serial.cpp)
echo        - Doc AO (GPIO 34), DO (GPIO 13), dien ap (V), min/max, thanh do muc gas
echo.
echo   [12] Code TU DIEN V5.0 - CHI SO NGUY CO TICH LUY (examples/cabinet_v5_risk_index.cpp)
echo        - Risk Index 0-100%% + dT/dt + 4 tang canh bao + Coi gas + Lich su NVS + Mail Boot
echo.
echo   [13] Code TU DIEN V6.0 - TU V4.INO + RISK CHI HIEN THI (cabinet_v6_risk_display.ino)
echo        - Giu V4 chong nhay + Coi gas keu ke ca MUTE + Trang Lich su NVS + Mail loi Boot
echo        - Thang Risk 0-100%% + dT/dt CHI HIEN THI (khong tu canh bao)
echo.
echo   ------------------------------------------------------------------
echo   [14] hoac [S] : MO SERIAL MONITOR NGAY (115200 bps) - Khong can nap lai
echo   [T]           : Bat/Tat tu dong mo Serial sau khi nap [Hien tai: %MON_TEXT%]
echo   [0]           : Thoat
echo ====================================================================
set "choice="
set /p choice="Nhap lua chon (1-14, S, T hoac 0 de thoat): "
if defined choice set "choice=%choice: =%"

if "%choice%"=="1"  set ENV=esp32doit-devkit-v1& goto UPLOAD
if "%choice%"=="2"  set ENV=cabinet_v2& goto UPLOAD
if "%choice%"=="3"  set ENV=test_gui_mail& goto UPLOAD
if "%choice%"=="4"  set ENV=test_buzzer& goto UPLOAD
if "%choice%"=="5"  set ENV=cabinet_v1_original& goto UPLOAD
if "%choice%"=="6"  set ENV=test_tft_cam_ly& goto UPLOAD
if "%choice%"=="7"  set ENV=test_tft_colors& goto UPLOAD
if "%choice%"=="8"  set ENV=cabinet_v3& goto UPLOAD
if "%choice%"=="9"  set ENV=cabinet_v4& goto UPLOAD
if "%choice%"=="10" set ENV=test_pzem& goto UPLOAD
if "%choice%"=="11" set ENV=test_mq2& goto UPLOAD
if "%choice%"=="12" set ENV=cabinet_v5& goto UPLOAD
if "%choice%"=="13" set ENV=cabinet_v6& goto UPLOAD
if "%choice%"=="14" goto MONITOR
if /i "%choice%"=="S" goto MONITOR
if /i "%choice%"=="T" goto TOGGLE_MON
if "%choice%"=="0" exit /b 0

echo.
echo [!] Lua chon khong hop le! Vui long nhap tu 0 den 14, S hoac T.
timeout /t 2 >nul
goto MENU

:TOGGLE_MON
if "%AUTO_MON%"=="1" (
    set AUTO_MON=0
) else (
    set AUTO_MON=1
)
goto MENU

:UPLOAD
echo.
echo --------------------------------------------------------------------
echo Dang bien dich va nap phien ban: [%ENV%] ...
echo (Luu y: Neu hien "Connecting........", hay NHAN GIU nut BOOT 1-2s!)
echo --------------------------------------------------------------------
%PIO% run -e %ENV% --target upload
echo.
if %ERRORLEVEL% EQU 0 (
    echo [THANH CONG] Da nap xong phien ban [%ENV%] vao ESP32!
    if "%AUTO_MON%"=="1" (
        echo.
        echo --------------------------------------------------------------------
        echo Tu dong chuyen sang SERIAL MONITOR ^(115200 bps^) sau 1 giay...
        echo ^(Meo: Bam Ctrl+] de thoat Serial ve Menu ma khong dong cua so!^)
        echo --------------------------------------------------------------------
        timeout /t 1 >nul
        %PIO% device monitor -b 115200
        goto MENU
    )
) else (
    echo [THAT BAI] Loi nap code! Kiem tra lai cap USB / cong COM / nut BOOT.
)
echo.
pause
goto MENU

:MONITOR
cls
echo ====================================================================
echo            SERIAL MONITOR (115200 bps) - ESP32
echo   (Meo: Bam Ctrl+] de thoat ve Menu, hoac Ctrl+C de dung nhanh)
echo ====================================================================
echo.
%PIO% device monitor -b 115200
echo.
pause
goto MENU
