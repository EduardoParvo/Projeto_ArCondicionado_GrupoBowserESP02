#include <Arduino.h>
#include <IRremoteESP8266.h>
#include <ir_Fujitsu.h>
#include <IRsend.h>

const int pinoBotaoPower = 5;
const int pinoBotaoTempUp = 4;
const int pinoBotaoTempDown = 15;

const int pinLedInfra = 7;

IRFujitsuAC ar(pinLedInfra);

void setup() {
  ar.begin();
  Serial.begin(115200);

  ar.setModel(ARRAH2E);
}

void loop() {

}
