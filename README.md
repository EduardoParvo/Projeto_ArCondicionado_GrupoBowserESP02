# Controle de Ar Condicionado e temperatura ambiente

Projeto desenvolvido na disciplina de Desenvolvimento de Sistemas(1º semestre) do SENAI Paulo Antonio Skaf - São Caetano do Sul. O ESP32 se conecta ao WiFi e a um broker MQTT, gerenciado pelo sistema de IoT Core AWS, para receber comandos que controlam o Ar condicionado e enviam as temperaturas, tudo isto definido a distancia e mostrado em um display LCD 20x4.

---

## Sobre o projeto

A principal função do sistema é se conectar a um broker a fim de enviar e receber comandos para ligar/desligar o Ar condicionado e alterar sua temperatura. Além disso, estas mesmas informações são visualizadas em um painel lcd que mostra tanto o status do ar condicionado, a temperatura definida, a temperatura da região e a temperatura ambiente, estas ultimas servem como forma de comparação para o conforto ambiente e adequação do sistema.

---

## Componentes utilizados 

| Componente | Detalhe |
|---|---|
| Placa | ESP32 (LED RGB onboard no pino 48) |
| Display | LCD 20x4 com módulo I2C (endereço `0x27`) |
| Botão | Ligado no pino `15`, `16` e `17` |
| Rede | Wi-Fi com acesso à internet |
| Sensor | DHT22(coleta a temperatura do ambiente)
| Led IR | Ligado no pino `4` |
| Led | Ligado no pino `5` e `6` |

---

## Bibliotecas 

- `Arduino.h` – núcleo do framework Arduino (tipos, funções básicas e controle de pinos)

- `ArduinoJson` – leitura e criação de JSON

- `LiquidCrystal_I2C` – controle do LCD via I2C

- `DHTesp` – leitura dos sensores de temperatura e umidade da linha DHT no ESP32

- `ConectividadeESP32` – biblioteca personalizada para gerenciamento de conectividade do ESP32 (Wi-Fi / rede)

- `IRremoteESP8266` – base para envio e recepção de sinais infravermelhos no ESP8266/ESP32

- `ir_Fujitsu` – protocolo infravermelho específico para aparelhos de ar-condicionado Fujitsu

- `IRsend` – módulo responsável pela transmissão de comandos infravermelhos

- `Botao` – biblioteca para leitura do botão (iniciar(), atualizar(), pressionou())

- `Preferences` – armazenamento persistente de dados na memória não volátil (NVS) do ESP32

---


