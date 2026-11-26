/**
 * =========================================================================
 *   CODE TEST CAM BIEN KHI GAS / KHOI MQ-2 (ESP32 + SERIAL MONITOR 115200)
 * =========================================================================
 *   DAU NOI CHUAN THEO SO DO MACH TU DIEN:
 *     - MQ-2 VCC  ----> 5V (cuon dot heater an ~150mA)
 *     - MQ-2 GND  ----> GND chung
 *     - MQ-2 AO   ----> GPIO 34 (Analog 12-bit: 0..4095)
 *     - MQ-2 DO   ----> GPIO 13 (Digital: xuat LOW khi vuot nguong bien tro)
 *     - Coi (tuy chon): GPIO 12 | LED ESP32: GPIO 2
 * =========================================================================
 *   LENH DIEU KHIEN TRUC TIEP TREN SERIAL MONITOR (115200 bps):
 *     - Go BEEP       : Bat / Tat keu coi khi phat hien khi gas
 *     - Go RESET      : Xoa gia tri MIN / MAX de do lai
 *     - Go so (vd 1800): Doi nguong canh bao ADC (mac dinh 2200)
 * =========================================================================
 */

#include <Arduino.h>

#define MQ2_AO_PIN       34
#define MQ2_DO_PIN       13
#define COI1_PIN         12
#define ONBOARD_LED_PIN  2

int  g_threshAdc   = 2200;
bool g_beepEnabled = false; // Mac dinh tat coi khi test de tranh on luc lam nong MQ-2
int  g_minAdc      = 4095;
int  g_maxAdc      = 0;

void printBar(int val, int maxVal) {
    int filled = constrain((val * 20) / maxVal, 0, 20);
    Serial.print("[");
    for (int i = 0; i < 20; i++) {
        Serial.print(i < filled ? '#' : '-');
    }
    Serial.print("]");
}

void setup() {
    pinMode(COI1_PIN, OUTPUT);
    digitalWrite(COI1_PIN, LOW);

    pinMode(ONBOARD_LED_PIN, OUTPUT);
    digitalWrite(ONBOARD_LED_PIN, HIGH);

    pinMode(MQ2_DO_PIN, INPUT);
    analogReadResolution(12);
    analogSetPinAttenuation(MQ2_AO_PIN, ADC_11db); // Do duoc toi ~3.3V

    Serial.begin(115200);
    delay(500);

    Serial.println("\n==========================================================");
    Serial.println("         TEST CAM BIEN KHI GAS / KHOI MQ-2 (ESP32)");
    Serial.println("==========================================================");
    Serial.printf("  - Chan AO (Analog) : GPIO %d (0 - 4095)\n", MQ2_AO_PIN);
    Serial.printf("  - Chan DO (Digital): GPIO %d (LOW = vuot nguong bien tro)\n", MQ2_DO_PIN);
    Serial.printf("  - Nguong test ADC  : %d | Coi bao: %s\n",
                  g_threshAdc, g_beepEnabled ? "BAT" : "TAT");
    Serial.println("  - Luu y: MQ-2 moi cam dien can 20-60 giay de dot nong on dinh.");
    Serial.println("  - Lenh Serial: 'BEEP' (bat/tat coi), 'RESET' (xoa max), hoac nhap so nguong (vd: 1500)");
    Serial.println("==========================================================\n");
}

void loop() {
    // Doc lenh tu Serial Monitor
    if (Serial.available()) {
        String cmd = Serial.readStringUntil('\n');
        cmd.trim();
        String up = cmd;
        up.toUpperCase();
        if (up == "BEEP") {
            g_beepEnabled = !g_beepEnabled;
            Serial.printf("\n[LENH] Coi canh bao khi test MQ-2: %s\n\n",
                          g_beepEnabled ? "DA BAT" : "DA TAT");
        } else if (up == "RESET") {
            g_minAdc = 4095;
            g_maxAdc = 0;
            Serial.println("\n[LENH] Da xoa gia tri MIN / MAX!\n");
        } else if (cmd.length() > 0 && isDigit(cmd.charAt(0))) {
            int val = cmd.toInt();
            if (val >= 100 && val <= 4095) {
                g_threshAdc = val;
                Serial.printf("\n[LENH] Da doi nguong canh bao ADC = %d\n\n", g_threshAdc);
            }
        }
    }

    // Lay trung binh 10 mau ADC + dien ap mV cho on dinh
    long sumAdc = 0;
    long sumMv  = 0;
    for (int i = 0; i < 10; i++) {
        sumAdc += analogRead(MQ2_AO_PIN);
        sumMv  += analogReadMilliVolts(MQ2_AO_PIN);
        delay(5);
    }
    int   adcVal = (int)(sumAdc / 10);
    float volt   = (sumMv / 10.0f) / 1000.0f;
    bool  doTrip = (digitalRead(MQ2_DO_PIN) == LOW);
    bool  aoTrip = (adcVal > g_threshAdc);
    bool  alert  = aoTrip || doTrip;

    if (adcVal < g_minAdc) g_minAdc = adcVal;
    if (adcVal > g_maxAdc) g_maxAdc = adcVal;

    float pct = (adcVal * 100.0f) / 4095.0f;

    Serial.printf("[%5lus] AO=%4d (%.2fV | %5.1f%%) ",
                  (unsigned long)(millis() / 1000), adcVal, volt, pct);
    printBar(adcVal, 4095);
    Serial.printf(" | Min:%4d Max:%4d | DO=%s | %s\n",
                  g_minAdc, g_maxAdc,
                  doTrip ? "LOW(CANH BAO!)" : "HIGH(OK)      ",
                  alert ? ">>> PHAT HIEN KHI GAS/KHOI! <<<" : "An toan");

    if (alert) {
        digitalWrite(ONBOARD_LED_PIN, (millis() / 200) % 2);
        if (g_beepEnabled) {
            digitalWrite(COI1_PIN, HIGH);
            delay(80);
            digitalWrite(COI1_PIN, LOW);
        }
    } else {
        digitalWrite(ONBOARD_LED_PIN, HIGH);
        digitalWrite(COI1_PIN, LOW);
    }

    delay(450);
}
