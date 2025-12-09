#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include "DHT.h"
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// === CONFIG ===
const char* ssid = "POCO";
const char* wifi_pass = "57575757";
const char* mqtt_server = "x2.revolusi-it.com"; // broker MQTT
const uint16_t mqtt_port = 1883; // MQTT TCP biasa
const char* mqtt_user = "usm";
const char* mqtt_pass = "usmjaya25";

const char* mqtt_topic = "iot/G.231.23.0031";
const char* NIM_MHS = "G.231.23.0031"; // ganti dengan NIM mahasiswa

// DHT
#define DHTPIN D5        // ganti pin sesuai wiring (GPIO)
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// === LCD ===
LiquidCrystal_I2C lcd(0x27, 16, 2);  
// Jika tidak tampil, coba 0x3F

// LED PIN
#define LED_D6 D6
#define LED_D7 D7
#define LED_D8 D8

// WiFi & MQTT client
WiFiClient espClient;
PubSubClient client(espClient);

unsigned long lastMsg = 0;
// const unsigned long publishInterval = 5000; // ms
const unsigned long publishInterval = 1000; // ms

// === FUNGSI KONTROL LED ===
void executeLED(String pin, int val) {
  if (pin == "D6") digitalWrite(LED_D6, val);
  if (pin == "D7") digitalWrite(LED_D7, val);
  if (pin == "D8") digitalWrite(LED_D8, val);
}

// === CALLBACK MQTT (membaca pesan dari web) ===
void callback(char* topic, byte* payload, unsigned int length) {
  Serial.print("MQTT Message: ");
  payload[length] = '\0';
  Serial.println((char*)payload);

  // Parse JSON: {"led":"D4","value":1}
  String msg = String((char*)payload);

  int ledIndex = msg.indexOf("\"led\":\"");
  int valueIndex = msg.indexOf("\"value\":");

  if (ledIndex == -1 || valueIndex == -1) return;

  String led_pin = msg.substring(ledIndex + 7, msg.indexOf("\"", ledIndex + 7));
  int led_value = msg.substring(valueIndex + 8).toInt();

  Serial.print("LED Command: ");
  Serial.print(led_pin);
  Serial.print(" -> ");
  Serial.println(led_value);

  executeLED(led_pin, led_value);
}

void setup_wifi() {
  delay(10);
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(ssid);

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, wifi_pass);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.print("WiFi connected. IP: ");
  Serial.println(WiFi.localIP());
}

void reconnect() {
  // Loop until we're reconnected
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    // Create a client ID
    String clientId = "ESP8266Client-";
    clientId += String(random(0xffff), HEX);
    if (client.connect(clientId.c_str(), mqtt_user, mqtt_pass)) {
      Serial.println("connected");
      // (optional) subscribe jika ESP8266 juga perlu subscribe
      // client.subscribe("some/topic");

      // WAJIB! agar ESP bisa menerima perintah LED
      client.subscribe(mqtt_topic);  
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" try again in 2 seconds");
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  dht.begin();

  Wire.begin(D2, D1); // SDA = D2, SCL = D1

  lcd.init();     
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("IoT Ready...");

  // LED OUTPUT
  pinMode(LED_D6, OUTPUT);
  pinMode(LED_D7, OUTPUT);
  pinMode(LED_D8, OUTPUT);
  digitalWrite(LED_D6, LOW);
  digitalWrite(LED_D7, LOW);
  digitalWrite(LED_D8, LOW);

  setup_wifi();
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);

  delay(1500);
  lcd.clear();
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  unsigned long now = millis();
  if (now - lastMsg > publishInterval) {
    lastMsg = now;

    float h = dht.readHumidity();
    float t = dht.readTemperature(); // Celsius

    // Check if any reads failed
    if (isnan(h) || isnan(t)) {
      Serial.println("Failed to read from DHT sensor!");
      return;
    }

    // Tampilkan ke LCD
    lcd.setCursor(0, 0);
    lcd.print("Suhu : ");
    lcd.print(t);
    lcd.print("C   "); // extra space to clear char

    lcd.setCursor(0, 1);
    lcd.print("Lemb : ");
    lcd.print(h);
    lcd.print("%   ");

    // Build JSON payload: {"nim":"nim_mhs","t":suhu,"h":kelembaban}
    char payload[100];
    // t and h as numbers (with one decimal)
    snprintf(payload, sizeof(payload), "{\"nim\":\"%s\",\"t\":%.1f,\"h\":%.1f}", NIM_MHS, t, h);

    Serial.print("Publishing payload: ");
    Serial.println(payload);

    boolean ok = client.publish(mqtt_topic, payload);
    if (!ok) {
      Serial.println("Publish failed");
    }
  }
}