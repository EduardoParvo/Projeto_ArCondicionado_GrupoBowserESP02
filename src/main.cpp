#include <Arduino.h>
#include <ArduinoJson.h>
#include <ConectividadeESP32.h>
#include <Botao.h>
#include <Preferences.h>
#include <LiquidCrystal_I2C.h>

void iniciarConexao();
void aoConectarWiFi();
void aoDesconectarWiFi();
void aoConectarMQTT();
void aoDesconectarMQTT();
void LigarEDesligar();
void AumentarTemperatura();
void DiminuirTemperatura();
void aoReceberMensagemMQTT(const char *topico, const String &mensagem);

//! ======================================================= PORTAL =======================================================

#define NOME_PORTAL "Portal_Bowser" //? Nome da rede para configurar o WiFi
#define SENHA_PORTAL nullptr //? Ponteiro vazio -> Sem senha
const uint8_t QNT_FALHAS_ABRIR_PORTAL = 3; //? Quantidade de tentativas de conexao para abrir o portal automaticamente
const uint32_t TEMPO_PORTAL_SEG = 120; //? Quantidade de tempo que o portal fica aberto

//! ===================================================== BROKER MQTT =====================================================

#define BROKER "a2iryx2sibomfx-ats.iot.us-east-1.amazonaws.com" // DOMAIN
#define PORTA_BROKER 8883
#define CLIENT_ID "esp32-01bowser"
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
    BASE_TOPICO "/comando", //? indice 0 -> envia os dados
};

const char *TOPICO_SUB[] = {
    BASE_TOPICO "/resposta" //? indice 0 -> recebe o comando
};

//? Informa a biblioteca sobre onde estao os topicos e suas quantidades
ConfigTopicos topicos = {TOPICO_PUB, 1, TOPICO_SUB, 1};

//! ====================================================== HARDWARE ======================================================

const int PINO_BOOT = 0;
const uint32_t TEMPO_BOTAO_ABRIR_PORTAL_MS = 3000; //? Quando o botao for apertado por 3s abre o portal
const int pinoBotaoPower = 15;
const int pinoBotaoTempUp = 16;
const int pinoBotaoTempDown = 17;

//! ====================================================== CONFIG OBJETOS BOTÃO ===================================================

Botao botaoPower(pinoBotaoPower);
Botao botaoAumentar(pinoBotaoTempUp);
Botao botaoDiminuir(pinoBotaoTempDown);

//! ====================================================== JSONDOCUMENT ===================================================

JsonDocument doc;
bool wifiConectado = false; //? true enquanto o WiFi esta conectado (atualizado pelos callbacks)

//! =================== LCD ===================

LiquidCrystal_I2C lcd(0x27, 20, 4);

//! --- Config timer ---

Preferences preferencias;
const int trintaMinutos = 1800; //? 30 minutos
long contadorTimerAC = trintaMinutos;
bool modoTimerConfiguravel = false;
unsigned long tempoInicialCooldownParaConfirmarTimer = 0;
bool estadoPower = false;

//! ---------------------

void setup()
{
  Serial.begin(115200); //? primeiro de tudo, para ver as mensagens dos proximos passos
  lcd.init();

  botaoAumentar.iniciar();
  botaoDiminuir.iniciar();
  botaoPower.iniciar();

  preferencias.begin("timer_ac", true);
  estadoPower = preferencias.getBool("power", false);
  contadorTimerAC = preferencias.getLong("contador", trintaMinutos);
  preferencias.end();

  iniciarConexao();
}

void loop()
{
  conectividade.update();

  botaoPower.atualizar();
  botaoAumentar.atualizar();
  botaoDiminuir.atualizar();

  int horas = (contadorTimerAC / 60) / 60;
  int minutos = (contadorTimerAC / 60) % 60;
  int segundos = contadorTimerAC % 60;

  if (estadoPower)
  {
    lcd.backlight();
  }
  else
  {
    lcd.clear();
    lcd.noBacklight();
  }

  if (botaoPower.pressionou())
  {
    contadorTimerAC = trintaMinutos;
    modoTimerConfiguravel = true;
    tempoInicialCooldownParaConfirmarTimer = millis();
    LigarEDesligar();

    preferencias.begin("timer_ac", false);
    preferencias.putBool("power", estadoPower);
    preferencias.putLong("contador", contadorTimerAC);
    preferencias.end();
  }

  const int tempoEsperaParaConfirmarTimer = 15000;

  if (!modoTimerConfiguravel)
  {
    if (botaoAumentar.pressionou())
      AumentarTemperatura();
    if (botaoDiminuir.pressionou())
      DiminuirTemperatura();
  }
  else
  {
    lcd.setCursor(0, 0);
    lcd.print("Timer Configuravel");
    lcd.setCursor(0, 1);

    if (contadorTimerAC >= 2 * trintaMinutos)
      lcd.print(horas); //? horas
    else
      lcd.print("0");
    lcd.print(":");
    if (minutos > 0)
      lcd.print(minutos);
    else
      lcd.print("00"); //? minutos
    lcd.print(":");
    lcd.print("00"); //? segundos
    lcd.setCursor(0, 2);
    lcd.print("Tempo restante:");
    lcd.setCursor(17, 3);
    lcd.print(tempoEsperaParaConfirmarTimer / 1000 - (millis() - tempoInicialCooldownParaConfirmarTimer) / 1000);
    lcd.print("s");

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
      lcd.clear();
    }
  }

  static unsigned long tempoInicialTimerRodando = 0;
  const int umSegundoTimerAC = 1000;

  if (millis() - tempoInicialTimerRodando >= umSegundoTimerAC && estadoPower && !modoTimerConfiguravel)
  {
    contadorTimerAC--;
    preferencias.begin("timer_ac", false);
    preferencias.putLong("contador", contadorTimerAC);
    preferencias.end();
    tempoInicialTimerRodando = millis();

    lcd.setCursor(0, 1);
    lcd.print(horas);
    lcd.print(":");
    if (minutos < 10)
      lcd.print("0");
    lcd.print(minutos);
    lcd.print(":");
    if (segundos < 10)
      lcd.print("0");
    lcd.print(segundos);
  }

  if (contadorTimerAC <= 0 && estadoPower)
  {
    estadoPower = false;
    LigarEDesligar();

    preferencias.begin("timer_ac", false);
    preferencias.putBool("power", false);
    preferencias.putLong("contador", trintaMinutos);
    preferencias.end();
  }
}

void LigarEDesligar()
{
  doc.clear();
  doc["alternar"] = true;
  String mensagemStatus;
  serializeJson(doc, mensagemStatus);
  conectividade.publicar(TOPICO_PUB[0], mensagemStatus);
}

void AumentarTemperatura()
{
  doc.clear();
  doc["aumentar"] = true;
  String mensagemAumentar;
  serializeJson(doc, mensagemAumentar);
  conectividade.publicar(TOPICO_PUB[0], mensagemAumentar);
}

void DiminuirTemperatura()
{
  doc.clear();
  doc["diminuir"] = true;
  String mensagemDiminuir;
  serializeJson(doc, mensagemDiminuir);
  conectividade.publicar(TOPICO_PUB[0], mensagemDiminuir);
}

void aoConectarWiFi()
{
  wifiConectado = true;
  //? Apos conectar o WiFi, sincroniza o horario via NTP
  configTzTime(FUSO_HORARIO, SERVIDOR_NTP_1, SERVIDOR_NTP_2);
}

void aoDesconectarWiFi()
{
  wifiConectado = false;
}

void aoConectarMQTT()
{
  Serial.printf("Conectado ao broker %s:%d como %s\n\r", BROKER, PORTA_BROKER, CLIENT_ID);
}

void aoDesconectarMQTT()
{
  Serial.printf("Broker desconectado - as mensagens vão ser salvas em fila\n\r");
}

time_t tempoAgora_posix() // pega o tempo atual do posix (timestamp)
{
  time_t agora = time(nullptr);
  
  if (agora < TS_MINIMO)
    return 0;

  return agora;
}

void aoReceberMensagemMQTT(const char *topico, const String &mensagem)
{
  Serial.printf("Recebido em: %s: %s\n\r", topico, mensagem.c_str());

  JsonDocument doc;
  DeserializationError erro = deserializeJson(doc, mensagem);
  Serial.println(erro.c_str());

  if (erro)
  {
    Serial.println("Erro de deserialização");
    return;
  }

  estadoPower = doc["ligado"];
}

void iniciarConexao()
{
  conectividade.definirPortalAutomatico(true, NOME_PORTAL, SENHA_PORTAL, QNT_FALHAS_ABRIR_PORTAL);
  conectividade.registrarCallbackWiFiConectado(aoConectarWiFi);
  conectividade.registrarCallbackWiFiDesconectado(aoDesconectarWiFi);
  conectividade.registrarCallbackMQTTConectado(aoConectarMQTT);
  conectividade.registrarCallbackMQTTDesconectado(aoDesconectarMQTT);
  conectividade.registrarCallbackMensagem(aoReceberMensagemMQTT);
  conectividade.configurarStatus(BASE_TOPICO "/status");
  ConfigAWS configuracaoAWS = {BROKER, PORTA_BROKER, CLIENT_ID, CERT_CA, CERT_DISPOSITIVO, CERT_CHAVE};
  conectividade.beginAWS(WIFI_SALVO, {configuracaoAWS}, topicos);
}