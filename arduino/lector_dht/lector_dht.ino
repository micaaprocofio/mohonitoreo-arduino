/*
 * Lector DHT11 para Arduino Uno/LAFVIN
 *
 * Lee temperatura y humedad con dos sensores DHT11 y los envía
 * como JSON por Serial (TX, pin 1) al ESP32 cada INTERVALO_MS ms.
 * El ESP32 recibe el JSON y lo sube a Supabase via WiFi.
 *
 * Librerías requeridas (Gestor de librerías de Arduino IDE):
 *   - DHT sensor library  (Adafruit)
 *   - Adafruit Unified Sensor
 *   - LiquidCrystal I2C   (Frank de Brabander)
 *
 * Conexión de sensores:
 *   DHT             : pin 10
 *   LCD I2C SDA     : A4
 *   LCD I2C SCL     : A5
 *
 * Conexión con ESP32:
 *   Arduino TX (pin 1) → divisor de voltaje (1kΩ + 2kΩ) → ESP32 GPIO 16
 *   Arduino GND        → ESP32 GND  (¡imprescindible!)
 */

#include <DHT.h>
#include <LiquidCrystal_I2C.h>

#define DHTTYPE DHT11
#define PIN_DHT 10
#define INTERVALO_MS 10000

DHT dht(PIN_DHT, DHTTYPE);
LiquidCrystal_I2C lcd(0x27, 16, 2);


// ── Helpers ───────────────────────────────────────────────────────────────────

String clasificarHumedad(float humedad) {
  if (humedad >= 70) return "ALTA";
  if (humedad >= 40) return "NORMAL";
  return "BAJA";
}

void mostrarLcd(float temp, float hum, const String& estado) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("T:");
  lcd.print(temp, 1);
  lcd.print((char)223);  // símbolo °
  lcd.print("C  H:");
  lcd.print(hum, 0);
  lcd.print("%");
  lcd.setCursor(0, 1);
  lcd.print("Est: ");
  lcd.print(estado);
}

void mostrarLcdError(const String& msg) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(msg.substring(0, 16));
}


// ── Setup / Loop ──────────────────────────────────────────────────────────────

void setup() {
  Serial.begin(9600);  // TX pin 1 → ESP32 GPIO 16

  delay(1000);  // estabilización de voltaje para LCD y DHT con fuente externa

  lcd.init();
  lcd.init();  // segunda llamada por quirk del HD44780 con I2C y arranque en frío
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("Iniciando...");

  dht.begin();
  delay(2000);  // DHT11 necesita ~1-2s para dar lecturas válidas desde cold start
  lcd.clear();
}

void loop() {
  float temperatura = dht.readTemperature();
  float humedad     = dht.readHumidity();

  // Serial.print("TEMP raw: ");
  // Serial.println(temperatura);
  // Serial.print("HUM raw: ");
  // Serial.println(humedad);

  if (isnan(temperatura) || isnan(humedad)) {
    mostrarLcdError("Error sensores");
    Serial.println("ERROR: uno o ambos sensores no responden");
    delay(2000);
    return;
  }

  String estado = clasificarHumedad(humedad);
  mostrarLcd(temperatura, humedad, estado);

  // Enviar JSON al ESP32 por Serial
  String json = "{\"temperatura\":" + String(temperatura, 1) + ",\"humedad\":" + String(humedad, 1) + ",\"estado_humedad\":\"" + estado + "\"}";
  Serial.println(json);

  delay(INTERVALO_MS);
}
