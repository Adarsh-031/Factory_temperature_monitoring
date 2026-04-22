/*
 * Factory Temperature Monitoring System
 * Arduino UNO — 4-Zone Industrial Monitor
 * Libraries: LiquidCrystal_I2C (Frank de Brabander)
 * =====================================================
 * PINS:
 *   LM35 x4  → A0 A1 A2 A3
 *   LCD I2C  → A4 (SDA)  A5 (SCL)
 *   Relay    → D7   Green LED → D4
 *   Yellow LED → D5  Red LED → D6   Buzzer → D8
 *   ESP8266 TX ← Arduino D1 (hardware Serial TX)
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

#define SENSOR_FURNACE   A0
#define SENSOR_BOILER    A1
#define SENSOR_ASSEMBLY  A2
#define SENSOR_CONTROL   A3

#define PIN_RELAY        7
#define PIN_LED_GREEN    4
#define PIN_LED_YELLOW   5
#define PIN_LED_RED      6
#define PIN_BUZZER       8

#define TEMP_SAFE_MAX   40.0
#define TEMP_WARN_MAX   50.0

LiquidCrystal_I2C lcd(0x27, 16, 2);

float temps[4];
const char* zoneNames[4] = {"Furnace","Boiler ","Assembly","Control"};
unsigned long lastSend = 0, lastDisplay = 0;
int displayZone = 0;

float readLM35(int pin) {
  int raw = analogRead(pin);
  float voltage = raw * (5.0 / 1024.0);
  return voltage * 100;          // 10 mV/°C
}

float maxTemp() {
  float mx = temps[0];
  for (int i = 1; i < 4; i++) if (temps[i] > mx) mx = temps[i];
  return mx;
}

void setup() {
  Serial.begin(9600);              // hardware TX → ESP8266
  pinMode(PIN_RELAY,     OUTPUT);
  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_LED_YELLOW,OUTPUT);
  pinMode(PIN_LED_RED,   OUTPUT);
  pinMode(PIN_BUZZER,    OUTPUT);
  digitalWrite(PIN_RELAY,  HIGH); // relay OFF (active LOW)
  lcd.init(); lcd.backlight();
  lcd.setCursor(0,0); lcd.print("Temp Monitor v1");
  lcd.setCursor(0,1); lcd.print("  Initializing..");
  delay(2000); lcd.clear();
}

void loop() {
  unsigned long now = millis();

  temps[0] = readLM35(SENSOR_FURNACE);
  temps[1] = readLM35(SENSOR_BOILER);
  temps[2] = readLM35(SENSOR_ASSEMBLY);
  temps[3] = readLM35(SENSOR_CONTROL);
  float hottest = maxTemp();

  // ── LED / Relay / Buzzer ──────────────────────────────
  if (hottest < TEMP_SAFE_MAX) {
    digitalWrite(PIN_LED_GREEN, HIGH);
    digitalWrite(PIN_LED_YELLOW,LOW);
    digitalWrite(PIN_LED_RED,   LOW);
    digitalWrite(PIN_RELAY,     LOW);  // fan OFF
    digitalWrite(PIN_BUZZER,    LOW);
  } else if (hottest <= TEMP_WARN_MAX) {
    digitalWrite(PIN_LED_GREEN, LOW);
    digitalWrite(PIN_LED_YELLOW,HIGH);
    digitalWrite(PIN_LED_RED,   LOW);
    digitalWrite(PIN_RELAY,     HIGH);   // fan ON
    digitalWrite(PIN_BUZZER,    LOW);
  } else {
    digitalWrite(PIN_LED_GREEN, LOW);
    digitalWrite(PIN_LED_YELLOW,LOW);
    digitalWrite(PIN_LED_RED,   HIGH);
    digitalWrite(PIN_RELAY,     HIGH);   // fan ON
    digitalWrite(PIN_BUZZER, HIGH); //beep
  }

  // ── LCD: rotate zone every 2 s ───────────────────────
  if (now - lastDisplay >= 2000) {
    lastDisplay = now;
    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print(zoneNames[displayZone]);
    lcd.print(": "); lcd.print(temps[displayZone],1);
    lcd.print((char)223); lcd.print("C");
    lcd.setCursor(0,1);
    if      (hottest < TEMP_SAFE_MAX)  lcd.print("STATUS: SAFE    ");
    else if (hottest <= TEMP_WARN_MAX) lcd.print("STATUS: WARNING ");
    else                               lcd.print("STATUS: DANGER! ");
    displayZone = (displayZone + 1) % 4;
  }

  // ── Send JSON to ESP8266 every 5 s ───────────────────
  if (now - lastSend >= 5000) {
    lastSend = now;
    Serial.print("{");
    Serial.print("\"z1\":"); Serial.print(temps[0],1); Serial.print(",");
    Serial.print("\"z2\":"); Serial.print(temps[1],1); Serial.print(",");
    Serial.print("\"z3\":"); Serial.print(temps[2],1); Serial.print(",");
    Serial.print("\"z4\":"); Serial.print(temps[3],1); Serial.print(",");
    Serial.print("\"max\":"); Serial.print(hottest,1);
    Serial.println("}");
  }

  delay(100);
}