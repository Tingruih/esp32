#include <Arduino.h>
#include <BleKeyboard.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>

#include "index.h"

//Wi-Fi 
const char* ssid = "";
const char* password = "";

// 初始化元件
BleKeyboard bleKeyboard("Auto Monitor", "ESP32", 100);
WebServer server(80);
Preferences preferences;

// ===== 腳位與狀態設定 =====
const int trigPin = 5;
const int echoPin = 18;

// 動態參數 (將從 NVS 記憶體讀取)
int distanceThreshold_CM = 55;
unsigned long awayDelay_MS = 5000;
bool enableAutoWake = true;
bool enableAutoSleep = true;

const unsigned long SENSOR_INTERVAL_MS = 100;

bool isScreenOn = true; 
unsigned long lastSensorReadTime = 0;
unsigned long lastPersonDetectedTime = 0;
long currentDistance = 999;

// ===== API 後端路由處理 =====
void handleRoot() {
  server.send(200, "text/html", htmlPage);
}

void handleData() {
  String json = "{\"distance\": " + String(currentDistance) + "}";
  server.send(200, "application/json", json);
}

void handleSettings() {
  String json = "{\"enableAutoWake\": " + String(enableAutoWake ? "true" : "false") + 
                ", \"enableAutoSleep\": " + String(enableAutoSleep ? "true" : "false") + 
                ", \"distanceThreshold_CM\": " + String(distanceThreshold_CM) + 
                ", \"awayDelay_SEC\": " + String(awayDelay_MS / 1000) + "}";
  server.send(200, "application/json", json);
}

void handleToggle() {
  if (server.hasArg("type") && server.hasArg("state")) {
    String type = server.arg("type");
    bool state = (server.arg("state") == "1");

    if (type == "wake") {
      enableAutoWake = state;
      preferences.putBool("autoWake", enableAutoWake);
    } else if (type == "sleep") {
      enableAutoSleep = state;
      preferences.putBool("autoSleep", enableAutoSleep);
    }
    server.send(200, "text/plain", "OK");
  } else {
    server.send(400, "text/plain", "Bad Request");
  }
}

void handleConfig() {
  if (server.hasArg("dist") && server.hasArg("delay")) {
    int newDist = server.arg("dist").toInt();
    unsigned long newDelay = server.arg("delay").toInt() * 1000; 
    
    // 防呆處理與儲存
    if (newDist >= 10 && newDist <= 400) { 
      distanceThreshold_CM = newDist; 
      preferences.putInt("distThresh", distanceThreshold_CM);
    }
    if (newDelay >= 1000 && newDelay <= 60000) { 
      awayDelay_MS = newDelay; 
      preferences.putULong("delayMs", awayDelay_MS);
    }
    
    Serial.printf("Config Saved! Dist: %d cm, Delay: %lu ms\n", distanceThreshold_CM, awayDelay_MS);
    server.send(200, "text/plain", "OK");
  } else {
    server.send(400, "text/plain", "Bad Request");
  }
}

// ===== 控制系統與感測器函數 =====
void turnScreenOff() {
  if (bleKeyboard.isConnected()) {
    Serial.println("Action: Turning Screen OFF");
    bleKeyboard.press(KEY_LEFT_CTRL);
    bleKeyboard.press(KEY_LEFT_ALT); 
    bleKeyboard.press(KEY_LEFT_GUI); 
    bleKeyboard.press('p');
    delay(100);
    bleKeyboard.releaseAll();
    isScreenOn = false;
  }
}

void turnScreenOn() {
  if (bleKeyboard.isConnected()) {
    Serial.println("Action: Turning Screen ON");
    bleKeyboard.press(KEY_LEFT_SHIFT);
    delay(100);
    bleKeyboard.releaseAll();
    isScreenOn = true;
  }
}

long getDistance() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  
  long duration = pulseIn(echoPin, HIGH, 30000); 
  if (duration == 0) return 999; 
  return duration * 0.034 / 2;
}

void setup() {
  Serial.begin(115200);
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);

  // 初始化內部記憶體 NVS 並讀取設定
  preferences.begin("monitor", false);
  enableAutoWake = preferences.getBool("autoWake", true);
  enableAutoSleep = preferences.getBool("autoSleep", true);
  distanceThreshold_CM = preferences.getInt("distThresh", 55);
  awayDelay_MS = preferences.getULong("delayMs", 5000);

  // 連接 WiFi
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  Serial.print("\nConnecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected!");
  Serial.print("Web UI Address: http://");
  Serial.println(WiFi.localIP());

  // 註冊 WebServer 路由
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/data", HTTP_GET, handleData);
  server.on("/api/settings", HTTP_GET, handleSettings);
  server.on("/api/toggle", HTTP_GET, handleToggle);
  server.on("/api/config", HTTP_POST, handleConfig);
  server.begin();

  // 啟用藍牙
  bleKeyboard.begin();
  lastPersonDetectedTime = millis();
}

void loop() {
  server.handleClient(); 

  unsigned long currentMillis = millis();
  
  if (currentMillis - lastSensorReadTime >= SENSOR_INTERVAL_MS) {
    lastSensorReadTime = currentMillis;
    currentDistance = getDistance();
    
    // 將判定距離改為動態變數 distanceThreshold_CM
    if (currentDistance > 0 && currentDistance <= distanceThreshold_CM) {
      lastPersonDetectedTime = currentMillis;
      
      if (!isScreenOn && enableAutoWake) {
        Serial.printf("PERSON DETECTED (%ld cm). Waking screen.\n", currentDistance);
        turnScreenOn();
      }
    } else {
      // 將等待時間改為動態變數 awayDelay_MS
      if (isScreenOn && enableAutoSleep && (currentMillis - lastPersonDetectedTime >= awayDelay_MS)) {
        Serial.printf("NO ONE AROUND for %lu ms. Putting screen to sleep.\n", awayDelay_MS);
        turnScreenOff();
      }
    }
  }
}