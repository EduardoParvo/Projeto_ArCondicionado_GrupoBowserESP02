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
void aoConectarMQTT();
void aoDesconectarMQTT();
void aoReceberMensagemMQTT(const char *topico, const String &mensagem);
bool LigarEDesligar();
bool AumentarTemperatura();
bool DiminuirTemperatura();
bool AjustarTemperatura(int passo);
bool DefinirPower(bool novoEstado);
void tratarJsonComando(const String &mensagem);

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
#define CERT_CA "/certs/AmazonRootCA1.pem"
#define CERT_DISPOSITIVO "/certs/certificate.pem.crt"
#define CERT_CHAVE "/certs/private.pem.key"
const uint32_t INTERVALO_ENVIO_MS = 5000LU;

//! ===================================================== ID DESTE AR ======================================================
//? Identificacao deste ar (chave do DynamoDB). Nao e usado para filtrar comandos recebidos.
//? Util quando este ESP32 publicar telemetria/resposta com o proprio id.
#define ID_AR "ar01"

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

const int pinoBotaoPower = 15;
const int pinoBotaoTempUp = 16;
const int pinoBotaoTempDown = 17;

const int pinLedInfra = 4;
const int pinSensorDHT = 13;

//! CONFIRMAR: em ESP32 classico os GPIO 6 a 11 sao da flash e nao podem ser usados.
const int pinLedVermelho = 5;
const int pinLedVerde = 6;

//! ====================================================== ESTADO GLOBAL ==================================================
bool estadoLedVerde = LOW;
bool estadoLedVermelho = LOW;
bool wifiConectado = false;       //? true enquanto o WiFi esta conectado (atualizado pelos callbacks)

bool estadoPower = false;         //? true = ar ligado, false = ar desligado
int ultimaTemperaturaSalva = 23;  //? so o valor padrao; o valor real e lido da flash no setup()

//! ====================================================== CONFIG OBJETO(S) AR ====================================================
IRFujitsuAC ar(pinLedInfra);

//! ====================================================== CONFIG OBJETOS BOTÃO ===================================================
Botao botaoPower(pinoBotaoPower);
Botao botaoAumentar(pinoBotaoTempUp);
Botao botaoDiminuir(pinoBotaoTempDown);

//! ======================================================= CONFIG OBJETO PREFERENCES =============================================
Preferences preferences;

//! ======================================================= CONFIG OBJETO LCD ===================================================
LiquidCrystal_I2C lcd(0x27, 20, 4);

//! ======================================================= CONFIG OBJETO DHT22 =================================================
DHTesp dhtSensor;

int trintaMinutos = 1800; //? 30 minutos
long contadorTimerAC = trintaMinutos; 
bool modoTimerConfiguravel = false;
unsigned long tempoInicialCooldownParaConfirmarTimer = 0;

void setup()
{
  Serial.begin(115200); //? primeiro de tudo, para ver as mensagens dos proximos passos

  //? Abre a memoria ANTES de ler qualquer valor dela
  preferences.begin("ar", false);
  estadoPower = preferences.getBool("power", false);
  ultimaTemperaturaSalva = preferences.getInt("ultimaTemperatura", 23);
  ultimaTemperaturaSalva = constrain(ultimaTemperaturaSalva, kFujitsuAcMinTemp, kFujitsuAcMaxTemp);
  Serial.printf("Estado salvo: %s | Temperatura salva: %d\n", estadoPower ? "ligado" : "desligado", ultimaTemperaturaSalva);

  //? Hardware basico pronto ANTES da conexao (os callbacks do WiFi usam LED e LCD)
  pinMode(pinLedVermelho, OUTPUT);
  pinMode(pinLedVerde, OUTPUT);
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Conectando WiFi");

  botaoAumentar.iniciar();
  botaoDiminuir.iniciar();
  botaoPower.iniciar();

  ar.begin();
  ar.setModel(ARRAH2E);
  ar.setMode(kFujitsuAcModeCool);
  ar.setFanSpeed(kFujitsuAcFanAuto);
  ar.setTemp(ultimaTemperaturaSalva);

  dhtSensor.setup(pinSensorDHT, DHTesp::DHT22);

  iniciarConexao();
}

void loop()
{
  conectividade.update();

  botaoPower.atualizar();
  botaoAumentar.atualizar();
  botaoDiminuir.atualizar();

  if (botaoPower.pressionou())
    LigarEDesligar();

  const int tempoEsperaParaConfirmarTimer = 10000;

  if (!modoTimerConfiguravel)
  {
    if (botaoAumentar.pressionou())
      AumentarTemperatura();
    if (botaoDiminuir.pressionou())
      DiminuirTemperatura();
  }
  else
  {
    if (botaoAumentar.pressionou())
    {
      contadorTimerAC = contadorTimerAC + trintaMinutos;
      tempoInicialCooldownParaConfirmarTimer = millis();
    }
    else if (botaoDiminuir.pressionou() && contadorTimerAC > trintaMinutos)
    {
      contadorTimerAC = contadorTimerAC - trintaMinutos;
      tempoInicialCooldownParaConfirmarTimer = millis();
    }
    else if (millis() - tempoInicialCooldownParaConfirmarTimer >= tempoEsperaParaConfirmarTimer)
    {
      modoTimerConfiguravel = false;
    }
  }

  static unsigned long tempoInicialTimerRodando = 0;
  const int umSegundoTimerAC = 1000;

  if (millis() - tempoInicialTimerRodando >= umSegundoTimerAC && estadoPower && !modoTimerConfiguravel)
  {
    contadorTimerAC --;
    tempoInicialTimerRodando = millis();
  }

  //! GUARDAR O CONTADOR NO PREFERENCES

  if (contadorTimerAC <= 0 && estadoPower)
  {
    estadoPower = false;
    //! ENVIAR A INFORMACAO DE DESLIGAR PRO OUTRO ESP
  }

  //? LED verde pisca SO enquanto nao esta conectado ao WiFi
  const unsigned long intervaloParaPiscarLedVerde = 1000;
  static unsigned long tempoInicialPiscarLedVerde = 0;

  if (!wifiConectado && millis() - tempoInicialPiscarLedVerde >= intervaloParaPiscarLedVerde)
  {
    estadoLedVerde = !estadoLedVerde;
    digitalWrite(pinLedVerde, estadoLedVerde);
    tempoInicialPiscarLedVerde = millis();
  }

  //? Leitura do DHT22 a cada 2s
  static unsigned long tempoInicialLeituraSensor = 0;
  const unsigned long tempoEntreLeituraSensor = 2000;

  if (millis() - tempoInicialLeituraSensor >= tempoEntreLeituraSensor)
  {
    tempoInicialLeituraSensor = millis(); //? sem isso, o sensor era lido em TODA volta do loop

    TempAndHumidity dataTempUmid = dhtSensor.getTempAndHumidity();

    if (dhtSensor.getStatus() != DHTesp::ERROR_NONE)
    {
      Serial.printf("Erro na leitura: %s\n\r", dhtSensor.getStatusString());
    }
    else
    {
      Serial.printf("Temperatura: %.1f °C | Umidade: %.1f %%\n\r", dataTempUmid.temperature, dataTempUmid.humidity);
    }
  }
}

bool LigarEDesligar()
{
  return DefinirPower(!estadoPower); //? alternar = pedir o estado oposto ao atual
}

//? Funcao unica que liga/desliga de verdade. Botao local, "alternar" e "ligado" do JSON passam por aqui
//? Retorna true se enviou o IR, false se nao havia nada a fazer
bool DefinirPower(bool novoEstado)
{
  if (novoEstado == estadoPower)
  {
    Serial.printf("Ar ja esta %s: nada a enviar\n", estadoPower ? "ligado" : "desligado");
    return false;
  }

  estadoPower = novoEstado; //? 1º: atualiza. A partir daqui, estadoPower e o estado NOVO

  ar.setTemp(ultimaTemperaturaSalva); //? 2º: temperatura ANTES do on/off (setTemp mexe no comando interno)
  estadoPower ? ar.on() : ar.off();   //? 3º: comando do estado novo
  ar.send();                          //? 4º: envia o IR

  preferences.putBool("power", estadoPower); //? 5º: salva uma vez so, o estado novo
  Serial.println(estadoPower ? "Enviado: LIGAR" : "Enviado: DESLIGAR");
  if (novoEstado)
  {
    contadorTimerAC = trintaMinutos;
    modoTimerConfiguravel = true;
    tempoInicialCooldownParaConfirmarTimer = millis();
  }
  return true;
}

bool AumentarTemperatura()
{
  return AjustarTemperatura(+1);
}

bool DiminuirTemperatura()
{
  return AjustarTemperatura(-1);
}

//? Retorna true se enviou o IR, false se ignorou (ar desligado ou limite)
bool AjustarTemperatura(int passo)
{
  if (!estadoPower)
  {
    Serial.println("Ar desligado: temperatura nao alterada");
    return false;
  }

  int novaTemperatura = ultimaTemperaturaSalva + passo;

  if (novaTemperatura < kFujitsuAcMinTemp || novaTemperatura > kFujitsuAcMaxTemp)
  {
    Serial.printf("Limite atingido (%d a %d)\n", kFujitsuAcMinTemp, kFujitsuAcMaxTemp);
    return false;
  }

  ar.setTemp(novaTemperatura);
  ar.send();

  ultimaTemperaturaSalva = novaTemperatura;
  preferences.putInt("ultimaTemperatura", novaTemperatura);
  Serial.printf("Temperatura enviada: %d\n", novaTemperatura);
  return true;
}

void aoConectarWiFi()
{
  wifiConectado = true;

  estadoLedVerde = HIGH;
  estadoLedVermelho = LOW;
  digitalWrite(pinLedVerde, estadoLedVerde);
  digitalWrite(pinLedVermelho, estadoLedVermelho);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("WiFi Conectado");

  //? Apos conectar o WiFi, sincroniza o horario via NTP
  configTzTime(FUSO_HORARIO, SERVIDOR_NTP_1, SERVIDOR_NTP_2);
}

void aoDesconectarWiFi()
{
  wifiConectado = false;

  estadoLedVermelho = HIGH;
  digitalWrite(pinLedVermelho, estadoLedVermelho);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("WiFi Desconectado");
  lcd.setCursor(0, 1);
  lcd.print("Tentando reconectar");
}

void aoConectarMQTT()
{
  Serial.printf("Conectado ao broker %s:%d como %s\n\r", BROKER, PORTA_BROKER, CLIENT_ID);
}

void aoDesconectarMQTT()
{
  Serial.printf("Broker desconectado - as mensagens vão ser salvas em fila\n\r");
}

void aoReceberMensagemMQTT(const char *topico, const String &mensagem)
{
  Serial.printf("Recebido em: %s: %s\n\r", topico, mensagem.c_str());

  if (strcmp(topico, TOPICO_SUB[0]) == 0) //? so trata o topico de comando
    tratarJsonComando(mensagem);
}

time_t tempoAgora_posix() //pega o tempo atual do posix (timestamp)
{
  time_t agora = time(nullptr);

  if (agora < TS_MINIMO)
    return 0;

  return agora;
}

void iniciarConexao()
{
  conectividade.definirPortalAutomatico(true, NOME_PORTAL, SENHA_PORTAL, QNT_FALHAS_ABRIR_PORTAL);

  //? Registrar a funcao chamada todas que o WiFi conecta
  conectividade.registrarCallbackWiFiConectado(aoConectarWiFi);

  //? Resgistra na funcao chamada quando a conexao que existia cai
  conectividade.registrarCallbackWiFiDesconectado(aoDesconectarWiFi);

  //? Resgista a funcao chamada quando o MQTT e conectado
  conectividade.registrarCallbackMQTTConectado(aoConectarMQTT);

  //? Resgista a funcao chamada quando o MQTT e desconectado
  conectividade.registrarCallbackMQTTDesconectado(aoDesconectarMQTT);

  conectividade.configurarStatus(BASE_TOPICO "/status");

  conectividade.registrarCallbackMensagem(aoReceberMensagemMQTT);

  ConfigAWS configuracaoAWS = {BROKER, PORTA_BROKER, CLIENT_ID, CERT_CA, CERT_DISPOSITIVO, CERT_CHAVE};
  conectividade.beginAWS(WIFI_SALVO, {configuracaoAWS}, topicos);
}

void tratarJsonComando(const String &mensagem)
{
  JsonDocument doc; //? ArduinoJson v7. Na v6 troque por StaticJsonDocument<256> doc;
  DeserializationError erro = deserializeJson(doc, mensagem);

  JsonDocument resp; //? JSON de confirmacao enviado de volta
  resp["id_arCondicionado"] = ID_AR;

  //? JSON invalido: tambem avisa o emissor, senao ele ficaria sem saber
  if (erro)
  {
    Serial.printf("Erro ao interpretar o JSON: %s\n\r", erro.c_str());
    resp["status"] = "erro";
    resp["motivo"] = "json_invalido";

    String saida;
    serializeJson(resp, saida);
    Serial.printf("Resposta (handshake): %s\n\r", saida.c_str());
    //! AJUSTAR: publicar "saida" no topico /resposta (TOPICO_PUB[1]) com o seu metodo da biblioteca
    // conectividade.publicar(...);
    return;
  }

  //? id_arCondicionado e so identificacao (chave de particao/classificacao do DynamoDB).
  //? NAO filtra o comando: quem decide o destino e o topico MQTT. Aqui so registramos no Serial.
  const char *id = doc["id_arCondicionado"] | "";
  Serial.printf("Comando recebido (id_arCondicionado: '%s')\n\r", id);

  int pedidos = 0;    //? quantos comandos vieram no JSON
  int executados = 0; //? quantos realmente geraram IR

  //? Power. Campo ausente = nenhuma acao. "ligado" tem prioridade sobre "alternar"
  if (doc["ligado"].is<bool>())
  {
    pedidos++;
    if (DefinirPower(doc["ligado"].as<bool>()))
      executados++;
  }
  else if (doc["alternar"] | false)
  {
    pedidos++;
    if (LigarEDesligar())
      executados++;
  }

  //? Temperatura (ignora se o ar estiver desligado ou no limite)
  if (doc["aumentar"] | false)
  {
    pedidos++;
    if (AumentarTemperatura())
      executados++;
  }

  if (doc["diminuir"] | false)
  {
    pedidos++;
    if (DiminuirTemperatura())
      executados++;
  }

  //? Monta a confirmacao
  const char *status;
  if (pedidos == 0)
    status = "sem_comando";
  else if (executados == pedidos)
    status = "ok";
  else if (executados == 0)
    status = "ignorado";
  else
    status = "parcial";

  resp["status"] = status;
  resp["comandos_pedidos"] = pedidos;
  resp["comandos_executados"] = executados;
  resp["ligado"] = estadoPower;                          //? estado depois do comando
  resp["temperatura_configurada"] = ultimaTemperaturaSalva; //? setpoint depois do comando

  time_t agora = tempoAgora_posix();
  if (agora > 0) //? so inclui se o NTP ja sincronizou
    resp["timestamp"] = (uint32_t)agora;

  String saida;
  serializeJson(resp, saida);
  Serial.printf("Resposta (handshake): %s\n\r", saida.c_str());
  //! AJUSTAR: publicar "saida" no topico /resposta (TOPICO_PUB[1]) com o seu metodo da biblioteca
  // conectividade.publicar(...);
}