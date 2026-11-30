
/*
======================================================
SMART GROW
ETAPA 4 - HISTERese + SEGURANCA + MQTT/TLS
======================================================

SENSORES:
- HW-103: umidade do solo
- DS18B20: temperatura
- DHT11: umidade do ar

ACIONAMENTO:
- HW383: controle da bomba
- OLED: exibicao das informacoes

HISTERESE:
- 3500 ou mais: liga a bomba
- 2700 ou menos: desliga a bomba
- Entre os limites: mantem o estado anterior

SEGURANCA:
- Detecta leitura anormalmente baixa
- Bloqueia a bomba em caso de falha
- Exige 5 leituras validas consecutivas
- Bomba desligada durante a falha

RELE ATIVO EM LOW:
- LOW = bomba ligada
- HIGH = bomba desligada
*/

// ====================================================
// 1. BIBLIOTECAS
// ====================================================

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include <OneWire.h>
#include <DallasTemperature.h>

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>

// ====================================================
// 2. WIFI E MQTT/TLS
// ====================================================

const char* WIFI_SSID = "*";
const char* WIFI_PASSWORD = "*";

const char* MQTT_BROKER = "134.65.225.227";
const char* MQTT_USER = "*";
const char* MQTT_PASSWORD = *";

const char* MQTT_TOPIC_SENSORES = "smartgrow/sensores";
const char* MQTT_TOPIC_TESTE = "teste";

const int MQTT_PORT = 8883;

const unsigned long INTERVALO_RECONEXAO = 15000;
const unsigned long INTERVALO_TESTE_MQTT = 10000;
const unsigned long INTERVALO_ENVIO_SENSORES = 5000;

unsigned long ultimaTentativaWiFi = 0;
unsigned long ultimaTentativaMQTT = 0;
unsigned long ultimoEnvioTesteMQTT = 0;
unsigned long ultimoEnvioSensores = 0;

// Certificado publico da autoridade certificadora SmartGrow.

static const char CERTIFICADO_CA[] PROGMEM = R"SMARTGROW_CA(
-----BEGIN CERTIFICATE-----
*
-----END CERTIFICATE-----
)SMARTGROW_CA";

WiFiClientSecure clienteTLS;
PubSubClient clienteMQTT(clienteTLS);

// ====================================================
// 3. FUNCOES DE COMUNICACAO
// ====================================================

void manterWiFi() {

  if (WiFi.status() == WL_CONNECTED) return;

  unsigned long agora = millis();

  if (agora - ultimaTentativaWiFi < INTERVALO_RECONEXAO)
    return;

  ultimaTentativaWiFi = agora;

  Serial.println("Wi-Fi desconectado. Reconectando...");

  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

void conectarMQTT() {

  if (WiFi.status() != WL_CONNECTED ||
      clienteMQTT.connected()) return;

  unsigned long agora = millis();

  if (agora - ultimaTentativaMQTT < INTERVALO_RECONEXAO)
    return;

  ultimaTentativaMQTT = agora;

  Serial.print("Conectando ao MQTT/TLS... ");

  if (clienteMQTT.connect(
        "SmartGrow-ESP32S3",
        MQTT_USER,
        MQTT_PASSWORD)) {

    Serial.println("CONECTADO!");

    clienteMQTT.publish(
      MQTT_TOPIC_TESTE,
      "ESP32-S3 conectado via MQTT/TLS"
    );

  } else {

    Serial.print("FALHOU. Estado MQTT: ");
    Serial.println(clienteMQTT.state());
  }
}

void manterComunicacao() {

  manterWiFi();

  if (WiFi.status() == WL_CONNECTED) {

    conectarMQTT();
    clienteMQTT.loop();

  }
}

// ====================================================
// 4. PINOS
// ====================================================

const int PINO_UMIDADE = 1;
const int PINO_BOMBA = 18;

const int OLED_SDA = 8;
const int OLED_SCL = 9;

const int PINO_DHT = 4;
#define TIPO_DHT DHT11

const int PINO_DS18B20 = 5;

// ====================================================
// 5. OBJETOS DOS SENSORES
// ====================================================

DHT dht(PINO_DHT, TIPO_DHT);

OneWire oneWire(PINO_DS18B20);
DallasTemperature sensorTemperatura(&oneWire);

// ====================================================
// 6. OLED
// ====================================================

#define LARGURA_OLED 128
#define ALTURA_OLED 64

Adafruit_SSD1306 display(
  LARGURA_OLED,
  ALTURA_OLED,
  &Wire,
  -1
);

// ====================================================
// 7. PARAMETROS DE CONTROLE
// ====================================================

const int LIMITE_LIGA = 3500;
const int LIMITE_DESLIGA = 2700;

const int LEITURA_MINIMA_VALIDA = 100;

const int LEITURAS_RECUPERACAO = 5;

// ====================================================
// 8. INTERVALOS
// ====================================================

const unsigned long INTERVALO_LEITURA = 1000;
const unsigned long INTERVALO_DHT = 2500;
const unsigned long INTERVALO_DS = 1000;

const unsigned long TEMPO_CONVERSAO_DS = 200;

// ====================================================
// 9. VARIAVEIS DE CONTROLE
// ====================================================

bool bombaLigada = false;
bool falhaSensorSolo = false;

int leiturasValidas = 0;

int valorUmidade = 0;

float temperatura = 0.0;
float umidadeAr = 0.0;

bool temperaturaValida = false;
bool umidadeArValida = false;

unsigned long ultimaLeitura = 0;
unsigned long ultimaLeituraDHT = 0;
unsigned long ultimaSolicitacaoDS = 0;
unsigned long inicioConversaoDS = 0;

bool conversaoPendenteDS = false;
bool primeiraLeituraDHT = true;

// ====================================================
// 10. PUBLICACAO MQTT DOS SENSORES
// ====================================================

void publicarDadosSensores() {

  if (!clienteMQTT.connected()) return;

  char temp[16];
  char umidAr[16];

  if (temperaturaValida) {
    snprintf(temp, sizeof(temp), "%.1f", temperatura);
  } else {
    strcpy(temp, "null");
  }

  if (umidadeArValida) {
    snprintf(umidAr, sizeof(umidAr), "%.1f", umidadeAr);
  } else {
    strcpy(umidAr, "null");
  }

  char payload[220];

  snprintf(
    payload,
    sizeof(payload),
    "{\"temperatura\":%s,\"umidade\":%s,\"umidade_solo_adc\":%d,\"bomba_ligada\":%s,\"falha_sensor_solo\":%s}",
    temp,
    umidAr,
    valorUmidade,
    bombaLigada ? "true" : "false",
    falhaSensorSolo ? "true" : "false"
  );

  if (clienteMQTT.publish(MQTT_TOPIC_SENSORES, payload)) {

    Serial.println("MQTT: dados dos sensores enviados!");
    Serial.println(payload);

  } else {

    Serial.println("ERRO: falha ao publicar dados MQTT!");
  }
}

// ====================================================
// 11. CONTROLE DA BOMBA
// ====================================================

void desligarBomba() {

  digitalWrite(PINO_BOMBA, HIGH);
  bombaLigada = false;
}

// ====================================================
// 12. LEITURA DO SENSOR DE SOLO
// ====================================================

int lerUmidadeSolo() {

  long soma = 0;

  for (int i = 0; i < 5; i++) {

    soma += analogRead(PINO_UMIDADE);

    delayMicroseconds(2000);
  }

  return soma / 5;
}

// ====================================================
// 13. VALIDACAO DO SENSOR DE SOLO
// ====================================================

void validarSensorSolo() {

  if (valorUmidade <= LEITURA_MINIMA_VALIDA) {

    falhaSensorSolo = true;
    leiturasValidas = 0;

    desligarBomba();

    return;
  }

  if (falhaSensorSolo) {

    leiturasValidas++;

    if (leiturasValidas >= LEITURAS_RECUPERACAO) {

      falhaSensorSolo = false;
      leiturasValidas = 0;

      Serial.println("SENSOR SOLO: LEITURA RECUPERADA!");
    }
  }
}

// ====================================================
// 14. CONTROLE POR HISTERESE
// ====================================================

void controlarBomba() {

  if (falhaSensorSolo) {

    desligarBomba();
    return;
  }

  if (valorUmidade >= LIMITE_LIGA) {

    bombaLigada = true;

  } else if (valorUmidade <= LIMITE_DESLIGA) {

    bombaLigada = false;
  }

  if (bombaLigada) {

    digitalWrite(PINO_BOMBA, LOW);

  } else {

    digitalWrite(PINO_BOMBA, HIGH);
  }
}

// ====================================================
// 15. LEITURA NAO BLOQUEANTE DS18B20
// ====================================================

void atualizarTemperatura(unsigned long agora) {

  if (!conversaoPendenteDS &&
      agora - ultimaSolicitacaoDS >= INTERVALO_DS) {

    sensorTemperatura.requestTemperatures();

    conversaoPendenteDS = true;
    inicioConversaoDS = agora;
    ultimaSolicitacaoDS = agora;
  }

  if (conversaoPendenteDS &&
      agora - inicioConversaoDS >= TEMPO_CONVERSAO_DS) {

    temperatura = sensorTemperatura.getTempCByIndex(0);

    temperaturaValida =
      temperatura != DEVICE_DISCONNECTED_C &&
      !isnan(temperatura) &&
      temperatura >= -55.0 &&
      temperatura <= 125.0;

    conversaoPendenteDS = false;
  }
}

// ====================================================
// 16. LEITURA DHT11
// ====================================================

void atualizarUmidadeAr(unsigned long agora) {

  if (primeiraLeituraDHT ||
      agora - ultimaLeituraDHT >= INTERVALO_DHT) {

    umidadeAr = dht.readHumidity();

    umidadeArValida =
      !isnan(umidadeAr) &&
      umidadeAr >= 0.0 &&
      umidadeAr <= 100.0;

    ultimaLeituraDHT = agora;
    primeiraLeituraDHT = false;
  }
}

// ====================================================
// 17. MONITOR SERIAL
// ====================================================

void atualizarSerial() {

  Serial.println();
  Serial.println("================================");

  Serial.print("Umidade do solo: ");
  Serial.println(valorUmidade);

  if (falhaSensorSolo) {

    Serial.println("SENSOR SOLO: FALHA");
    Serial.println("BOMBA: BLOQUEADA");

    Serial.print("Leituras validas para recuperacao: ");
    Serial.println(leiturasValidas);

  } else {

    if (valorUmidade >= LIMITE_LIGA) {

      Serial.println("Solo: NECESSITA IRRIGACAO");

    } else if (valorUmidade <= LIMITE_DESLIGA) {

      Serial.println("Solo: UMIDO");

    } else {

      Serial.println("Solo: FAIXA DE HISTERESE");
    }

    Serial.print("Bomba: ");
    Serial.println(bombaLigada ? "LIGADA" : "DESLIGADA");
  }

  if (temperaturaValida) {

    Serial.print("Temperatura DS18B20: ");
    Serial.print(temperatura, 1);
    Serial.println(" C");

  } else {

    Serial.println("Erro na leitura do DS18B20");
  }

  if (umidadeArValida) {

    Serial.print("Umidade do ar DHT11: ");
    Serial.print(umidadeAr, 1);
    Serial.println(" %");

  } else {

    Serial.println("Erro na leitura do DHT11");
  }

  Serial.println("================================");
}

// ====================================================
// 18. ATUALIZACAO OLED
// ====================================================

void atualizarOLED() {

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);

  display.println("SMART GROW");
  display.println("----------------");

  display.print("Solo: ");
  display.println(valorUmidade);

  display.print("Bomba: ");

  if (falhaSensorSolo) {

    display.println("BLOQUEADA");

  } else if (bombaLigada) {

    display.println("LIGADA");

  } else {

    display.println("DESLIGADA");
  }

  display.print("Temp: ");

  if (temperaturaValida) {

    display.print(temperatura, 1);
    display.println(" C");

  } else {

    display.println("ERRO");
  }

  display.print("Umid. ar: ");

  if (umidadeArValida) {

    display.print(umidadeAr, 1);
    display.println(" %");

  } else {

    display.println("ERRO");
  }

  display.print("Sensor solo: ");
  display.println(falhaSensorSolo ? "FALHA" : "OK");

  display.display();
}

// ====================================================
// 19. SETUP
// ====================================================

void setup() {

  Serial.begin(115200);

  // Inicializacao Wi-Fi

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  // Configuracao TLS e MQTT

  clienteTLS.setCACert(CERTIFICADO_CA);

  clienteMQTT.setServer(MQTT_BROKER, MQTT_PORT);
  clienteMQTT.setSocketTimeout(5);
  clienteMQTT.setKeepAlive(30);

  // Permite primeira tentativa MQTT assim que conectar Wi-Fi

  ultimaTentativaMQTT = millis() - INTERVALO_RECONEXAO;

  Serial.println("Iniciando Wi-Fi e MQTT/TLS...");

  // Configuracao ADC

  analogReadResolution(12);

  // Rele: desligado imediatamente

  pinMode(PINO_BOMBA, OUTPUT);
  desligarBomba();

  // Sensores

  dht.begin();

  sensorTemperatura.begin();
  sensorTemperatura.setResolution(10);
  sensorTemperatura.setWaitForConversion(false);

  // OLED

  Wire.begin(OLED_SDA, OLED_SCL);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {

    Serial.println("ERRO: OLED nao encontrado!");

    while (true) {
      desligarBomba();
      delay(100);
    }
  }

  // Tela inicial

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);

  display.println("SMART GROW");
  display.println("----------------");
  display.println("Inicializando...");
  display.println("Controle seguro");

  display.display();

  Serial.println("SMART GROW INICIADO!");
  Serial.println("Controle por histerese ativo.");
  Serial.println("Liga: 3500");
  Serial.println("Desliga: 2700");
  Serial.println("Monitoramento ativo.");
}

// ====================================================
// 20. LOOP PRINCIPAL
// ====================================================

void loop() {

  // Mantem Wi-Fi e MQTT

  manterComunicacao();

  unsigned long agora = millis();

  // Monitoramento periodico

  if (agora - ultimaLeitura >= INTERVALO_LEITURA) {

    ultimaLeitura = agora;

    // 1. Leitura do solo

    valorUmidade = lerUmidadeSolo();

    // 2. Validacao do sensor

    validarSensorSolo();

    // 3. Controle da bomba

    controlarBomba();

    // 4. Atualizacao da temperatura

    atualizarTemperatura(agora);

    // 5. Atualizacao da umidade do ar

    atualizarUmidadeAr(agora);

    // 6. Monitor Serial

    atualizarSerial();

    // 7. Atualizacao OLED

    atualizarOLED();
  }

  // Continua verificando a conversao do DS18B20

  atualizarTemperatura(millis());

  // Publicacao de teste a cada 10 segundos

  if (clienteMQTT.connected() &&
      millis() - ultimoEnvioTesteMQTT >= INTERVALO_TESTE_MQTT) {

    ultimoEnvioTesteMQTT = millis();

    clienteMQTT.publish(
      MQTT_TOPIC_TESTE,
      "SmartGrow ESP32-S3 ativo"
    );
  }

  // Publicacao dos sensores a cada 5 segundos

  if (clienteMQTT.connected() &&
      millis() - ultimoEnvioSensores >= INTERVALO_ENVIO_SENSORES) {

    ultimoEnvioSensores = millis();

    publicarDadosSensores();
  }
}
