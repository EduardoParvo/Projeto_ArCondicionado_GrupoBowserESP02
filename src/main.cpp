#include <Arduino.h>
#include <ArduinoJson.h>
#include <LiquidCrystal_I2C.h>
#include <DHTesp.h>
#include <ConectividadeESP32.h>
#include <IRremoteESP8266.h>
#include <ir_Fujitsu.h>
#include <IRsend.h>
#include <Botao.h>
#include <Preferences.h>

void iniciarConexao();
void aoConectarWiFi();
void aoDesconectarWiFi();
void LigarEDesligar();
void AumentarTemperatura();
void DiminuirTemperatura();

//! ======================================================= PORTAL =======================================================
#define NOME_PORTAL "Portal_Bowser"        //? Nome da rede para configurar o WiFi
#define SENHA_PORTAL nullptr               //? Ponteiro vazio -> Sem senha
const uint8_t QNT_FALHAS_ABRIR_PORTAL = 3; //? Quantidade de tentativas de conexao para abrir o portal automaticamente
const uint32_t TEMPO_PORTAL_SEG = 120;     //? Quantidade de tempo que o portal fica aberto

//! ===================================================== BROKER MQTT =====================================================
#define BROKER "a2iryx2sibomfx-ats.iot.us-east-1.amazonaws.com" // DOMAIN
#define PORTA_BROKER 8883
#define CLIENT_ID "esp32-bowser"
#define BASE_TOPICO "senai134/bowser"
#define CERT_CA "/certs/AmazonRootCA1 (1).pem"
#define CERT_DISPOSITIVO "/certs/BowserAmazon-certificate.pem.crt"
#define CERT_CHAVE "/certs/BowserAmazon-private.pem.key"
const uint32_t INTERVALO_ENVIO_MS = 5000LU;

//! ================================================= RELOGIOS ===========================================================
#define FUSO_HORARIO "<-03>3"
#define SERVIDOR_NTP_1 "pool.ntp.org"
#define SERVIDOR_NTP_2 "time.google.com"
const time_t TS_MINIMO = 1767225600LL; //? 1.767.225.600 -> 01/01/2026 00:00

//! ================================================ TOPICO GLOBAIS ======================================================
//? A biblioteca so guarda o endereco
const char *TOPICO_PUB[] = {
  BASE_TOPICO "/telemetria", //? indice 0 -> envia os dados
  BASE_TOPICO "/resposta"    //? indice 1 -> confirma o comando
};

const char *TOPICO_SUB[] = {
  BASE_TOPICO "/comando" //? indice 0 -> recebe o comando
};

//? Informa a biblioteca sobre onde estao os topicos e suas quantidades
ConfigTopicos topicos = {TOPICO_PUB, 2, TOPICO_SUB, 1};

//! ====================================================== HARDWARE ======================================================
const int PINO_BOOT = 0;
const uint32_t TEMPO_BOTAO_ABRIR_PORTAL_MS = 3000; //? Quando o botao for apertado por 3s abre o portal

void aoConectarWiFi ();
void aoDesconectarWiFi ();

const int pinoBotaoPower = 15;//TODO DEFINIR PINO BOTAO POWER
const int pinoBotaoTempUp = 16;
const int pinoBotaoTempDown = 17;

const int pinLedInfra = 4;
const int pinSensorDHT = 13; //! COLOCAR NUMERO DO PIN

const int pinLedVermelho = 5;
const int pinLedVerde = 6;
bool estadoLedVerde = LOW;
bool estadoLedVermelho = LOW;

//! ====================================================== CONFIG OBJETO(S) AR ====================================================
IRFujitsuAC ar(pinLedInfra);

//! ====================================================== CONFIG OBJETOS BOTÃO ===================================================
Botao botaoPower(pinoBotaoPower);
Botao botaoAumentar(pinoBotaoTempUp);
Botao botaoDiminuir(pinoBotaoTempDown);

//! ======================================================= CONFIG OBJETO PREFERENCES =============================================
Preferences preferences;

//! ======================================================= CONFIG OBJETO LCD ===================================================
LiquidCrystal_I2C lcd (0x27, 20, 4);

//! ======================================================= CONFIG OBJETO DHT22 =================================================
DHTesp dhtSensor;

int ultimaTemperaturaSalva = preferences.getInt("ultimaTemperatura", 23);

void setup()
{
  botaoAumentar.iniciar();
  botaoDiminuir.iniciar();
  botaoPower.iniciar();

  ar.begin();
  Serial.begin(115200);
  ar.setModel(ARRAH2E);

  ar.setMode(kFujitsuAcModeCool);
  // ar.setTemp(23);
  ar.setFanSpeed(kFujitsuAcFanAuto);

  preferences.begin("ar", false);
  bool estadoAnteriorAntesDeCair = preferences.getBool("power", false);
  Serial.printf("Estado salvo: %s\n", estadoAnteriorAntesDeCair ? "ligado" : "desligado");
  pinMode(pinLedVermelho, OUTPUT);
  pinMode(pinLedVerde, OUTPUT);

  dhtSensor.setup(pinSensorDHT, DHTesp::DHT22);
  
  lcd.init();
  lcd.backlight();
}

void loop()
{
  botaoPower.atualizar();
  botaoAumentar.atualizar();
  botaoDiminuir.atualizar();

  if (botaoPower.pressionou()) // só age quando houve clique
    LigarEDesligar();
  if (botaoAumentar.pressionou())
    AumentarTemperatura();
  if(botaoDiminuir.pressionou())
    DiminuirTemperatura();
    //TODO Função DiminuirTemperatura();
  //todo Enquanto estiver conectando com o WiFi
  const int intervaloParaPiscarLedVerde = 1000;
  static unsigned long tempoInicialPiscarLedVerde = 0;
  
  if (millis() > tempoInicialPiscarLedVerde + intervaloParaPiscarLedVerde)
  {
    // if (NÃO CONECTADO)
    //{
      estadoLedVerde = !estadoLedVerde;
      lcd.clear();
      lcd.setCursor(0,0);
      lcd.print("Conectando WiFi");
    //}
    //else if (CONECTADO)
      // estadoLedVerde = LOW;

    estadoLedVermelho = LOW;
    digitalWrite(pinLedVermelho, estadoLedVermelho);    

    digitalWrite(pinLedVerde, estadoLedVerde);
    tempoInicialPiscarLedVerde = millis();
  }
  
  static unsigned long tempoInicialLeituraSensor = 0;
  const int tempoEntreLeituraSensor = 2000;

  if (millis() > tempoInicialLeituraSensor + tempoEntreLeituraSensor)
  {
    TempAndHumidity dataTempUmid = dhtSensor.getTempAndHumidity();

    if (dhtSensor.getStatus() != DHTesp::ERROR_NONE) {
      Serial.printf("Erro na leitura: %s\n\r", dhtSensor.getStatusString());
    } else {
      Serial.printf("Temperatura: %.1f °C | Umidade: %.1f %%", dataTempUmid.temperature, dataTempUmid.humidity);
    }
  }
}

void LigarEDesligar()
{
  static bool estadoPower = preferences.getBool("power", false);
  estadoPower ? ar.on() : ar.off();

  ultimaTemperaturaSalva = preferences.getInt("ultimaTemperatura", 23);
  ar.setTemp(ultimaTemperaturaSalva);

  ar.send();                                 // 3º: envia
  preferences.putBool("power", estadoPower); // 4º: salva
  Serial.println(estadoPower ? "Enviado: LIGAR" : "Enviado: DESLIGAR");

  estadoPower = !estadoPower;
  preferences.putBool("power", estadoPower);
}

void AumentarTemperatura()
{
  int temperaturaAtualizada = 0;

  ar.setTemp(ultimaTemperaturaSalva + 1);
  temperaturaAtualizada = ar.getTemp();
  ar.send();

  ultimaTemperaturaSalva = temperaturaAtualizada;
  preferences.putInt("ultimaTemperatura", temperaturaAtualizada);
}

void DiminuirTemperatura()
{
  int temperaturaAtualizada;

  ar.setTemp(ultimaTemperaturaSalva - 1);
  temperaturaAtualizada = ar.getTemp();
  ar.send();

  ultimaTemperaturaSalva = temperaturaAtualizada;
  preferences.putInt("ultimaTemperatura", temperaturaAtualizada);
}

void aoConectarWiFi ()
{
  estadoLedVerde = HIGH;
  digitalWrite(pinLedVerde, estadoLedVerde);

  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("WiFi Conectado");
}

void aoDesconectarWiFi ()
{
  estadoLedVermelho = HIGH;
  digitalWrite(pinLedVermelho, estadoLedVermelho);
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("WiFi Desconectado");
  lcd.setCursor(0,1);
  lcd.print("Tentando reconectar");
}