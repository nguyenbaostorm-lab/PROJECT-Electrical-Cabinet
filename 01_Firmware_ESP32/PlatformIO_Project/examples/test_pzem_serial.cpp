/**
 * =========================================================================
 *   CODE TEST MODULE DO DIEN PZEM-004T V3.0 (ESP32 + SERIAL MONITOR 115200)
 *   Tham khao tu: pzem_code/PZEM_ESP32_OK.ino + pzem_code/pzem_no_lib.ino
 * =========================================================================
 *   DAU NOI CHUAN NHU CODE TEST GOC TRONG pzem_code:
 *     - ESP32 RX2 (GPIO 16) <---- Chan TX cua PZEM-004T
 *     - ESP32 TX2 (GPIO 17) ----> Chan RX cua PZEM-004T
 *     - PZEM VCC  (3.3-5V)  <---- Nguon 5V / 3.3V
 *     - PZEM GND            <---- GND chung
 *     - PZEM AC IN          <---- Bat buoc cap nguon AC 220V moi do duoc!
 * =========================================================================
 *   LENH DIEU KHIEN QUA SERIAL MONITOR (115200 bps):
 *     - Go RESET : Xoa chi so dien nang (kWh) ve 0
 *     - Go SWAP  : Thu dao nhanh 2 chan RX/TX (16 <-> 17) khong can nap lai
 * =========================================================================
 */

#include <Arduino.h>
#include <PZEM004Tv30.h>

#define PZEM_RX_PIN      16  // Nhu pzem_code goc -> Noi vao chan TX cua PZEM-004T
#define PZEM_TX_PIN      17  // Nhu pzem_code goc -> Noi vao chan RX cua PZEM-004T

#define COI1_PIN         12  // Tat coi tranh keu khi khoi dong
#define ONBOARD_LED_PIN  2   // Den LED ESP32 nhay nhip moi lan doc duoc du lieu

PZEM004Tv30 pzem(Serial2, PZEM_RX_PIN, PZEM_TX_PIN);

uint8_t g_rxPin = PZEM_RX_PIN;
uint8_t g_txPin = PZEM_TX_PIN;
bool    g_pinsSwapped = false;

// =========================================================================
// HAM CHAN DOAN MODBUS RTU THÔ (THAM KHAO pzem_no_lib.ino)
// =========================================================================
uint16_t modbusCRC16(const uint8_t* buf, int len) {
    uint16_t crc = 0xFFFF;
    for (int i = 0; i < len; i++) {
        crc ^= buf[i];
        for (int j = 0; j < 8; j++) {
            if (crc & 0x0001) crc = (crc >> 1) ^ 0xA001;
            else crc >>= 1;
        }
    }
    return crc;
}

int probeRawModbus(uint8_t slaveAddr) {
    uint8_t cmd[8] = {slaveAddr, 0x04, 0x00, 0x00, 0x00, 0x0A, 0x00, 0x00};
    uint16_t crc = modbusCRC16(cmd, 6);
    cmd[6] = crc & 0xFF;
    cmd[7] = (crc >> 8) & 0xFF;

    while (Serial2.available()) Serial2.read();
    Serial2.write(cmd, 8);
    Serial2.flush();

    uint8_t resp[32];
    int idx = 0;
    uint32_t t0 = millis();
    while (millis() - t0 < 150 && idx < 25) {
        if (Serial2.available()) {
            resp[idx++] = Serial2.read();
        }
    }
    if (idx > 0) {
        Serial.printf("   [RAW ADDR 0x%02X] Nhan %d byte: ", slaveAddr, idx);
        for (int i = 0; i < idx; i++) Serial.printf("%02X ", resp[i]);
        Serial.println();
    }
    return idx;
}

void swapPzemPins() {
    g_pinsSwapped = !g_pinsSwapped;
    g_rxPin = g_pinsSwapped ? PZEM_TX_PIN : PZEM_RX_PIN;
    g_txPin = g_pinsSwapped ? PZEM_RX_PIN : PZEM_TX_PIN;
    Serial2.end();
    delay(30);
    Serial2.begin(9600, SERIAL_8N1, g_rxPin, g_txPin);
    Serial.printf("\n[SWAP] Da doi chan UART2 -> RX=GPIO%d | TX=GPIO%d\n\n", g_rxPin, g_txPin);
}

void setup() {
    pinMode(COI1_PIN, OUTPUT);
    digitalWrite(COI1_PIN, LOW);

    pinMode(ONBOARD_LED_PIN, OUTPUT);
    digitalWrite(ONBOARD_LED_PIN, HIGH);

    Serial.begin(115200);
    Serial2.begin(9600, SERIAL_8N1, g_rxPin, g_txPin);
    delay(600);

    Serial.println("\n==========================================================");
    Serial.println("      TEST MODULE PZEM-004T V3.0 (ESP32 - UART2)");
    Serial.println("==========================================================");
    Serial.printf("  - ESP32 RX2 (GPIO %d) <---> TX cua PZEM-004T\n", g_rxPin);
    Serial.printf("  - ESP32 TX2 (GPIO %d) <---> RX cua PZEM-004T\n", g_txPin);
    Serial.println("  - Toc do UART2 : 9600 bps (8N1)");
    Serial.println("  - Lenh Serial  : Go 'SWAP' de thu dao 16<->17 | 'RESET' xoa kWh");
    Serial.println("==========================================================\n");
}

void loop() {
    // Kiem tra lenh tu ban phim Serial Monitor
    if (Serial.available()) {
        String cmd = Serial.readStringUntil('\n');
        cmd.trim();
        cmd.toUpperCase();
        if (cmd == "RESET") {
            if (pzem.resetEnergy()) Serial.println("[OK] Da Reset chi so dien nang (kWh) ve 0!");
            else Serial.println("[LOI] Khong Reset duoc kWh (chua ket noi duoc PZEM)!");
        } else if (cmd == "SWAP") {
            swapPzemPins();
        }
    }

    uint8_t addr = pzem.readAddress();
    float voltage   = pzem.voltage();
    float current   = pzem.current();
    float power     = pzem.power();
    float energy    = pzem.energy();
    float frequency = pzem.frequency();
    float pf        = pzem.pf();

    Serial.printf("[%6lus] RX=GPIO%d | TX=GPIO%d | Addr=0x%02X\n",
                  (unsigned long)(millis() / 1000), g_rxPin, g_txPin, addr);

    if (isnan(voltage)) {
        digitalWrite(ONBOARD_LED_PIN, LOW);
        Serial.println("  [CHUA DOC DUOC PZEM-004T]");
        int b1 = probeRawModbus(0x01);
        int b2 = (b1 == 0) ? probeRawModbus(0xF8) : 0;
        if (b1 == 0 && b2 == 0) {
            Serial.println("  -> Nguyen nhan co the:");
            Serial.println("     1. Chua cap dien AC 220V cho PZEM-004T (bat buoc co AC 220V!)");
            Serial.println("     2. Nguoc day TX/RX (Thu go SWAP vao o nhap Serial de test dao 16<->17)");
            Serial.println("     3. Kiem tra nguon VCC 5V & GND cho PZEM");
        }
        digitalWrite(ONBOARD_LED_PIN, HIGH);
    } else {
        digitalWrite(ONBOARD_LED_PIN, HIGH);
        Serial.println("  ------------------------------------------");
        Serial.printf("  Dien ap   (U) : %7.1f V\n", voltage);
        Serial.printf("  Dong dien (I) : %7.3f A\n", isnan(current)   ? 0.0f : current);
        Serial.printf("  Cong suat (P) : %7.1f W\n", isnan(power)     ? 0.0f : power);
        Serial.printf("  Dien nang (E) : %7.3f kWh\n", isnan(energy)  ? 0.0f : energy);
        Serial.printf("  Tan so    (f) : %7.1f Hz\n", isnan(frequency)? 0.0f : frequency);
        Serial.printf("  He so CS (PF) : %7.2f\n",   isnan(pf)        ? 0.0f : pf);
        Serial.println("  ------------------------------------------");
    }

    Serial.println();
    delay(1500);
}
