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

const int TRIG_F = 12;
const int ECHO_F = 13;

const int TRIG_D = 2;
const int ECHO_D = 15;

// Parâmetros de calibração (em centímetros)
const int LARGURA_PORTA = 100;
const int LIMIAR_DETECCAO = 70;

// Variáveis de controle de estado
bool sensorA_ativado = false;
bool sensorB_ativado = false;
unsigned long tempoA = 0;

int contadorEntradas = 0;

// Função para medir a distância de um sensor específico
long medirDistancia(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  
  long duracao = pulseIn(echoPin, HIGH, 30000); // Timeout de 30ms
  long distancia = duracao * 0.034 / 2;         // Cálculo baseado na velocidade do som
  
  // Se retornar 0, significa que estourou o timeout (objeto muito longe ou erro)
  if (distancia == 0) return LARGURA_PORTA + 10; 
  return distancia;
}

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
  if (mqtt_client.connected()) return;
  
  Serial.print("Conectando ao broker MQTT...");
  if (mqtt_client.connect(MQTT_CLIENT_ENTRADA, MQTT_USERNAME, MQTT_PASSWORD)) {
    Serial.println("Conectado!");
  } else {
    Serial.println("Falha na conexão ao broker: Estado=" + String(mqtt_client.state()));
  }
}

void setup() {
  Serial.begin(115200);
  
  pinMode(TRIG_F, OUTPUT);
  pinMode(ECHO_F, INPUT);
  pinMode(TRIG_D, OUTPUT);
  pinMode(ECHO_D, INPUT);
  
  connectWiFi();
  mqtt_client.setServer(MQTT_BROKER, MQTT_PORT);

  Serial.println("Sistema de Contagem de Entrada Iniciado - Biblioteca UFRN");
}

void loop() {
  long distF = medirDistancia(TRIG_F, ECHO_F);
  delay(10); // Pequeno intervalo para evitar interferência entre os sensores
  long distD = medirDistancia(TRIG_D, ECHO_D);

  Serial.printf("dentro: %d\nfora: %d", distD, distF);

  // Verifica se alguém acionou o Sensor A (Externo)
  if (distF < LIMIAR_DETECCAO && !sensorA_ativado && !sensorB_ativado) {
    sensorA_ativado = true;
    tempoA = millis(); // Registra o momento em que entrou na área do sensor A
  }

  // Se o Sensor A foi acionado primeiro e agora o Sensor B (Interno) foi acionado
  if (sensorA_ativado && (distD < LIMIAR_DETECCAO) && !sensorB_ativado) {
    sensorB_ativado = true;
  }

  // Se ambos foram acionados e as leituras voltaram ao normal (a pessoa passou)
  if (sensorA_ativado && sensorB_ativado && distF > LIMIAR_DETECCAO && distD > LIMIAR_DETECCAO) {
    contadorEntradas++;

    Serial.print("Usuário detectado!");

    connectMQTT();
    
    String payload = String(contadorEntradas);

    if (mqtt_client.publish(MQTT_TOPIC_ENTRADA, payload.c_str())) {
      Serial.println("Valor enviado para Adafruit!");
      contadorEntradas = 0;
    } else {
      Serial.println("Falha ao enviar.");
    }
    
    // Reseta os estados para a próxima leitura
    sensorA_ativado = false;
    sensorB_ativado = false;

    delay(800); // Debounce de segurança para a pessoa terminar de passar
  }

  // Timeout: Se o Sensor A foi acionado mas a pessoa desistiu e não passou pelo B
  if (sensorA_ativado && !sensorB_ativado && (millis() - tempoA > 3000)) {
    sensorA_ativado = false;
    Serial.println("Detecção cancelada por timeout (desistência).");
  }
  
  // Lógica para ignorar saídas: Se B ativar antes de A, limpa o estado quando liberado
  if (distD < LIMIAR_DETECCAO && !sensorA_ativado) {
    while(medirDistancia(TRIG_D, ECHO_D) < LIMIAR_DETECCAO) {
      delay(50); // Aguarda a pessoa que está saindo liberar a passagem
    }
    delay(2000);
  }

  delay(50); // Amostragem do loop
}