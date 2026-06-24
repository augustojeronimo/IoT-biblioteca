#include "../credenciais.h"

#include <WiFi.h>
#include <WiFiClient.h>
#include <PubSubClient.h>

#include "esp_wifi.h"
#include "esp_eap_client.h"


WiFiClient wifi_client;
PubSubClient mqtt_client(wifi_client);

const int WIFI_TIMEOUT = 10000;
const int MQTT_TIMEOUT = 5000;

const int pir_pin = 18;
const int led_pin = 2;

unsigned long lastMQTTReconnect = 0;
unsigned long lastPublish = 0;


void connectWiFi() {

  if (WiFi.status() == WL_CONNECTED)
    return;

  Serial.println("Conectando ao eduroam...");

  WiFi.disconnect(true, true);
  delay(1000);

  WiFi.mode(WIFI_STA);

  wifi_config_t wifi_config = {};

  strcpy((char*)wifi_config.sta.ssid, WIFI_SSID);

  esp_wifi_set_config(WIFI_IF_STA, &wifi_config);

  esp_eap_client_set_identity(
      (const uint8_t *)EAP_IDENTITY,
      strlen(EAP_IDENTITY));

  esp_eap_client_set_username(
      (const uint8_t *)EAP_USERNAME,
      strlen(EAP_USERNAME));

  esp_eap_client_set_password(
      (const uint8_t *)EAP_PASSWORD,
      strlen(EAP_PASSWORD));

  esp_wifi_sta_enterprise_enable();

  esp_wifi_start();

  WiFi.begin();

  unsigned long startMillis = millis();

  while (WiFi.status() != WL_CONNECTED &&
         millis() - startMillis < WIFI_TIMEOUT) {

    Serial.print(".");
    delay(500);
  }

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println();
    Serial.println("WiFi conectado!");

    Serial.print("IP: ");
    Serial.println(WiFi.localIP());

  } else {

    Serial.println();
    Serial.println("Falha ao conectar no eduroam");
  }
}

void connectMQTT() {
  if (mqtt_client.connected()) return;  // Já conectado
 
  Serial.print("Conectando ao broker MQTT...");
  if (mqtt_client.connect(MQTT_CLIENT_PRESENCA, MQTT_USERNAME, MQTT_PASSWORD)) {
    Serial.println("Conectado!");
  } else {
    Serial.println("Falha na conexão ao broker: Estado=" + String(mqtt_client.state()));
  }
}


void setup() {
  // put your setup code here, to run once:
  Serial.begin(115200);


  pinMode(pir_pin, INPUT);
  pinMode(led_pin, OUTPUT);


  connectWiFi();
  mqtt_client.setServer(MQTT_BROKER, MQTT_PORT);


  delay(2000);
}


void loop() {
  // put your main code here, to run repeatedly:
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
    delay(500);  // Pequeno atraso para estabilizar
  }


  // Tentar reconectar MQTT se desconectado (com intervalo mínimo)
  if (!mqtt_client.connected()) {
    unsigned long currentTime = millis();
    if (currentTime - lastMQTTReconnect > MQTT_TIMEOUT) {
      lastMQTTReconnect = currentTime;
      connectMQTT();
    }
  }


  // Mantém a conexão MQTT (obrigatório)
  mqtt_client.loop();


  int state = digitalRead(pir_pin); // read current state
  // Serial.println(newState);
  digitalWrite(led_pin, state);
 
  if(mqtt_client.connected()){
    mqtt_client.publish(MQTT_TOPIC_PRESENCA, String(state).c_str());
  }
   
  delay(5000);
}
