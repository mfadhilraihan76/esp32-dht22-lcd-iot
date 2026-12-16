#include <WiFi.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "DHTesp.h"

const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASS = "";
const char* API_URL   = "https://httpbin.org/post";

const int DHT_PIN = 15;
const unsigned long INTERVAL_BACA_LCD = 500;  // Update sensor & LCD tiap 0.5 detik
const unsigned long INTERVAL_KIRIM_HTTP = 8000; // Kirim HTTP tiap 8 detik

DHTesp dhtSensor;
LiquidCrystal_I2C lcd(0x27, 16, 2);

unsigned long waktuBacaTerakhir = 0;
unsigned long waktuKirimTerakhir = 0;
int lastHttpCode = 0;
int counterKirim = 0;

void hubungkanWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;

  lcd.setCursor(0, 0);
  lcd.print("Wi-Fi Connecting");
  lcd.setCursor(0, 1);
  lcd.print("Tunggu sebentar ");

  Serial.print("Menghubungkan ke Wi-Fi");
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  int percobaan = 0;
  while (WiFi.status() != WL_CONNECTED && percobaan < 20) {
    delay(300);
    Serial.print(".");
    percobaan++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWi-Fi terhubung! IP: " + WiFi.localIP().toString());
  } else {
    Serial.println("\nGagal terhubung ke Wi-Fi.");
  }
}

void tampilkanLCD(float suhu, float kelembapan, int httpCode, int kirimKe) {
  lcd.setCursor(0, 0);
  lcd.print("S:");
  lcd.print(suhu, 1);
  lcd.print((char)223);
  lcd.print("C L:");
  lcd.print(kelembapan, 0);
  lcd.print("%   ");

  lcd.setCursor(0, 1);
  if (httpCode > 0) {
    lcd.print("#");
    lcd.print(kirimKe);
    lcd.print(" OK (");
    lcd.print(httpCode);
    lcd.print(")     ");
  } else if (httpCode < 0) {
    lcd.print("#");
    lcd.print(kirimKe);
    lcd.print(" GAGAL       ");
  } else {
    lcd.print("Menunggu kirim..");
  }
}

void kirimKeServer(float suhu, float kelembapan) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi belum siap, lewati kirim HTTP.");
    return;
  }

  HTTPClient http;
  http.begin(API_URL);
  http.addHeader("Content-Type", "application/json");

  String payload = "{\"suhu\":" + String(suhu, 1) +
                   ",\"kelembapan\":" + String(kelembapan, 1) + "}";

  counterKirim++;
  lastHttpCode = http.POST(payload);

  if (lastHttpCode > 0) {
    Serial.printf("Terkirim #%d [HTTP %d] -> Suhu: %.1f C | Kelembapan: %.1f %%\n",
                  counterKirim, lastHttpCode, suhu, kelembapan);
  } else {
    Serial.printf("Gagal kirim #%d [Error: %s]\n",
                  counterKirim, http.errorToString(lastHttpCode).c_str());
  }

  http.end();
}

void setup() {
  Serial.begin(115200);
  dhtSensor.setup(DHT_PIN, DHTesp::DHT22);

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("IoT DHT22 Ready ");
  lcd.setCursor(0, 1);
  lcd.print("Realtime LCD... ");
  delay(800);

  hubungkanWiFi();
}

void loop() {
  unsigned long sekarang = millis();

  if (WiFi.status() != WL_CONNECTED) {
    hubungkanWiFi();
  }

  // 1. Baca sensor & perbarui LCD secara cepat (tiap 500 ms)
  if (sekarang - waktuBacaTerakhir >= INTERVAL_BACA_LCD) {
    waktuBacaTerakhir = sekarang;

    TempAndHumidity data = dhtSensor.getTempAndHumidity();
    if (isnan(data.temperature) || isnan(data.humidity)) {
      lcd.setCursor(0, 0);
      lcd.print("Sensor Error!   ");
      lcd.setCursor(0, 1);
      lcd.print("Cek pin/DHT22   ");
    } else {
      tampilkanLCD(data.temperature, data.humidity, lastHttpCode, counterKirim);

      // 2. Kirim ke server secara berkala tanpa menghambat tampilan LCD
      if (sekarang - waktuKirimTerakhir >= INTERVAL_KIRIM_HTTP) {
        waktuKirimTerakhir = sekarang;
        kirimKeServer(data.temperature, data.humidity);
        tampilkanLCD(data.temperature, data.humidity, lastHttpCode, counterKirim);
      }
    }
  }
}