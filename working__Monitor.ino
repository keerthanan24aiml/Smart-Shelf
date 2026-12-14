/*
   SMART SHELF – SHELF 1
   ESP32 + DHT11 + HX711 Load Cell + MQ135 + Reed Switch + Buzzer
*/

#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include "HX711.h"
#include <time.h> // Required for internet time (NTP)

// ============================================================
// WIFI CONFIGURATION
// ============================================================
const char* WIFI_SSID = "Maddy's_POCOM8";
const char* WIFI_PASSWORD = "123456789";

// ============================================================
// TIME CONFIGURATION (NTP)
// ============================================================
const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = 19800; // 19800 = IST (+5:30). Change if in a different timezone.
const int   daylightOffset_sec = 0;

// ============================================================
// MQTT CONFIGURATION
// ============================================================
const char* MQTT_BROKER = "broker.emqx.io";
const int MQTT_PORT = 1883;
const char* MQTT_USERNAME = "admin";
const char* MQTT_PASSWORD = "12345";
const char* MQTT_CLIENT_ID = "SmartShelf_ESP32_Shelf1_001";

// ============================================================
// GPIO PIN CONFIGURATION
// ============================================================
#define DHT_PIN 4
#define DHT_TYPE DHT11
#define HX711_DT 16
#define HX711_SCK 17
#define MQ135_PIN 34
#define REED_PIN 25
#define BUZZER_PIN 26

// ============================================================
// OBJECT INITIALIZATION
// ============================================================
DHT dht(DHT_PIN, DHT_TYPE);
HX711 scale;
WiFiClient espClient;
PubSubClient mqttClient(espClient);

// ============================================================
// LOAD CELL CONFIG
// ============================================================
const float CALIBRATION_FACTOR = 100000.0;
const float EMPTY_WEIGHT_THRESHOLD = 100.0;

// ============================================================
// TIMING VARIABLES
// ============================================================
unsigned long lastSensorPublish = 0;
unsigned long lastMQTTAttempt = 0;
unsigned long lastWiFiAttempt = 0;

const unsigned long SENSOR_INTERVAL = 5000;
const unsigned long MQTT_RETRY_INTERVAL = 5000;
const unsigned long WIFI_RETRY_INTERVAL = 10000;

// ============================================================
// SENSOR VARIABLES
// ============================================================
float temperature = 0.0;
float humidity = 0.0;
float weight = 0.0;

int mq135Raw = 0;
int mq135Baseline = 0;

bool doorOpen = false;
bool gasAlert = false;
bool doorAlert = false;
bool buzzerState = false;

// Expiry & Product Variables
time_t expiryTime = 0; // Stores the target expiry time
bool expiryAlert = false;
float daysRemaining = 0.0;
String productName = "None";

// ============================================================
// MQTT TOPICS
// ============================================================
#define TOPIC_TEMPERATURE     "smartshelf/shelf1/temperature"
#define TOPIC_HUMIDITY        "smartshelf/shelf1/humidity"
#define TOPIC_WEIGHT          "smartshelf/shelf1/weight"
#define TOPIC_STOCK_STATUS    "smartshelf/shelf1/stock_status"

#define TOPIC_MQ135_RAW       "smartshelf/shelf1/mq135_raw"
#define TOPIC_MQ135_BASELINE  "smartshelf/shelf1/mq135_baseline"
#define TOPIC_MQ135_ALERT     "smartshelf/shelf1/mq135_alert"

#define TOPIC_DOOR_STATUS     "smartshelf/shelf1/door_status"
#define TOPIC_DOOR_ALERT      "smartshelf/shelf1/door_alert"

#define TOPIC_BUZZER_STATUS   "smartshelf/shelf1/buzzer_status"
#define TOPIC_STATUS          "smartshelf/shelf1/status"

// New Expiry Topics
#define TOPIC_SET_EXPIRY        "smartshelf/shelf1/set_expiry"
#define TOPIC_EXPIRY_ALERT      "smartshelf/shelf1/expiry_alert"
#define TOPIC_DAYS_REMAINING    "smartshelf/shelf1/days_remaining"
#define TOPIC_SET_PRODUCT_NAME  "smartshelf/shelf1/set_product_name"
#define TOPIC_PRODUCT_NAME      "smartshelf/shelf1/product_name"

// ============================================================
// FUNCTION DECLARATIONS
// ============================================================
void connectWiFi();
void connectMQTT();
void publishSensorData();
void readDHTSensor();
void readWeightSensor();
void readMQ135Sensor();
void readReedSwitch();
void updateBuzzer();
void calibrateMQ135Baseline();
void checkExpiry();
void mqttCallback(char* topic, byte* payload, unsigned int length);

void publishFloat(const char* topic, float value);
void publishInt(const char* topic, int value);
void publishBool(const char* topic, bool value);
void publishText(const char* topic, const char* value);

// ============================================================
// SETUP
// ============================================================
void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n======================================");
  Serial.println(" SMART SHELF - SHELF 1");
  Serial.println("======================================");

  pinMode(REED_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  dht.begin();
  
  scale.begin(HX711_DT, HX711_SCK);
  delay(500); // Give HX711 time to stabilize
  scale.set_scale(CALIBRATION_FACTOR);
  Serial.println("[INFO] Taring load cell... MAKE SURE IT IS EMPTY");
  scale.tare();

  pinMode(MQ135_PIN, INPUT);
  Serial.println("[INFO] Initializing MQ135...");
  calibrateMQ135Baseline();

  connectWiFi();

  // Setup Internet Time (NTP)
  Serial.println("[INFO] Syncing time with NTP server...");
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  
  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setCallback(mqttCallback); // Enable MQTT receiving

  Serial.println("[INFO] Setup completed");
}

// ============================================================
// MAIN LOOP
// ============================================================
void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
  }

  if (WiFi.status() == WL_CONNECTED && !mqttClient.connected()) {
    unsigned long currentMillis = millis();
    if (currentMillis - lastMQTTAttempt >= MQTT_RETRY_INTERVAL) {
      lastMQTTAttempt = currentMillis;
      connectMQTT();
    }
  }

  mqttClient.loop();

  unsigned long currentMillis = millis();
  if (currentMillis - lastSensorPublish >= SENSOR_INTERVAL) {
    lastSensorPublish = currentMillis;

    Serial.println("\n---------- SENSOR UPDATE ----------");
    readDHTSensor();
    readWeightSensor();
    readMQ135Sensor();
    readReedSwitch();
    
    checkExpiry(); // Check if item is expiring
    updateBuzzer();
    publishSensorData();
    
    Serial.println("-----------------------------------");
  }
}

// ============================================================
// MQTT CALLBACK (RECEIVE MESSAGES)
// ============================================================
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String message = "";
  for (int i = 0; i < length; i++) {
    message += (char)payload[i];
  }

  Serial.print("[MQTT] Received on ");
  Serial.print(topic);
  Serial.print(": ");
  Serial.println(message);

  // 1. Check for Expiry Date
  if (String(topic) == TOPIC_SET_EXPIRY) {
    if (message == "CLEAR") {
      expiryTime = 0; // Clear the expiry
      expiryAlert = false;
      daysRemaining = 0.0;
      Serial.println("[EXPIRY] Expiry date cleared.");
    } 
    else {
      // Expecting format: YYYY-MM-DD
      int y, m, d;
      if (sscanf(message.c_str(), "%d-%d-%d", &y, &m, &d) == 3) {
        struct tm t = {0};
        t.tm_year = y - 1900;
        t.tm_mon = m - 1;
        t.tm_mday = d;
        expiryTime = mktime(&t);
        Serial.println("[EXPIRY] New expiry date set successfully!");
      } else {
        Serial.println("[EXPIRY] ERROR: Invalid date format. Use YYYY-MM-DD");
      }
    }
  }
  
  // 2. Check for Product Name
  else if (String(topic) == TOPIC_SET_PRODUCT_NAME) {
    if (message == "CLEAR") {
      productName = "None";
      Serial.println("[PRODUCT] Product name cleared.");
    } else {
      productName = message;
      Serial.print("[PRODUCT] Product name updated to: ");
      Serial.println(productName);
    }
  }
}

// ============================================================
// EXPIRY CHECK LOGIC
// ============================================================
void checkExpiry() {
  if (expiryTime == 0) {
    expiryAlert = false;
    daysRemaining = 0.0; // Reset when cleared
    return;
  }

  time_t now;
  time(&now);

  double secondsRemaining = difftime(expiryTime, now);
  
  // Save to the global variable
  daysRemaining = secondsRemaining / 86400.0; 

  Serial.print("[EXPIRY] Days remaining: ");
  Serial.println(daysRemaining, 1);

  if (secondsRemaining <= 86400) {
    expiryAlert = true;
    Serial.println("[EXPIRY] WARNING: Item is expiring within 24 hours!");
  } else {
    expiryAlert = false;
  }
} 

// ============================================================
// BUZZER CONTROL
// ============================================================
void updateBuzzer() {
  // Buzzer activates when door open, bad gas, OR expiry alert
  bool shouldBuzz = doorAlert || gasAlert || expiryAlert;

  if (shouldBuzz) {
    digitalWrite(BUZZER_PIN, HIGH);
    buzzerState = true;
    Serial.println("[BUZZER] ON");
  } else {
    digitalWrite(BUZZER_PIN, LOW);
    buzzerState = false;
    Serial.println("[BUZZER] OFF");
  }
}

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  unsigned long currentMillis = millis();
  if (currentMillis - lastWiFiAttempt < WIFI_RETRY_INTERVAL && lastWiFiAttempt != 0) return;
  lastWiFiAttempt = currentMillis;
  Serial.print("[WIFI] Connecting to: "); Serial.println(WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  unsigned long startAttemptTime = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < 10000) {
    delay(500); Serial.print(".");
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("[WIFI] Connected successfully");
  } else {
    Serial.println("[WIFI] Connection failed");
  }
}

void connectMQTT() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (mqttClient.connected()) return;
  Serial.println("[MQTT] Connecting...");
  if (mqttClient.connect(MQTT_CLIENT_ID, MQTT_USERNAME, MQTT_PASSWORD, TOPIC_STATUS, 0, true, "OFFLINE")) {
    Serial.println("[MQTT] Connected successfully");
    publishText(TOPIC_STATUS, "ONLINE");
    
    // IMPORTANT: Subscribe to the input topics upon connection!
    mqttClient.subscribe(TOPIC_SET_EXPIRY);
    mqttClient.subscribe(TOPIC_SET_PRODUCT_NAME);
  } else {
    Serial.print("[MQTT] Connection failed, rc=");
    Serial.println(mqttClient.state());
  }
}

void readDHTSensor() {
  float newHumidity = dht.readHumidity();
  float newTemperature = dht.readTemperature();
  if (!isnan(newHumidity) && !isnan(newTemperature)) {
    humidity = newHumidity;
    temperature = newTemperature;
  }
  Serial.print("[DHT11] Temp: "); Serial.print(temperature); Serial.println(" °C");
}

void readWeightSensor() {
  if (scale.is_ready()) {
    float newWeight = scale.get_units(5);
    if (newWeight < 0) newWeight = 0;
    weight = newWeight;
  }
  Serial.print("[HX711] Weight: "); Serial.print(weight, 2); Serial.println(" g");
}

void readMQ135Sensor() {
  mq135Raw = analogRead(MQ135_PIN);
  gasAlert = mq135Raw > (mq135Baseline + 300);
  Serial.print("[MQ135] Raw Value: "); Serial.println(mq135Raw);
}

void calibrateMQ135Baseline() {
  long total = 0;
  for (int i = 0; i < 20; i++) {
    total += analogRead(MQ135_PIN);
    delay(100);
  }
  mq135Baseline = total / 20;
}

void readReedSwitch() {
  doorOpen = (digitalRead(REED_PIN) == HIGH);
  doorAlert = doorOpen;
  Serial.println(doorOpen ? "[REED] Door OPEN" : "[REED] Door CLOSED");
}

String getStockStatus() {
  return (weight <= EMPTY_WEIGHT_THRESHOLD) ? "EMPTY" : "AVAILABLE";
}

void publishFloat(const char* topic, float value) {
  if (mqttClient.connected()) { char p[32]; dtostrf(value, 1, 2, p); mqttClient.publish(topic, p, true); }
}
void publishInt(const char* topic, int value) {
  if (mqttClient.connected()) { char p[16]; snprintf(p, sizeof(p), "%d", value); mqttClient.publish(topic, p, true); }
}
void publishBool(const char* topic, bool value) {
  if (mqttClient.connected()) { mqttClient.publish(topic, value ? "true" : "false", true); }
}
void publishText(const char* topic, const char* value) {
  if (mqttClient.connected()) { mqttClient.publish(topic, value, true); }
}

void publishSensorData() {
  if (!mqttClient.connected()) return;
  publishFloat(TOPIC_TEMPERATURE, temperature);
  publishFloat(TOPIC_HUMIDITY, humidity);
  publishFloat(TOPIC_WEIGHT, weight);
  publishText(TOPIC_STOCK_STATUS, getStockStatus().c_str());
  publishInt(TOPIC_MQ135_RAW, mq135Raw);
  publishInt(TOPIC_MQ135_BASELINE, mq135Baseline);
  publishBool(TOPIC_MQ135_ALERT, gasAlert);
  publishBool(TOPIC_DOOR_STATUS, doorOpen);
  publishBool(TOPIC_DOOR_ALERT, doorAlert);
  publishBool(TOPIC_BUZZER_STATUS, buzzerState);
  
  // Publish expiry alert status, days remaining, and product name
  publishBool(TOPIC_EXPIRY_ALERT, expiryAlert);
  publishFloat(TOPIC_DAYS_REMAINING, daysRemaining);
  publishText(TOPIC_PRODUCT_NAME, productName.c_str());
}