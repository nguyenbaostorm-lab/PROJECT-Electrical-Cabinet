@echo off
title ST7735S 1.8 TFT Simulator (ESP32)
cd /d "%~dp0"
echo ========================================================
echo   KHOI DONG MAN HINH GIA LAP ST7735S 1.8 INCH RGB TFT
echo ========================================================
"C:\Users\MR_STORM\AppData\Local\Programs\Python\Python310\python.exe" simulator_st7735.py
if %ERRORLEVEL% NEQ 0 (
    echo.
    echo Thu chay voi python mac dinh...
    python simulator_st7735.py
)
pause
