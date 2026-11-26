/**
 * =========================================================================
 *   CODE TEST RIÊNG: GỬI EMAIL "ANH BÃO ĐẸP TRAI" QUA GMAIL SMTP (ESP32)
 *   Hiển thị trạng thái & kết quả lên cả MÀN HÌNH ST7735S 1.8" và SERIAL
 *   Nạp riêng qua môi trường mặc định: [env:test_gui_mail]
 * =========================================================================
 */

#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <ESP_Mail_Client.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

// =========================================================================
// CHÂN MÀN HÌNH ST7735S 1.8" (VSPI)
// =========================================================================
#define TFT_CS    5
#define TFT_DC    16
#define TFT_RST   17
#define TFT_MOSI  23
#define TFT_SCLK  18

// =========================================================================
// CẤU HÌNH WIFI & GMAIL
// =========================================================================
#define WIFI_SSID        "TEN_WIFI_CUA_BAN"
#define WIFI_PASS        "MAT_KHAU_WIFI"

#define SMTP_HOST        "smtp.gmail.com"
#define SMTP_PORT        465
#define AUTHOR_EMAIL     "email_gui@gmail.com"
#define AUTHOR_PASSWORD  "xxxx xxxx xxxx xxxx"
#define RECIPIENT_EMAIL  "email_nhan@gmail.com"

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);
SMTPSession smtp;

void drawScreenHeader() {
    tft.fillScreen(ST77XX_BLACK);
    tft.fillRect(0, 0, 160, 16, 0x0190);
    tft.drawFastHLine(0, 16, 160, ST77XX_CYAN);
    tft.setTextSize(1);
    tft.setTextColor(ST77XX_WHITE);
    tft.setCursor(10, 4);
    tft.print("TEST GUI EMAIL ESP32");
}

void showStatusOnScreen(const char* line1, uint16_t col1, const char* line2 = "", uint16_t col2 = ST77XX_WHITE) {
    tft.fillRect(0, 20, 160, 108, ST77XX_BLACK);
    tft.setTextSize(1);
    tft.setTextColor(col1);
    tft.setCursor(6, 36);
    tft.println(line1);

    if (strlen(line2) > 0) {
        tft.setTextColor(col2);
        tft.setCursor(6, 56);
        tft.println(line2);
    }
}

void smtpCallback(SMTP_Status status) {
    Serial.println(status.info());
    if (status.success()) {
        Serial.println("=========================================");
        Serial.printf("[MAIL] DA GUI DUOC MAIL! (%d mail)\n", status.completedCount());
        Serial.println("=========================================");
        smtp.sendingResult.clear();
    }
}

void sendTestEmail() {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[MAIL] Chua co WiFi -> Khong the gui mail!");
        showStatusOnScreen("LOI: CHUA CO WIFI!", ST77XX_RED);
        return;
    }

    Serial.println("\n[MAIL] Bat dau ket noi smtp.gmail.com:465...");
    showStatusOnScreen("Dang ket noi Gmail...", ST77XX_CYAN, "smtp.gmail.com:465", ST77XX_YELLOW);

    MailClient.networkReconnect(true);
    smtp.debug(1);
    smtp.callback(smtpCallback);

    Session_Config config;
    config.server.host_name = SMTP_HOST;
    config.server.port = SMTP_PORT;
    config.login.email = AUTHOR_EMAIL;
    config.login.password = AUTHOR_PASSWORD;
    config.login.user_domain = F("127.0.0.1");
    config.time.ntp_server = F("pool.ntp.org,time.nist.gov");
    config.time.gmt_offset = 7;
    config.time.day_light_offset = 0;

    SMTP_Message message;
    message.sender.name = F("ESP32 Tu Dien");
    message.sender.email = AUTHOR_EMAIL;
    message.subject = F("Gui anh Bao dep trai - Test Email ESP32");
    message.addRecipient(F("Anh Bao Dep Trai"), RECIPIENT_EMAIL);

    String body = "Chao anh Bao dep trai!\n\n";
    body += "Day la email test gui tu mach ESP32.\n";
    body += "Neu anh nhan duoc thu nay thi he thong gui mail da hoat dong OK!";

    message.text.content = body;
    message.text.charSet = F("utf-8");
    message.text.transfer_encoding = "base64";
    message.priority = esp_mail_smtp_priority::esp_mail_smtp_priority_high;

    if (!smtp.connect(&config)) {
        Serial.printf("[MAIL] LOI KET NOI SMTP (%d): %s\n", smtp.errorCode(), smtp.errorReason().c_str());
        showStatusOnScreen("LOI KET NOI SMTP!", ST77XX_RED, smtp.errorReason().c_str(), ST77XX_ORANGE);
        return;
    }

    if (!MailClient.sendMail(&smtp, &message)) {
        Serial.printf("[MAIL] LOI GUI MAIL (%d): %s\n", smtp.errorCode(), smtp.errorReason().c_str());
        showStatusOnScreen("GUI MAIL THAT BAI!", ST77XX_RED, smtp.errorReason().c_str(), ST77XX_ORANGE);
    } else {
        // Thành công: Hiện rõ lên cả Màn hình và Serial!
        Serial.println("[MAIL] DA GUI DUOC MAIL!");
        tft.fillRect(0, 20, 160, 108, ST77XX_BLACK);
        tft.fillRoundRect(6, 28, 148, 42, 4, 0x0320);
        tft.drawRoundRect(6, 28, 148, 42, 4, ST77XX_GREEN);
        tft.setTextSize(1);
        tft.setTextColor(ST77XX_GREEN);
        tft.setCursor(18, 38);
        tft.print("DA GUI DUOC MAIL!");
        tft.setTextColor(ST77XX_WHITE);
        tft.setCursor(18, 52);
        tft.print("Gui anh Bao dep trai");

        tft.setTextColor(ST77XX_CYAN);
        tft.setCursor(6, 82);
        tft.print("To: email_nhan");
        tft.setCursor(6, 96);
        tft.setTextColor(ST77XX_YELLOW);
        tft.print("Go 'SEND' de gui lai");
    }

    smtp.closeSession();
}

void setup() {
    Serial.begin(115200);
    delay(400);
    Serial.println("\n=========================================");
    Serial.println("   TEST GUI EMAIL RIENG - ANH BAO DEP TRAI");
    Serial.println("=========================================");

    // Khởi động màn hình ST7735S
    SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
    pinMode(TFT_RST, OUTPUT);
    digitalWrite(TFT_RST, LOW);
    delay(30);
    digitalWrite(TFT_RST, HIGH);
    delay(80);
    tft.initR(INITR_BLACKTAB);
    tft.setRotation(1);
    tft.setTextWrap(true);
    drawScreenHeader();
    showStatusOnScreen("Dang ket noi WiFi...", ST77XX_YELLOW, WIFI_SSID, ST77XX_WHITE);

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    Serial.printf("[WIFI] Dang ket noi toi '%s'", WIFI_SSID);

    uint32_t startMs = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - startMs < 20000) {
        delay(500);
        Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        String ip = WiFi.localIP().toString();
        Serial.printf("[WIFI] Ket noi THANH CONG! IP = %s\n", ip.c_str());
        showStatusOnScreen("WiFi OK!", ST77XX_GREEN, ip.c_str(), ST77XX_CYAN);
        delay(800);
        sendTestEmail();
    } else {
        Serial.println("[WIFI] KET NOI THAT BAI! Kiem tra ten WiFi / Mat khau / 2.4GHz.");
        showStatusOnScreen("KET NOI WIFI LOI!", ST77XX_RED, "Kiem tra 2.4GHz/Pass", ST77XX_ORANGE);
    }

    Serial.println("\n[HUONG DAN] Go 'SEND' roi Enter tren Serial Monitor de gui lai.");
}

void loop() {
    if (Serial.available()) {
        String cmd = Serial.readStringUntil('\n');
        cmd.trim();
        cmd.toUpperCase();
        if (cmd == "SEND" || cmd == "TEST") {
            sendTestEmail();
        }
    }
}
