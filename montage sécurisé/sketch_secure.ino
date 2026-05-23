#include <WiFi.h>
#include <PubSubClient.h>
#include <WiFiClientSecure.h>
#include <esp_task_wdt.h>

// ========== WIFI ==========
const char* ssid = "Wokwi-GUEST";
const char* password = "";

// ========== EMQX ==========
const char* mqtt_server = "o228e706.ala.eu-central-1.emqxsl.com";
const int mqtt_port = 8883;
const char* mqtt_username = "esp32_pir";
const char* mqtt_password = "secure_password_123";
const char* mqtt_client_id = "ESP32_PIR_Group4";

// ========== TOPICS ==========
const char* motion_topic = "securehome/motion/alert";
const char* status_topic = "securehome/esp32/status";

// ========== PINS ==========
const int PIR_SENSOR_PIN = 14;
const int RED_LED_PIN = 2;
const int GREEN_LED_PIN = 4;

WiFiClientSecure espClient;
PubSubClient client(espClient);

unsigned long lastMotionTime = 0;
const unsigned long debounceDelay = 1000;

void setup() {
  Serial.begin(115200);
  Serial.println("\n=== ESP32 PIR - EMQX Cloud ===");

  // ========== INIT WATCHDOG (API v3.x) ==========
  esp_task_wdt_config_t wdt_config = {
    .timeout_ms = 30000,
    .idle_core_mask = 0,
    .trigger_panic = true
  };
  esp_task_wdt_init(&wdt_config);
  esp_task_wdt_add(NULL);
  Serial.println("🐕 Watchdog initialisé (30s timeout)");

  pinMode(PIR_SENSOR_PIN, INPUT);
  pinMode(RED_LED_PIN, OUTPUT);
  pinMode(GREEN_LED_PIN, OUTPUT);

  digitalWrite(RED_LED_PIN, LOW);
  digitalWrite(GREEN_LED_PIN, LOW);

  espClient.setInsecure();

  connectWiFi();
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);
}

void connectWiFi() {
  Serial.print("WiFi connection");
  WiFi.begin(ssid, password);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 40) {
    delay(500);
    Serial.print(".");
    attempts++;
    esp_task_wdt_reset();
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n✅ WiFi OK!");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
    digitalWrite(GREEN_LED_PIN, HIGH);
  } else {
    Serial.println("\n❌ WiFi FAILED");
  }
}

void callback(char* topic, byte* payload, unsigned int length) {
  Serial.print("Message recu: ");
  Serial.println(topic);
}

void reconnectMQTT() {
  int attempts = 0;
  while (!client.connected() && attempts < 10) {
    Serial.print("Connexion EMQX...");
    esp_task_wdt_reset();

    // ========== LWT (Last Will Testament) ==========
    const char* will_msg = "{\"device\":\"esp32-pir\",\"status\":\"offline\",\"reason\":\"unexpected\"}";

    if (client.connect(mqtt_client_id, mqtt_username, mqtt_password,
                       status_topic, 1, false, will_msg)) {
      Serial.println("✅ Connecté!");
      Serial.println("📋 LWT enregistré — offline publié si déconnexion brutale");
      client.subscribe("securehome/esp32/cmd");
      sendStatus("online");
    } else {
      Serial.print("❌ Erreur, rc=");
      Serial.print(client.state());
      Serial.println(" - Retry dans 3s");
      attempts++;
      for (int i = 0; i < 6; i++) {
        delay(500);
        esp_task_wdt_reset();
      }
    }
  }

  if (!client.connected()) {
    Serial.println("💀 Impossible de se connecter - Watchdog reset forcé");
  }
}

void sendStatus(const char* status) {
  char json[100];
  snprintf(json, sizeof(json),
    "{\"device\":\"esp32-pir\",\"status\":\"%s\"}", status);
  client.publish(status_topic, json);
}

void sendMotion() {
  char json[150];
  snprintf(json, sizeof(json),
    "{\"detected\":true,\"sensor\":\"pir-01\",\"device\":\"esp32-group4\"}");

  if (client.publish(motion_topic, json)) {
    Serial.println("🔴 MOUVEMENT DETECTE!");
    digitalWrite(RED_LED_PIN, HIGH);
    delay(500);
    digitalWrite(RED_LED_PIN, LOW);
  }
}

void loop() {
  esp_task_wdt_reset();

  if (!client.connected()) {
    reconnectMQTT();
  }
  client.loop();

  if (digitalRead(PIR_SENSOR_PIN) == HIGH) {
    if (millis() - lastMotionTime > debounceDelay) {
      sendMotion();
      lastMotionTime = millis();
    }
  }

  delay(200);
}