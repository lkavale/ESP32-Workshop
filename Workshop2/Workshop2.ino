#include "DHT.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "secrets.h"
#include <WiFiClientSecure.h>
#include <MQTTClient.h>
#include <ArduinoJson.h>
#include "WiFi.h"

#define SCREEN_WIDTH 128  // OLED display width px
#define SCREEN_HEIGHT 64  // OLED display height px
#define DHT_TYPE DHT22    // Using DHT11
#define DHT_PIN 4         // DHT22 on PIN 4
#define LED_PIN 3         // To GND
#define LCD_ADDRESS 0x3C  // I2C LCD 128x64 address

WiFiClientSecure net = WiFiClientSecure();
MQTTClient client = MQTTClient(256);
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
DHT dht(DHT_PIN, DHT_TYPE); 

int lastSend = 30000;

void setup() {
  Serial.begin(9600);
  Serial.println("Powered ON");

  Serial.printf("PIN %d as output, to high\r\n", LED_PIN);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW); // LED off

  Serial.printf("PIN %d as output, to low\r\n", DHT_PIN);
  pinMode(DHT_PIN, INPUT);
  dht.begin(); 

  Serial.printf("Check SSD1306 LCD screen presence address 0x%02X\r\n", LCD_ADDRESS);
  if(!display.begin(SSD1306_SWITCHCAPVCC, LCD_ADDRESS))
  { 
    Serial.println("SSD1306 LCD screen not found");
    for(;;);
  }
  Serial.printf("SSD1306 LCD screen found");
  
  display.clearDisplay(); // Clear LCD
  display.display();

  Serial.println("Setup completed");

  display.clearDisplay();

  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(0, 10);

  display.print("Wi-fi: connecting");
  display.display();

  connectAWS();
}

void loop() {
  client.loop();

  if (millis() - lastSend > 30000) {
    lastSend = millis();

    Serial.println("AcquireAndDisplay: Read DHT data");
    float temperature = dht.readTemperature(); // Read temperature
    float humidity = dht.readHumidity(); // Read humidity 
    Serial.printf("AcquireAndDisplay: T=%f °C, H=%f %\r\n", temperature, humidity);

    display.clearDisplay();

    display.setTextSize(1);
    display.setTextColor(WHITE);
    display.setCursor(0, 10);

    display.print("Wi-fi: ");
    display.println(WiFi.status() == WL_CONNECTED ? "connected" : "disconnected");
    display.println("Temperature: " + String(temperature, 2) + " C");
    display.println("Humidity: " + String(humidity, 2) + " %");

    display.display();

    Serial.println("AcquireAndDisplay: LCD refreshed");

    sendaData(temperature, humidity);
  }
}

void connectAWS()
{
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.println("Connecting to Wi-Fi");

  while (WiFi.status() != WL_CONNECTED){
    delay(500);
    Serial.print(".");
  }

  // Configure WiFiClientSecure to use the AWS IoT device credentials
  net.setCACert(AWS_CERT_CA);
  net.setCertificate(AWS_CERT_CRT);
  net.setPrivateKey(AWS_CERT_PRIVATE);

  // Connect to the MQTT broker on the AWS endpoint we defined earlier
  client.begin(AWS_IOT_ENDPOINT, 8883, net);

  // Create a message handler
  client.onMessage(messageHandler);

  Serial.print("Connecting to AWS IOT");

  while (!client.connect(THINGNAME)) {
    Serial.print(".");
    delay(500);
  }

  if(!client.connected()){
    Serial.println("AWS IoT Timeout!");
    return;
  }

  // Subscribe to a topic
  client.subscribe("/workshop/led1");

  Serial.println("AWS IoT Connected!");
}

void sendaData(float temperature, float humidity)
{
  Serial.println("Sending measurement to MQTT");

  // JSON document
  StaticJsonDocument<200> doc;
  doc["location"] = "office";

  // Temperature
  JsonObject temperatureJson = doc.createNestedObject("temperature");
  temperatureJson["value"] = String(temperature, 2);
  temperatureJson["unit"] = "C";

  // Humidity
  JsonObject humidityJson = doc.createNestedObject("humidity");
  humidityJson["value"] = String(humidity, 2);
  humidityJson["unit"] = "%";

  String payload;
  serializeJson(doc, payload);

  // Publish serialized message
  client.publish("/workshop/sensor", payload.c_str());

  Serial.println("Measurement sent to MQTT");
}

void messageHandler(String &topic, String &payload) {
  if(topic.equals("/workshop/led1"))
  {
    Serial.println("Received control data:" + payload);

    if (payload.equalsIgnoreCase("true"))
    {
      Serial.println("LED on");
      digitalWrite(LED_PIN, HIGH);
    }

    if (payload.equalsIgnoreCase("false"))
    {
      Serial.println("LED off");
      digitalWrite(LED_PIN, LOW);
    }
  }
}
