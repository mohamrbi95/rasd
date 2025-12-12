#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// =======================
// إعدادات الشبكة
// =======================
const char* ssid     = "modd";
const char* password = "ner11111";

// =======================
// عناوين الـ API
// =======================
// تأكد أن هذا المسار هو نفس مسار ملفاتك على السيرفر
const char* trackUrl  = "http://192.168.169.181/R/api/track.php";
const char* getCmdUrl = "http://192.168.169.181/R/api/get_commands.php";
const char* ackCmdUrl = "http://192.168.169.181/R/api/ack_command.php";

String vehicleId = "CAR_ESP32_01";

// حالة المحرك (محاكاة)
bool engineEnabled = true;

// PIN للمحرك (محاكاة LED)
const int ENGINE_LED_PIN = 2;

// =======================
// الدوال الأساسية
// =======================
const int led_f=35;
const int led_r=32;
const int led_b=12;
const int led_b2=13;
const int control=23;
void setup() {
  Serial.begin(115200);
  delay(1000);
  pinMode(led_f,OUTPUT);
   digitalWrite(led_f, HIGH);
  pinMode(led_r,OUTPUT);
  digitalWrite(led_r, HIGH); 
  pinMode(led_b,OUTPUT);
  digitalWrite(led_b, HIGH);
  pinMode(led_b2,OUTPUT);
  digitalWrite(led_b2,HIGH);
  pinMode(ENGINE_LED_PIN, OUTPUT);
  digitalWrite(ENGINE_LED_PIN, HIGH);
  pinMode(control, OUTPUT);
  digitalWrite(control, HIGH); // محرك يعمل في البداية

  Serial.println("Connecting to WiFi...");
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());

  // عشان random السرعة
  randomSeed(analogRead(0));
}

void loop() {
  // تأكد من الاتصال
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected, retrying...");
    WiFi.begin(ssid, password);
    delay(2000);
    return;
  }

  // 1) فحص الأوامر من السيرفر
  checkForCommands();

  // 2) إرسال بيانات التتبع
  sendTrackingData();

  // 3) انتظر 5 ثواني
  delay(5000);
}

// =======================
// فحص الأوامر من get_commands.php
// =======================
void checkForCommands() {
  HTTPClient http;
  String url = String(getCmdUrl) + "?vehicle_id=" + vehicleId;

  http.begin(url);
  int httpCode = http.GET();

  if (httpCode > 0) {
    String payload = http.getString();
    Serial.print("Commands response: ");
    Serial.println(payload);

    payload.trim();
    // لو "null" أو فاضي تقريبا → لا يوجد أوامر
    if (payload == "null" || payload.length() < 5) {
      http.end();
      return;
    }

    StaticJsonDocument<256> doc;
    DeserializationError error = deserializeJson(doc, payload);
    if (error) {
      Serial.print("JSON parse error: ");
      Serial.println(error.c_str());
      http.end();
      return;
    }

    int    cmdId     = doc["id"];
    String cmdType   = doc["command_type"].as<String>();
    String cmdStatus = doc["status"].as<String>();

    if (cmdStatus == "pending") {
      Serial.print("Received command: ");
      Serial.println(cmdType);

      if (cmdType == "safe_stop") {
        engineEnabled = false;
        digitalWrite(ENGINE_LED_PIN, LOW);
        digitalWrite(control, LOW);
        digitalWrite(led_f, LOW);
        digitalWrite(led_r, LOW);
        digitalWrite(led_b, LOW);
        digitalWrite(led_b2,LOW);  // محرك موقوف (محاكاة فقط)
        ackCommand(cmdId, "done");
      } else if (cmdType == "resume") {
        engineEnabled = true;
        digitalWrite(ENGINE_LED_PIN, HIGH);
        digitalWrite(control, HIGH);
        digitalWrite(led_f, HIGH);
        digitalWrite(led_r, HIGH);
        digitalWrite(led_b, HIGH);
        digitalWrite(led_b2,HIGH); // محرك يعمل
        ackCommand(cmdId, "done");
      } else {
        Serial.println("Unknown command type (not handled).");
      }
    }

  } else {
    Serial.print("Error getting commands, HTTP code: ");
    Serial.println(httpCode);
  }

  http.end();
}

// =======================
// تأكيد تنفيذ الأمر إلى ack_command.php
// =======================
void ackCommand(int commandId, const String& status) {
  HTTPClient http;
  http.begin(ackCmdUrl);
  http.addHeader("Content-Type", "application/json");

  String json = "{";
  json += "\"command_id\":" + String(commandId) + ",";
  json += "\"status\":\"" + status + "\"";
  json += "}";

  int httpCode = http.POST(json);
  Serial.print("ACK command, HTTP code: ");
  Serial.println(httpCode);

  String response = http.getString();
  Serial.println("ACK response: " + response);

  http.end();
}

// =======================
// إرسال بيانات التتبع إلى track.php
// =======================
void sendTrackingData() {
  // إحداثيات تجريبية (الرياض مثلاً)
  float lat   = 24.7136;
  float lon   = 46.6753;

  float speed;
  String status;

  if (engineEnabled) {
    speed  = random(30, 100);   // سرعة عشوائية (محرك يعمل)
    status = "normal";
  } else {
    speed  = 0;
    status = "emergency";       // محاكاة حالة طوارئ/إيقاف
  }

  String payload = "{";
  payload += "\"vehicle_id\":\"" + vehicleId + "\",";
  payload += "\"lat\":" + String(lat, 6) + ",";
  payload += "\"lon\":" + String(lon, 6) + ",";
  payload += "\"speed\":" + String(speed, 2) + ",";
  payload += "\"status\":\"" + status + "\"";
  payload += "}";

  HTTPClient http;
  http.begin(trackUrl);
  http.addHeader("Content-Type", "application/json");

  int httpCode = http.POST(payload);

  Serial.print("Track POST payload: ");
  Serial.println(payload);
  Serial.print("Track HTTP code: ");
  Serial.println(httpCode);

  String response = http.getString();
  Serial.println("Track response: " + response);

  http.end();
}
