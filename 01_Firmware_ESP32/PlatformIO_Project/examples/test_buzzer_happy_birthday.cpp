/**
 * =========================================================================
 *   CODE TEST CÒI PHÁT NHẠC "HAPPY BIRTHDAY" TRÊN ESP32
 *   Chân còi: GPIO 12 (COI1_PIN)
 * =========================================================================
 */

#include <Arduino.h>

#define BUZZER_PIN 12

// Tần số các nốt nhạc (Hz)
#define NOTE_C4  262
#define NOTE_D4  294
#define NOTE_E4  330
#define NOTE_F4  349
#define NOTE_G4  392
#define NOTE_A4  440
#define NOTE_AS4 466
#define NOTE_C5  523

// Giai điệu Happy Birthday (25 nốt)
const int melody[] = {
    NOTE_C4, NOTE_C4, NOTE_D4, NOTE_C4, NOTE_F4, NOTE_E4,
    NOTE_C4, NOTE_C4, NOTE_D4, NOTE_C4, NOTE_G4, NOTE_F4,
    NOTE_C4, NOTE_C4, NOTE_C5, NOTE_A4, NOTE_F4, NOTE_E4, NOTE_D4,
    NOTE_AS4, NOTE_AS4, NOTE_A4, NOTE_F4, NOTE_G4, NOTE_F4
};

// Trường độ tương ứng (4 = nốt đen, 8 = nốt móc đơn, 2 = nốt trắng)
const int noteDurations[] = {
    8, 8, 4, 4, 4, 2,
    8, 8, 4, 4, 4, 2,
    8, 8, 4, 4, 4, 4, 2,
    8, 8, 4, 4, 4, 2
};

void playHappyBirthday() {
    const int totalNotes = sizeof(melody) / sizeof(melody[0]);
    for (int i = 0; i < totalNotes; i++) {
        int duration = 1200 / noteDurations[i];
        tone(BUZZER_PIN, melody[i], duration);
        delay(duration * 1.30);
        noTone(BUZZER_PIN);
    }
}

void setup() {
    Serial.begin(115200);
    pinMode(BUZZER_PIN, OUTPUT);
    Serial.println("\n[TEST BUZZER] Dang phat nhac Happy Birthday tren GPIO 12...");
    playHappyBirthday();
}

void loop() {
    delay(3000); // Nghỉ 3 giây rồi phát lại
    Serial.println("[TEST BUZZER] Phat lai Happy Birthday...");
    playHappyBirthday();
}
