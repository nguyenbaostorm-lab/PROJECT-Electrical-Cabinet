@echo off
title TAT CONG COM AO BLUETOOTH
color 0A
echo ========================================================
echo   DANG TAT TAT CA CAC CONG COM BLUETOOTH AO...
echo ========================================================
powershell -Command "Get-PnpDevice -Class Ports | Where-Object { $_.FriendlyName -like '*Bluetooth*' } | Disable-PnpDevice -Confirm:$false"
echo.
echo ========================================================
echo   DA TAT HOAN TOAN CAC CONG COM AO!
echo   Chi con lai cong COM that cua ESP32.
echo ========================================================
pause
