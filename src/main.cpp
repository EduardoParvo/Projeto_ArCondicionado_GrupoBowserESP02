#include <Arduino.h>
#include <IRremoteESP8266.h>
#include <ir_Fujitsu.h>
#include <IRsend.h>
#include <Botao.h>
#include <LiquidCrystal_I2C.h>
#include <DHTesp.h>

LiquidCrystal_I2C lcd (0x27, 20, 4);
DHTesp dhtSensor;

LiquidCrystal_I2C lcd (0x27, 20, 4);

void aoConectarWiFi ();
void aoDesconectarWiFi ();

void aoConectarWiFi ();
void aoDesconectarWiFi ();

const int pinoBotaoPower = 5;
const int pinoBotaoTempUp = 4;
const int pinoBotaoTempDown = 15;

const int pinLedInfra = 7;
const int pinSensorDHT; //! COLOCAR NUMERO DO PIN

const int pinLedVermelho = 5;
const int pinLedVerde = 6;
bool estadoLedVerde = LOW;
bool estadoLedVermelho = LOW;

const int pinLedVermelho = 5;
const int pinLedVerde = 6;
bool estadoLedVerde = LOW;
bool estadoLedVermelho = LOW;

IRFujitsuAC ar(pinLedInfra);
Botao botaoPower(pinoBotaoPower);
Botao botaoAumentar(pinoBotaoTempUp);
Botao botaoDiminuir(pinoBotaoTempDown);

void setup() {
  ar.begin();
  Serial.begin(115200);
  ar.setModel(ARRAH2E);

  pinMode(pinLedVermelho, OUTPUT);
  pinMode(pinLedVerde, OUTPUT);

  dhtSensor.setup(pinSensorDHT, DHTesp::DHT22);
  
  lcd.init();
  lcd.backlight();
}

void loop() 
{
  LigarEDesligar();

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
  static bool salvarEstadoPower = true; //Usar a Preferences para salvar essa variavél.
  salvarEstadoPower ? ar.on() : ar.off();
  ar.send();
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