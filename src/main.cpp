#include <Arduino.h>
#include <IRremoteESP8266.h>
#include <ir_Fujitsu.h>
#include <IRsend.h>
#include <Botao.h>

const int pinoBotaoPower = 5;
const int pinoBotaoTempUp = 4;
const int pinoBotaoTempDown = 15;

const int pinLedInfra = 7;

IRFujitsuAC ar(pinLedInfra);
Botao botaoPower(pinoBotaoPower);
Botao botaoAumentar(pinoBotaoTempUp);
Botao botaoDiminuir(pinoBotaoTempDown);

void setup() {
  ar.begin();
  Serial.begin(115200);
  ar.setModel(ARRAH2E);
}

void loop() 
{
  LigarEDesligar();
}

void LigarEDesligar()
{
  static bool salvarEstadoPower = true; //Usar a Preferences para salvar essa variavél.
  salvarEstadoPower ? ar.on() : ar.off();
  ar.send();
}
