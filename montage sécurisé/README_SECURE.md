# 🔒 SecureHome IoT — Secure Configuration (EMQX Cloud)

> This is the **hardened version** of the SecureHome IoT PIR system. It addresses all vulnerabilities identified in the vulnerable HiveMQ configuration through a multi-layer defence approach.

---

## 📋 Overview

The secure version migrates from HiveMQ Public to **EMQX Cloud Serverless** — a private, dedicated MQTT broker with enforced TLS, mandatory authentication, ACL per topic, and rate limiting. Additional security layers are implemented at the ESP32 firmware level and Node-RED flow level.

---

## 🔧 Hardware Components

| Component | Pin | Role |
|-----------|-----|------|
| ESP32 DevKit v1 | — | Main microcontroller |
| PIR Motion Sensor | D14 (OUT), 3V3, GND | Motion detection |
| Red LED + 220Ω resistor | D2 | Motion alert indicator |
| Green LED + 220Ω resistor | D4 | System status indicator |

**Wiring:**
```
ESP32 3V3  → PIR VCC
ESP32 GND  → PIR GND
ESP32 D14  → PIR OUT
ESP32 D2   → 220Ω → Red LED → GND
ESP32 D4   → 220Ω → Green LED → GND
```

---

## 📁 Files

```
secure/
├── sketch.ino          # Arduino code for ESP32 (secured)
├── diagram.json        # Wokwi circuit diagram
└── flow.json           # Node-RED secure flow (EMQX Cloud)
```

---

## ⚙️ EMQX Cloud Configuration

| Parameter | Value |
|-----------|-------|
| Broker | `o228e706.ala.eu-central-1.emqxsl.com` |
| Port MQTT TLS | `8883` |
| Port WebSocket TLS | `8084` |
| Port 1883 | ❌ Filtered (firewall blocked) |
| Authentication | ✅ Username + Password required |
| TLS | ✅ Enforced — no plaintext allowed |
| Max Sessions | 1,000 |
| Max TPS | 1,000 msg/sec |

---

## 📦 Libraries Used

```cpp
#include <WiFi.h>            // WiFi connectivity
#include <PubSubClient.h>    // MQTT client
#include <WiFiClientSecure.h> // TLS/SSL encrypted connection
#include <esp_task_wdt.h>    // Hardware watchdog timer
```

> `WiFiClientSecure` replaces plain `WiFiClient` — all traffic is encrypted over TLS.

---

## 🔐 Security Layers Implemented

### Layer 1 — Transport (TLS)
```cpp
WiFiClientSecure espClient;  // Encrypted connection
const int mqtt_port = 8883;  // TLS port only
espClient.setInsecure();     // TLS active (cert validation optional for test)
```
All data is encrypted in transit. Port 1883 is firewall-blocked by EMQX.

### Layer 2 — Authentication
```cpp
const char* mqtt_username = "esp32_pir";
const char* mqtt_password = "secure_password_123";
client.connect(mqtt_client_id, mqtt_username, mqtt_password, ...);
```
Anonymous connections are refused. Wrong credentials = immediate rejection.

### Layer 3 — Last Will Testament (LWT)
```cpp
const char* will_msg = "{\"device\":\"esp32-pir\",\"status\":\"offline\",\"reason\":\"unexpected\"}";
client.connect(mqtt_client_id, mqtt_username, mqtt_password,
               status_topic, 1, false, will_msg);
```
If the ESP32 disconnects brutally, EMQX automatically publishes the offline status. The dashboard updates immediately.

### Layer 4 — Watchdog (30 seconds)
```cpp
esp_task_wdt_config_t wdt_config = {
  .timeout_ms = 30000,
  .trigger_panic = true
};
esp_task_wdt_init(&wdt_config);
esp_task_wdt_add(NULL);
```
If the firmware freezes for more than 30 seconds, the ESP32 reboots automatically.

### Layer 5 — Debounce (1 second)
```cpp
const unsigned long debounceDelay = 1000;
if (millis() - lastMotionTime > debounceDelay) {
    sendMotion();
}
```
Maximum 1 message per second from the ESP32 itself — prevents self-flooding.

### Layer 6 — ACL Rules (EMQX Dashboard)

| Rule | Client | Action | Topic | Permission |
|------|--------|--------|-------|------------|
| 1 | `esp32_pir` | Publish | `securehome/motion/alert` | ✅ Allow |
| 2 | `esp32_pir` | Publish | `securehome/esp32/status` | ✅ Allow |
| 3 | `esp32_pir` | Subscribe | `securehome/esp32/cmd` | ✅ Allow |
| 4 | `node-red-securehome` | Subscribe | `securehome/motion/alert` | ✅ Allow |
| 5 | `node-red-securehome` | Subscribe | `securehome/esp32/status` | ✅ Allow |
| 6 | `node-red-securehome` | Publish | `securehome/esp32/cmd` | ✅ Allow |
| 7 | All Users | Publish | `#` | ❌ Deny |
| 8 | All Users | Subscribe | `#` | ❌ Deny |

### Layer 7 — Rate Limit (Node-RED)
```javascript
if (window.count > 10) {
    node.warn('⚠️ RATE LIMIT: ' + window.count + ' msg/s');
    return null; // message dropped
}
```
Maximum 10 messages per second accepted by Node-RED. Excess messages are silently dropped.

### Layer 8 — Payload Validation (Node-RED)
```javascript
if (!p.hasOwnProperty('detected') || p.detected !== true) return null;
if (!p.sensor || !p.device) return null;
if (JSON.stringify(p).length > 500) return null;
```
Messages missing required fields or exceeding 500 bytes are rejected before reaching the dashboard.

### Layer 9 — Burst Detection / DDoS Prevention (Node-RED)
```javascript
if (burst.count > 5) {
    // message goes to Anomaly section, NOT to normal history
    return [null, alertMsg];
}
```
More than 5 messages in 5 seconds triggers an anomaly alert. These messages appear in the **Anomalies Detected** section, not the normal alert history, making attacks clearly distinguishable from legitimate detections.

---

## 🚀 How to Run (Wokwi Simulation)

1. Open [Wokwi](https://wokwi.com)
2. Create a new ESP32 project
3. Upload `sketch.ino` and `diagram.json`
4. Start your EMQX deployment at [cloud.emqx.com](https://cloud.emqx.com)
5. Click **Start Simulation**
6. Green LED → connected and authenticated
7. Trigger PIR → Red LED flashes → signed message published to EMQX

---

## 🔴 Node-RED Setup

1. Install Node-RED: `npm install -g node-red`
2. Install dashboard via **Manage Palette → Install**: `node-red-dashboard`
3. Import `flow.json` via **Menu → Import**
4. Click **Deploy**
5. Open dashboard at `http://127.0.0.1:1880/ui`
6. Navigate to the **SecureHome IoT** tab

---

## ✅ Security Tests — All Attacks Blocked

### 1. Data Sniffing — ACL Wildcard Denied
```cmd
mosquitto_sub -h o228e706.ala.eu-central-1.emqxsl.com -p 8883 --insecure --tls-version tlsv1.2 -V mqttv311 -u esp32_pir -P secure_password_123 -t "#"
```
**Result:** `All subscription requests were denied.` ✅

### 2. Packet Sniffing — Anonymous Connection Refused
```cmd
mosquitto_sub -h o228e706.ala.eu-central-1.emqxsl.com -p 8883 --insecure --tls-version tlsv1.2 -V mqttv311 -t "securehome/#"
```
**Result:** `Connection Refused: bad user name or password` ✅

### 3. Wrong Credentials — Authentication Blocked
```cmd
mosquitto_pub -h o228e706.ala.eu-central-1.emqxsl.com -p 8883 --insecure --tls-version tlsv1.2 -V mqttv311 -u mauvais_user -P mauvais_password -t securehome/motion/alert -m "test"
```
**Result:** `Connection Refused: not authorised` ✅

### 4. DDoS Flood — Rate Limit + Burst Detection
```cmd
for /L %i in (1,1,20) do mosquitto_pub -h o228e706.ala.eu-central-1.emqxsl.com -p 8883 --insecure --tls-version tlsv1.2 -V mqttv311 -u esp32_pir -P secure_password_123 -t securehome/motion/alert -m "{\"detected\":true,\"sensor\":\"pir-01\",\"device\":\"esp32-group4\"}"
```
**Result:**
- First messages recorded as normal alerts ✅
- After threshold → anomaly section triggered ✅
- Messages beyond 10/s dropped by rate limit ✅
- Dashboard shows 🚨 in Anomalies Detected, NOT in normal history ✅

### 5. Unauthorised Topic — ACL Blocked
```cmd
mosquitto_pub -h o228e706.ala.eu-central-1.emqxsl.com -p 8883 --insecure --tls-version tlsv1.2 -V mqttv311 -u esp32_pir -P secure_password_123 -t securehome/admin/config -m "{\"hack\":true}"
```
**Result:** Message ignored by ACL. Node-RED debug: `❌ Payload invalide` ✅

### 6. Port Scan
```cmd
nmap -Pn -sV -p 1883,8083,8883,8084 o228e706.ala.eu-central-1.emqxsl.com
```
**Result:**
```
1883/tcp filtered  ✅ plaintext blocked
8083/tcp filtered  ✅ WS plaintext blocked
8883/tcp open ssl/mqtt  ✅ TLS only
8084/tcp open ssl  ✅ TLS WebSocket only
```

---

## 📊 Security Summary

| Protection | Status |
|-----------|--------|
| TLS encryption (port 8883) | ✅ Active |
| Plaintext ports (1883, 8083) | ✅ Firewall filtered |
| Authentication | ✅ Required |
| ACL per topic and client | ✅ Configured |
| Payload validation | ✅ Node-RED |
| Rate limit 10 msg/s | ✅ Node-RED |
| Burst/DDoS detection | ✅ Node-RED + dashboard alert |
| Last Will Testament | ✅ Firmware |
| Watchdog 30s | ✅ Firmware |
| Debounce 1s | ✅ Firmware |
| Global rate limit 1000 TPS | ✅ EMQX native |

---

## ⬅️ See Vulnerable Version

See [`README_VULNERABLE.md`](./README_VULNERABLE.md) for the unprotected baseline used to demonstrate attacks.
