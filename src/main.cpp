#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "secrets.h" // WIFI_SSID, WIFI_PASSWORD, MQTT_SERVER, MQTT_PORT, MQTT_USER, MQTT_PASSWORD - bkz. include/secrets.h.example

// ---------------- Cihaz / Home Assistant ----------------
const char *DEVICE_ID = "buton_paneli_01";
const char *DEVICE_NAME = "Buton Paneli";
const char *AVAILABILITY_TOPIC = "buton_paneli_01/status";
const char *PAYLOAD_ONLINE = "online";
const char *PAYLOAD_OFFLINE = "offline";

const unsigned long DEBOUNCE_DELAY_MS = 50;
const unsigned long MQTT_RETRY_INTERVAL_MS = 5000;

struct Button {
  uint8_t pin;
  const char *objectId;
  const char *defaultName;
  int lastSteadyState;
  int lastFlickerableState;
  unsigned long lastDebounceTime;
};

// D3/D4/D8/D0 boot sirasinda ozel davranan pinler oldugu icin kullanilmadi.
Button buttons[] = {
    {D1, "buton_1", "Buton 1", HIGH, HIGH, 0},
    {D2, "buton_2", "Buton 2", HIGH, HIGH, 0},
    {D5, "buton_3", "Buton 3", HIGH, HIGH, 0},
    {D6, "buton_4", "Buton 4", HIGH, HIGH, 0},
};
const size_t BUTTON_COUNT = sizeof(buttons) / sizeof(buttons[0]);

WiFiClient espClient;
PubSubClient mqttClient(espClient);

const unsigned long WIFI_CONNECT_TIMEOUT_MS = 15000;

bool wifiConnecting = false;
unsigned long wifiAttemptStart = 0;
bool wifiWasConnected = false;
unsigned long lastMqttAttempt = 0;

String eventTopic(const Button &btn) {
  return String(DEVICE_ID) + "/" + btn.objectId + "/event";
}

String discoveryTopic(const Button &btn) {
  return String("homeassistant/event/") + DEVICE_ID + "/" + btn.objectId + "/config";
}

const char *wifiStatusToString(wl_status_t status) {
  switch (status) {
    case WL_IDLE_STATUS: return "IDLE";
    case WL_NO_SSID_AVAIL: return "SSID_BULUNAMADI (ag 2.4GHz mi, isim dogru mu, sinyal var mi?)";
    case WL_CONNECT_FAILED: return "BAGLANTI_HATASI (sifre yanlis olabilir)";
    case WL_CONNECTION_LOST: return "BAGLANTI_KOPTU";
    case WL_DISCONNECTED: return "BAGLI_DEGIL";
    default: return "BILINMEYEN";
  }
}

// ESP8266 baglanti denemesi devam ederken WiFi.begin() tekrar cagrilirsa
// baglanma sureci yeniden baslar; bu yuzden sabit bir zaman asimina kadar bekleniyor.
void connectWifi() {
  if (WiFi.status() == WL_CONNECTED) {
    if (!wifiWasConnected) {
      Serial.printf("WiFi baglandi. IP: %s\n", WiFi.localIP().toString().c_str());
      wifiWasConnected = true;
    }
    wifiConnecting = false;
    return;
  }
  wifiWasConnected = false;

  if (!wifiConnecting) {
    Serial.printf("WiFi baglaniliyor: %s\n", WIFI_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    wifiConnecting = true;
    wifiAttemptStart = millis();
  } else if (millis() - wifiAttemptStart > WIFI_CONNECT_TIMEOUT_MS) {
    Serial.printf("WiFi baglanamadi (durum: %s), tekrar deneniyor...\n", wifiStatusToString(WiFi.status()));
    wifiConnecting = false;
  }
}

void publishDiscovery(const Button &btn) {
  DynamicJsonDocument doc(768);
  doc["name"] = btn.defaultName;
  doc["unique_id"] = String(DEVICE_ID) + "_" + btn.objectId;
  doc["state_topic"] = eventTopic(btn);
  doc["device_class"] = "button";
  doc["availability_topic"] = AVAILABILITY_TOPIC;
  doc["payload_available"] = PAYLOAD_ONLINE;
  doc["payload_not_available"] = PAYLOAD_OFFLINE;
  doc["event_types"].to<JsonArray>().add("pressed");

  JsonObject device = doc["device"].to<JsonObject>();
  device["identifiers"].to<JsonArray>().add(DEVICE_ID);
  device["name"] = DEVICE_NAME;
  device["manufacturer"] = "3BFAB";
  device["model"] = "Wemos D1 Mini";
  device["sw_version"] = "1.0";

  String payload;
  serializeJson(doc, payload);
  mqttClient.publish(discoveryTopic(btn).c_str(), payload.c_str(), true);
}

void publishAllDiscovery() {
  for (size_t i = 0; i < BUTTON_COUNT; i++) {
    publishDiscovery(buttons[i]);
  }
}

void connectMqtt() {
  if (mqttClient.connected()) return;
  if (millis() - lastMqttAttempt < MQTT_RETRY_INTERVAL_MS) return;
  lastMqttAttempt = millis();

  Serial.println("MQTT baglaniliyor...");
  String clientId = String(DEVICE_ID) + "-" + String(ESP.getChipId(), HEX);

  bool ok = mqttClient.connect(clientId.c_str(), MQTT_USER, MQTT_PASSWORD,
                                AVAILABILITY_TOPIC, 0, true, PAYLOAD_OFFLINE);

  if (ok) {
    Serial.println("MQTT baglandi.");
    mqttClient.publish(AVAILABILITY_TOPIC, PAYLOAD_ONLINE, true);
    publishAllDiscovery();
  } else {
    Serial.printf("MQTT baglanti hatasi, rc=%d\n", mqttClient.state());
  }
}

void publishButtonPressed(const Button &btn) {
  Serial.printf("%s basildi\n", btn.defaultName);
  StaticJsonDocument<64> doc;
  doc["event_type"] = "pressed";
  String payload;
  serializeJson(doc, payload);
  mqttClient.publish(eventTopic(btn).c_str(), payload.c_str());
}

void checkButtons() {
  unsigned long now = millis();
  for (size_t i = 0; i < BUTTON_COUNT; i++) {
    Button &btn = buttons[i];
    int reading = digitalRead(btn.pin);

    if (reading != btn.lastFlickerableState) {
      btn.lastDebounceTime = now;
      btn.lastFlickerableState = reading;
    }

    if ((now - btn.lastDebounceTime) > DEBOUNCE_DELAY_MS) {
      if (btn.lastSteadyState == HIGH && reading == LOW) {
        publishButtonPressed(btn);
      }
      btn.lastSteadyState = reading;
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);

  for (size_t i = 0; i < BUTTON_COUNT; i++) {
    pinMode(buttons[i].pin, INPUT_PULLUP);
  }

  mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
  mqttClient.setBufferSize(1024); // HA discovery JSON'u varsayilan 256 byte tampona sigmaz

  connectWifi();
}

void loop() {
  connectWifi();

  if (WiFi.status() == WL_CONNECTED) {
    connectMqtt();
    if (mqttClient.connected()) {
      mqttClient.loop();
    }
  }

  checkButtons();
}
