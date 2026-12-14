#include <WiFi.h>
#include <PubSubClient.h>

// =================================================
// WIFI
// =================================================
const char* ssid = "Maddy's_POCOM8";
const char* password = "123456789";

// =================================================
// MQTT
// =================================================
const char* mqtt_server = "broker.emqx.io";

// Topics from your existing Shelf 1 ESP
const char* weight_topic = "smartshelf/shelf1/weight";
const char* status_topic = "smartshelf/shelf1/stock_status";

WiFiClient espClient;
PubSubClient client(espClient);


// =================================================
// VARIABLES
// =================================================
float shelfWeight = 0.0;
String stockStatus = "UNKNOWN";


// =================================================
// WIFI CONNECTION
// =================================================
void setup_wifi() {

  Serial.println();
  Serial.print("Connecting to WiFi");

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi Connected!");

  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
}


// =================================================
// MQTT CALLBACK
// =================================================
void callback(char* topic, byte* payload, unsigned int length) {

  String message = "";

  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }

  Serial.println();
  Serial.println("--------------------------------------");

  // =================================================
  // WEIGHT MESSAGE
  // =================================================
  if (String(topic) == weight_topic) {

    shelfWeight = message.toFloat();

    Serial.print("Shelf 1 Weight: ");
    Serial.print(shelfWeight);
    Serial.println(" g");
  }


  // =================================================
  // STOCK STATUS MESSAGE
  // =================================================
  else if (String(topic) == status_topic) {

    stockStatus = message;

    stockStatus.trim();
    stockStatus.toUpperCase();

    Serial.print("Shelf 1 Status: ");
    Serial.println(stockStatus);


    // =================================================
    // FULL
    // =================================================
    if (stockStatus == "FULL") {

      Serial.println("STATUS: FULL");
      Serial.println("ACTION: No restocking required.");

      
    }


    // =================================================
    // LOW
    // =================================================
    else if (stockStatus == "LOW") {

      Serial.println("STATUS: LOW");
      Serial.println("ACTION: Supplier notification required.");

    }


    // =================================================
    // EMPTY
    // =================================================
    else if (stockStatus == "EMPTY") {

      Serial.println("STATUS: EMPTY");
      Serial.println("ACTION: URGENT RESTOCK REQUIRED!");

    }


    // =================================================
    // UNKNOWN
    // =================================================
    else {

      Serial.println("Unknown stock status.");

    }
  }

  Serial.println("--------------------------------------");

  // =================================================
  // DISPLAY COMPLETE SUPPLIER INFORMATION
  // =================================================
  Serial.println();
  Serial.println("========== SUPPLIER CHAIN ==========");
  Serial.print("Shelf       : Shelf 1");
  Serial.println();
  Serial.print("Weight      : ");
  Serial.print(shelfWeight);
  Serial.println(" g");
  Serial.print("Stock Status: ");
  Serial.println(stockStatus);

  if (stockStatus == "LOW") {
    Serial.println("Notification: ⚠ LOW STOCK");
  }
  else if (stockStatus == "EMPTY") {
    Serial.println("Notification: 🚨 EMPTY - RESTOCK NOW");
  }
  else if (stockStatus == "FULL") {
    Serial.println("Notification: ✓ STOCK FULL");
  }

  Serial.println("====================================");
}


// =================================================
// MQTT RECONNECT
// =================================================
void reconnect() {

  while (!client.connected()) {

    Serial.print("Connecting to MQTT broker...");

    String clientID = "SupplierChainESP32-";
    clientID += String(random(0xffff), HEX);

    if (client.connect(clientID.c_str())) {

      Serial.println("CONNECTED!");

      // Subscribe to BOTH topics
      client.subscribe(weight_topic);
      client.subscribe(status_topic);

      Serial.println("Subscribed to:");
      Serial.println(weight_topic);
      Serial.println(status_topic);
    }

    else {

      Serial.print("FAILED, rc=");
      Serial.print(client.state());

      Serial.println(" - retrying in 2 seconds...");
      delay(2000);
    }
  }
}


// =================================================
// SETUP
// =================================================
void setup() {

  Serial.begin(115200);

  setup_wifi();

  client.setServer(mqtt_server, 1883);

  client.setCallback(callback);
}


// =================================================
// LOOP
// =================================================
void loop() {

  if (!client.connected()) {
    reconnect();
  }

  client.loop();
}