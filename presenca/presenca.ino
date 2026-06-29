#include "../credenciais.h"

#include <WiFi.h>
#include <WiFiClient.h>
#include <PubSubClient.h>
#include <string>

#include "esp_wifi.h"
#include "esp_eap_client.h"


WiFiClient wifi_client;
PubSubClient mqtt_client(wifi_client);

const int WIFI_TIMEOUT = 10000;
const int MQTT_TIMEOUT = 5000;

const int pir_pin = 18;
const int led_pin = 2;

unsigned long lastMQTTReconnect = 0;


void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;

  Serial.println("Conectando a " + String(WIFI_SSID) + "...");

  WiFi.disconnect(true, true);
  delay(1000);

  WiFi.mode(WIFI_STA);

  wifi_config_t wifi_config = {};

  strcpy((char*)wifi_config.sta.ssid, WIFI_SSID);

  esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
  esp_eap_client_set_identity((const uint8_t*) EAP_IDENTITY, strlen(EAP_IDENTITY));
  esp_eap_client_set_username((const uint8_t*) EAP_USERNAME, strlen(EAP_USERNAME));
  esp_eap_client_set_password((const uint8_t*) EAP_PASSWORD, strlen(EAP_PASSWORD));

  esp_wifi_sta_enterprise_enable();

  esp_wifi_start();

  WiFi.begin();

  unsigned long startMillis = millis();

  while ((WiFi.status() != WL_CONNECTED) && (millis() - startMillis < WIFI_TIMEOUT)) {
    Serial.print(".");
    delay(500);
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println();
    Serial.println("WiFi conectado!");

    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
  }
  else {
    Serial.println();
    Serial.println("Falha ao conectar no eduroam");
  }
}

void connectMQTT() {
  if (mqtt_client.connected()) return;
 
  Serial.print("Conectando ao broker MQTT...");
  if (mqtt_client.connect(MQTT_CLIENT_PRESENCA, MQTT_USERNAME, MQTT_PASSWORD)) {
    Serial.println("Conectado!");
  } else {
    Serial.println("Falha na conexão ao broker: Estado=" + String(mqtt_client.state()));
  }
}


void setup() {
  Serial.begin(115200);

  pinMode(pir_pin, INPUT);
  pinMode(led_pin, OUTPUT);

  connectWiFi();
  mqtt_client.setServer(MQTT_BROKER, MQTT_PORT);

  delay(2000);
}


void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
    delay(500); // Pequeno atraso para estabilizar
  }

  if (!mqtt_client.connected()) {
    unsigned long currentTime = millis();
    if (currentTime - lastMQTTReconnect > MQTT_TIMEOUT) {
      lastMQTTReconnect = currentTime;
      connectMQTT();
    }
  }
  

  // checa se há atividade a cada 1 segundo por 5 segundos, depois envia ao broker
  bool detected = false;
  
  for (int i = 0; i < 5; i++) {
    int state = digitalRead(pir_pin);
    digitalWrite(led_pin, state);
    
    if (state == HIGH) detected = true;
    
    mqtt_client.loop(); // Mantém a conexão MQTT

    Serial.println("Detectou...");

    delay(1000);
  }
  
  int value = detected ? 1 : 0;
 
  if(mqtt_client.connected()) {
    mqtt_client.publish(MQTT_TOPIC_PRESENCA, String(value).c_str());
    mqtt_client.loop(); // Mantém a conexão MQTT
    Serial.println("Enviou...");
  }
}
