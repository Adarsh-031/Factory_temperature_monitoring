/*
 * Factory Temperature Monitoring System
 * ESP8266 NodeMCU — WiFi / MQTT / Cloud Bridge
 * Libraries: PubSubClient, ArduinoJson v6, SoftwareSerial
 * Board: "NodeMCU 1.0 (ESP-12E Module)"
 * =====================================================
 * PINS:
 *   D7 (GPIO13) ← Arduino TX (via 3.3V voltage divider)
 *   D8 (GPIO15) → unused TX side of SoftwareSerial
 */

#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <SoftwareSerial.h>

// ── WiFi ─────────────────────────────────────────────
const char* WIFI_SSID     = "Nothing 2a";
const char* WIFI_PASSWORD = "0123456789";

// ── MQTT broker ──────────────────────────────────────
const char* MQTT_SERVER   = "broker.hivemq.com";  // ← your broker IP
const int   MQTT_PORT     = 1883;
const char* MQTT_CLIENT   = "FactoryMonitor_ESP";

// ── MQTT topics ──────────────────────────────────────
const char* TOPIC_Z1     = "factory/zone1/temp";
const char* TOPIC_Z2     = "factory/zone2/temp";
const char* TOPIC_Z3     = "factory/zone3/temp";
const char* TOPIC_Z4     = "factory/zone4/temp";
const char* TOPIC_MAX    = "factory/max/temp";
const char* TOPIC_STATUS = "factory/status";
const char* TOPIC_JSON   = "factory/all";

// ── SoftwareSerial: RX=GPIO13(D7), TX=GPIO15(D8) ─────
SoftwareSerial ArduinoSerial(13, 15);

WiFiClient   wifiClient;
PubSubClient mqtt(wifiClient);

float zone[4] = {0,0,0,0};
float maxTemp  = 0;
String inputBuffer = "";
unsigned long lastReconnect = 0;

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries++ < 30) {
    delay(500); Serial.print(".");
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n[WiFi] Connected: " + WiFi.localIP().toString());
  }
}

void connectMQTT() {
  if (mqtt.connected()) return;
  String id = String(MQTT_CLIENT) + String(random(0xffff), HEX);
  if (mqtt.connect(id.c_str())) {
    mqtt.publish("factory/status", "ESP8266 online");
    Serial.println("[MQTT] Connected");
  } else {
    Serial.println("[MQTT] Failed rc=" + String(mqtt.state()));
  }
}

const char* statusStr(float t) {
  if (t < 30.0)   return "SAFE";
  if (t <= 40.0)  return "WARNING";
  return "DANGER";
}

void publishMQTT() {
  char buf[16];
  dtostrf(zone[0],4,1,buf); mqtt.publish(TOPIC_Z1,buf);
  dtostrf(zone[1],4,1,buf); mqtt.publish(TOPIC_Z2,buf);
  dtostrf(zone[2],4,1,buf); mqtt.publish(TOPIC_Z3,buf);
  dtostrf(zone[3],4,1,buf); mqtt.publish(TOPIC_Z4,buf);
  dtostrf(maxTemp, 4,1,buf); mqtt.publish(TOPIC_MAX,buf);
  mqtt.publish(TOPIC_STATUS, statusStr(maxTemp));

  StaticJsonDocument<200> doc;
  doc["z1"] = zone[0]; doc["z2"] = zone[1];
  doc["z3"] = zone[2]; doc["z4"] = zone[3];
  doc["max"] = maxTemp; doc["status"] = statusStr(maxTemp);
  char jbuf[200];
  serializeJson(doc, jbuf);
  mqtt.publish(TOPIC_JSON, jbuf);
  Serial.println("[MQTT] Published: " + String(jbuf));
}

bool parseArduinoData(String& line) {
  StaticJsonDocument<200> doc;
  if (deserializeJson(doc, line) != DeserializationError::Ok) return false;
  zone[0] = doc["z1"]|0.0f;  zone[1] = doc["z2"]|0.0f;
  zone[2] = doc["z3"]|0.0f;  zone[3] = doc["z4"]|0.0f;
  maxTemp  = doc["max"]|0.0f;
  return true;
}

void setup() {
  Serial.begin(115200);         // USB debug
  ArduinoSerial.begin(9600);    // ← Arduino data
  connectWiFi();
  mqtt.setServer(MQTT_SERVER, MQTT_PORT);
  mqtt.setKeepAlive(60);
  connectMQTT();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) connectWiFi();
  if (!mqtt.connected()) {
    unsigned long now = millis();
    if (now - lastReconnect > 5000) { lastReconnect=now; connectMQTT(); }
  }
  mqtt.loop();

  // Read full JSON line from Arduino ────────────────────
  while (ArduinoSerial.available()) {
    char c = ArduinoSerial.read();
    if (c == '\n') {
      inputBuffer.trim();
      if (inputBuffer.length() > 0 && parseArduinoData(inputBuffer))
        if (mqtt.connected()) publishMQTT();
      inputBuffer = "";
    } else {
      inputBuffer += c;
    }
  }
}