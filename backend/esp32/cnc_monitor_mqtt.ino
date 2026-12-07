#include <PZEM004Tv30.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

// ====== Konfigurasi WiFi & MQTT ======
const char* WIFI_SSID   = "Mifta";
const char* WIFI_PASS   = "12345678901";
const char* MQTT_SERVER = "10.118.224.214";
const int   MQTT_PORT   = 1883;
const char* MQTT_ID     = "ESP32_CNC_Monitor";

const char* TOPIC_SENSOR       = "cnc/sensor";
const char* TOPIC_RELAY_SET    = "cnc/relay/set";
const char* TOPIC_RELAY_STATUS = "cnc/relay/status";

// ====== Pin ======
#define PZEM_RX_PIN 16   // ke TX PZEM
#define PZEM_TX_PIN 17   // ke RX PZEM
#define RELAY_1_PIN 26   // Channel 1 (Lampu)
#define RELAY_2_PIN 27   // Channel 2 (Kipas, opsional)

// Relay aktif HIGH (ubah jika modul relay Anda aktif LOW)
#define RELAY_ON  HIGH
#define RELAY_OFF LOW

PZEM004Tv30 pzem(Serial2, PZEM_RX_PIN, PZEM_TX_PIN);
WiFiClient espClient;
PubSubClient mqttClient(espClient);

bool relay1State = false;
bool relay2State = false;
unsigned long lastRead = 0;
unsigned long lastMqttAttempt = 0;
const unsigned long interval = 1000;

void publishRelayStatus(int channel, bool state) {
  if (!mqttClient.connected()) return;
  StaticJsonDocument<128> doc;
  doc["channel"] = channel;
  doc["state"] = state;
  doc["timestamp"] = millis();
  char buf[128];
  serializeJson(doc, buf);
  mqttClient.publish(TOPIC_RELAY_STATUS, buf, false);
}

void setRelay(int channel, bool on) {
  if (channel == 1) {
    relay1State = on;
    digitalWrite(RELAY_1_PIN, on ? RELAY_ON : RELAY_OFF);
  } else if (channel == 2) {
    relay2State = on;
    digitalWrite(RELAY_2_PIN, on ? RELAY_ON : RELAY_OFF);
  }
  publishRelayStatus(channel, on);
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  if (strcmp(topic, TOPIC_RELAY_SET) != 0) return;

  StaticJsonDocument<200> doc;
  if (deserializeJson(doc, payload, length)) return;

  int channel = doc["channel"] | 0;
  bool state  = doc["state"] | false;
  if (channel == 1 || channel == 2) {
    Serial.printf(">> MQTT Relay ch%d: %s\n", channel, state ? "ON" : "OFF");
    setRelay(channel, state);
  }
}

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  Serial.printf("Menghubungkan ke WiFi %s", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 20) {
    delay(500);
    Serial.print(".");
    tries++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("\nWiFi terhubung! IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nWiFi gagal terhubung, coba lagi di loop...");
  }
}

void reconnectMQTT() {
  if (WiFi.status() != WL_CONNECTED || mqttClient.connected()) return;
  if (millis() - lastMqttAttempt < 3000) return;
  lastMqttAttempt = millis();

  Serial.printf("Menghubungkan MQTT ke %s:%d...\n", MQTT_SERVER, MQTT_PORT);
  if (mqttClient.connect(MQTT_ID)) {
    Serial.println("MQTT terhubung!");
    mqttClient.subscribe(TOPIC_RELAY_SET);
    publishRelayStatus(1, relay1State);
    publishRelayStatus(2, relay2State);
  } else {
    Serial.printf("MQTT gagal, rc=%d\n", mqttClient.state());
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_1_PIN, OUTPUT);
  pinMode(RELAY_2_PIN, OUTPUT);
  digitalWrite(RELAY_1_PIN, RELAY_OFF);
  digitalWrite(RELAY_2_PIN, RELAY_OFF);

  connectWiFi();
  mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
  mqttClient.setCallback(mqttCallback);

  Serial.println("Monitoring PZEM-004T + Relay + MQTT");
  Serial.println("Ketik 1 = relay1 ON, 0 = relay1 OFF, r = reset energi");
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) connectWiFi();
  if (!mqttClient.connected()) reconnectMQTT();
  mqttClient.loop();

  // Kontrol lokal lewat Serial Monitor
  if (Serial.available()) {
    char c = Serial.read();
    if (c == '1') { setRelay(1, true);  Serial.println(">> Relay 1 ON"); }
    if (c == '0') { setRelay(1, false); Serial.println(">> Relay 1 OFF"); }
    if (c == 'r') { pzem.resetEnergy(); Serial.println(">> Energi direset"); }
  }

  if (millis() - lastRead >= interval) {
    lastRead = millis();

    float tegangan = pzem.voltage();
    float arus     = pzem.current();
    float daya     = pzem.power();
    float energi   = pzem.energy();
    float freq     = pzem.frequency();
    float pf       = pzem.pf();

    bool sensorOk = !isnan(tegangan) && !isnan(arus) && !isnan(daya) && !isnan(energi);

    if (!sensorOk) {
      Serial.println("Gagal membaca PZEM (mengirim nilai 0 dengan sensorOk=false)");
      tegangan = 0.0;
      arus     = 0.0;
      daya     = 0.0;
      energi   = 0.0;
      freq     = 0.0;
      pf       = 0.0;
    } else {
      Serial.println("-----------------------------");
      Serial.printf("Relay 1   : %s | Relay 2: %s\n", relay1State ? "ON" : "OFF", relay2State ? "ON" : "OFF");
      Serial.printf("Tegangan  : %.1f V\n", tegangan);
      Serial.printf("Arus      : %.3f A\n", arus);
      Serial.printf("Daya      : %.1f W\n", daya);
      Serial.printf("Energi    : %.3f kWh\n", energi);
      Serial.printf("Frekuensi : %.1f Hz | PF: %.2f\n", freq, pf);
    }

    bool peringatan = sensorOk && (tegangan < 200.0 || tegangan > 240.0 || arus > 3.5 || daya > 700.0);

    if (mqttClient.connected()) {
      StaticJsonDocument<256> doc;
      doc["tegangan"]   = roundf(tegangan * 10) / 10.0;
      doc["arus"]       = roundf(arus * 1000) / 1000.0;
      doc["dayaVA"]     = roundf(daya * 10) / 10.0;
      doc["energiKWh"]  = roundf(energi * 1000) / 1000.0;
      doc["relayAktif"] = relay1State || relay2State;
      doc["peringatan"] = peringatan;
      doc["sensorOk"]   = sensorOk;

      char buf[256];
      serializeJson(doc, buf);
      mqttClient.publish(TOPIC_SENSOR, buf, false);
    }
  }
}
