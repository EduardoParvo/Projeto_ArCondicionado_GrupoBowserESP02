# Bowser — Controle Remoto do Ar-Condicionado (ESP32 + AWS IoT Core)
 
Firmware do **controle remoto** do projeto Bowser. Ele roda em um ESP32 com três botões físicos, um display LCD 20x4 e um **timer de desligamento automático**. Ao apertar um botão, o ESP32 publica um comando JSON no **AWS IoT Core** via MQTT sobre TLS. O outro ESP32 do projeto (o que lê o DHT22 e emite os sinais IR para o ar-condicionado Fujitsu) recebe esse comando e executa a ação.
 
> Este repositório é a **metade "controle"** do sistema. A metade "receptor IR" tem README próprio e os dois se comunicam pelos tópicos MQTT descritos abaixo.
 
---
 
## Como o sistema funciona
 
```
                                   ┌──────────────────────────────┐
[Botões] ──► ESP32 CONTROLE ──────►│                              │──────► ESP32 RECEPTOR ──► IR ──► Ar Fujitsu
 + LCD       (este projeto)  ◄─────│        AWS IoT Core          │◄────── (DHT22 + emissor IR)
 + Timer                           │   (MQTT/TLS, porta 8883)     │
                                   └──────────────────────────────┘
        publica /comando                                     publica /resposta
        assina  /resposta
```
 
1. O ESP32 conecta ao Wi-Fi (credenciais salvas ou portal de configuração).
2. Com a internet disponível, sincroniza o horário via NTP.
3. Abre uma conexão segura com o broker MQTT do **AWS IoT Core**, usando certificados X.509.
4. Ao apertar um botão, publica um comando JSON no tópico `/comando`.
5. O receptor executa o comando e responde em `/resposta` informando se o ar está ligado.
6. O controle usa essa resposta para saber se o **timer** deve estar contando.
7. Quando o timer chega a zero, o controle envia sozinho o comando de desligar.
 
---
 
## Bibliotecas
 
| Biblioteca | Uso |
|---|---|
| `ConectividadeESP32` | Wi-Fi, portal de configuração, MQTT/AWS e fila de mensagens |
| `Botao` | Leitura dos botões (`iniciar()`, `atualizar()`, `pressionou()`) |
| `ArduinoJson` | Montagem e leitura das mensagens JSON |
| `Preferences` | Guarda o estado e o timer na memória flash (NVS) |
| `LiquidCrystal_I2C` | Display LCD 20x4 via I2C |
 
---
 
## Hardware
 
| Componente | Pino / Endereço | Função |
|---|---|---|
| Botão Power | GPIO 15 | Liga/desliga o ar e inicia a configuração do timer |
| Botão Temp + | GPIO 16 | Aumenta a temperatura (ou soma 30 min no timer) |
| Botão Temp − | GPIO 17 | Diminui a temperatura (ou subtrai 30 min do timer) |
| Botão BOOT | GPIO 0 | Segurar 3 s abre o portal Wi-Fi |
| LCD 20x4 I2C | endereço `0x27` | Exibição das informações |
 
---
 
## Configuração de rede
 
### Portal de configuração do Wi-Fi
 
Se o ESP32 não conseguir conectar, ele abre um portal para cadastrar a rede.
 
| Parâmetro | Valor |
|---|---|
| Nome da rede (SSID) | `Portal_Bowser` |
| Senha | nenhuma |
| Falhas até abrir o portal automaticamente | 3 |
| Tempo que o portal fica aberto | 120 s |
| Abertura manual | segurar o botão BOOT (pino 0) por 3 s |
 
### Horário (NTP)
 
| Parâmetro | Valor |
|---|---|
| Fuso | `<-03>3` (Brasília) |
| Servidores | `pool.ntp.org` e `time.google.com` |
| Timestamp mínimo válido | `1767225600` (01/01/2026). Valores menores são tratados como "horário ainda não sincronizado" |
 
---
 
## Comunicação MQTT (AWS IoT Core)
 
| Parâmetro | Valor |
|---|---|
| Porta | 8883 (MQTT sobre TLS) |
| Client ID | `esp32-01bowser` |
| Tópico base | `senai134/bowser` |
| Identificação do ar (chave no DynamoDB) | `ar01` |
| Intervalo de envio | 5000 ms |
 
### Tópicos
 
| Tópico | Direção (visto por este ESP32) | Uso |
|---|---|---|
| `senai134/bowser/comando` | publica → broker | Comandos dos botões e do timer |
| `senai134/bowser/resposta` | broker → recebe | Resposta do receptor com o estado do ar |
| `senai134/bowser/status` | publica → broker | Status de conexão do dispositivo |
 
### Mensagens publicadas em `/comando`
 
```json
{ "alternar": true }   // botão Power (ou fim do timer)
{ "aumentar": true }   // botão Temp +
{ "diminuir": true }   // botão Temp -
```
 
### Mensagem esperada em `/resposta`
 
```json
{ "ligado": true }     // ar ligado
{ "ligado": false }    // ar desligado
```
 
O valor de `ligado` atualiza a variável `estadoPower`, que decide se o timer está contando.
 
### Certificados
 
Os certificados ficam no sistema de arquivos do ESP32, na pasta `/certs`:
 
| Arquivo | Função |
|---|---|
| `AmazonRootCA1.pem` | Certificado raiz da Amazon (CA) |
| `certificate.pem.crt` | Certificado do dispositivo |
| `private.pem.key` | Chave privada do dispositivo |
 
> ⚠️ **Nunca suba `private.pem.key` ou `certificate.pem.crt` para o GitHub.** Adicione a pasta de certificados ao `.gitignore`. Se a chave já foi publicada, desative o certificado no IoT Core e gere outro.
 
---
 
## Controles físicos
 
### Modo normal
 
| Botão | Ação | Mensagem enviada |
|---|---|---|
| Power | Liga/desliga o ar e entra no modo de configuração do timer | `{"alternar": true}` |
| Temp + | Aumenta a temperatura | `{"aumentar": true}` |
| Temp − | Diminui a temperatura | `{"diminuir": true}` |
 
### Modo de configuração do timer
 
Ao apertar **Power**, o timer é reiniciado para **30 minutos** e o controle entra no modo de configuração por **10 segundos**. Nesse intervalo os botões de temperatura mudam de função:
 
| Botão | Ação no modo timer |
|---|---|
| Temp + | Soma 30 min ao timer |
| Temp − | Subtrai 30 min (mínimo de 30 min) |
| Nenhum | Após **10 s** sem apertar nada, o timer é confirmado e o modo termina |
 
Cada toque em Temp + / Temp − reinicia a contagem dos 10 s. Nesse modo **nenhum comando de temperatura é enviado** ao ar.
 
---
 
## Timer de desligamento automático
 
- O valor é guardado em **segundos** em `contadorTimerAC` (padrão: `1800` = 30 min).
- A contagem regressiva só roda quando o ar está ligado (`estadoPower == true`) **e** o modo de configuração está encerrado.
- Ao chegar em `0`, o controle envia `{"alternar": true}` para desligar o ar e restaura o timer para 30 min.
- O estado (`power`) e o tempo restante (`contador`) são salvos na flash, no namespace `timer_ac`, e restaurados no `setup()`. Assim o timer continua de onde parou se o ESP32 reiniciar.
 
---
 
## Estrutura do código
 
| Função | O que faz |
|---|---|
| `setup()` | Inicia a serial, o LCD, os botões, restaura o timer da flash e inicia a conexão |
| `loop()` | Atualiza a conectividade, lê os botões, controla o modo timer e a contagem regressiva |
| `iniciarConexao()` | Configura portal, callbacks, tópico de status e inicia a conexão com a AWS |
| `aoConectarWiFi()` / `aoDesconectarWiFi()` | Atualizam `wifiConectado` e iniciam o NTP |
| `aoConectarMQTT()` / `aoDesconectarMQTT()` | Registram na serial o estado do broker |
| `aoReceberMensagemMQTT()` | Lê o JSON de `/resposta` e atualiza `estadoPower` |
| `LigarEDesligar()` | Publica `{"alternar": true}` |
| `AumentarTemperatura()` | Publica `{"aumentar": true}` |
| `DiminuirTemperatura()` | Publica `{"diminuir": true}` |
| `tempoAgora_posix()` | Retorna o timestamp atual, ou 0 se o NTP ainda não sincronizou |
 
Se o broker cair, as mensagens ficam em fila e são enviadas quando a conexão voltar.
 
---
 
## Como usar
 
1. Instale as bibliotecas listadas acima na Arduino IDE ou no PlatformIO.
2. Crie a *Thing* no AWS IoT Core e baixe os três certificados.
3. Grave os certificados na pasta `/certs` do ESP32.
4. Ajuste `BROKER`, `CLIENT_ID` e `BASE_TOPICO` no código.
5. Grave o firmware e abra o Monitor Serial a 115200 baud.
6. Conecte-se à rede `Portal_Bowser` e cadastre o Wi-Fi.
7. Aperte os botões e acompanhe as mensagens no *MQTT test client* do IoT Core, assinando `senai134/bowser/#`.
 
---
 
## Pontos de atenção
 
Itens identificados na revisão do código que valem ser corrigidos:
 
- **Contagem de tópicos:** `ConfigTopicos topicos = {TOPICO_PUB, 2, TOPICO_SUB, 1}` informa 2 tópicos de publicação, mas o array `TOPICO_PUB` tem apenas 1. O correto é `{TOPICO_PUB, 1, TOPICO_SUB, 1}`.
- **Escrita na flash a cada segundo:** o `loop()` grava `contador` na flash a cada 1 s de contagem. Isso desgasta a memória; considere salvar a cada 30 ou 60 s.
- **Campo ausente na resposta:** se o JSON recebido não tiver a chave `ligado`, `doc["ligado"]` vale `false` e o estado é tratado como desligado.
- **Estado salvo no Power:** ao apertar Power, o `estadoPower` gravado ainda é o valor anterior, pois ele só muda quando a resposta chega por MQTT.
- **LCD:** o LCD é inicializado com `lcd.init()`, mas ainda não há `lcd.backlight()` nem impressão de dados.
- **Abertura manual do portal:** `PINO_BOOT` e `TEMPO_BOTAO_ABRIR_PORTAL_MS` estão definidos, mas não são usados no código atual.
- **Declarações sem uso:** `tratarJsonComando()` é declarada e não implementada; `ID_AR`, `INTERVALO_ENVIO_MS`, `wifiConectado` e `tempoAgora_posix()` ainda não são usados.
- **Variável `doc` duplicada:** `aoReceberMensagemMQTT()` cria um `JsonDocument doc` local que esconde o global. Funciona, mas pode confundir.
 
---
 
## Status do desenvolvimento
 
- [x] Conexão Wi-Fi com portal de configuração
- [x] Conexão segura com o AWS IoT Core
- [x] Sincronização de horário (NTP)
- [x] Leitura dos 3 botões e publicação dos comandos
- [x] Tratamento da resposta `ligado` recebida
- [x] Timer de desligamento automático (30 min, ajustável de 30 em 30 min)
- [x] Persistência do estado e do timer com `Preferences`
 
---
 
## Autores
Projeto desenvolvido por Bruno Peregrino, Eduardo A. Parvo, Heitor Luque, Matheus Madeira e Thiago Carrascosa — SENAI Paulo Antonio Skaf, São Caetano do Sul.
