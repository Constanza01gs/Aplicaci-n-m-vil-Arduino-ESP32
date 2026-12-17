
/*
 * ============================================================
 * SISTEMA IoT DE MONITOREO Y ALERTA DE TEMPERATURA
 * MONITORTEMPERATURA - EVALUACION 4
 * ESP32 - WIFI Y MQTT
 * ============================================================
 *
 * FUNCIONAMIENTO:
 *
 * - Recibir temperatura y humedad desde Arduino UNO
 *   mediante comunicacion serial a 9600 baudios.
 *
 * - Formato de recepcion:
 *     T:24.5;H:58
 *
 * - Establecer conexion con una red WiFi de 2.4 GHz.
 *
 * - Conectarse al broker MQTT EMQX mediante TLS.
 *
 * - Publicar temperatura y humedad para la aplicacion
 *   movil TempControl.
 *
 * - Recibir ordenes ON y OFF desde la aplicacion.
 *
 * - Controlar el ventilador mediante un modulo rele.
 *
 * - Publicar el estado del ventilador.
 *
 * - Informar si el dispositivo esta online u offline.
 *
 * - Reconectar automaticamente al WiFi y al broker.
 *
 * ============================================================
 * CONEXIONES DEL CIRCUITO
 * ============================================================
 *
 * ESP32                  ARDUINO UNO
 * -----                  ------------
 * GPIO16 (RX2)    <------ Pin 12 (TX)
 *                         Mediante divisor de voltaje.
 *
 * GND             ------> GND
 *
 * GPIO17 (TX2): Sin conexion.
 *
 * ESP32                  MODULO RELE
 * -----                  -----------
 * GPIO23          ------> S (senal)
 *                         Mediante interfaz compatible
 *                         con logica de 3.3 V.
 *
 * GND             ------> GND
 *
 * El modulo rele recibe alimentacion de 5 V.
 *
 * El ventilador requiere una fuente de alimentacion
 * adecuada a sus especificaciones electricas.
 *
 * ============================================================
 */


// ============================================================
// LIBRERIAS
// ============================================================

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <time.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>


// ============================================================
// CONFIGURACION WIFI
// ============================================================

// Reemplazar por los datos de la red WiFi.

const char* WIFI_SSID = "NOMBRE_DE_TU_WIFI";

const char* WIFI_PASSWORD = "CONTRASENA_DE_TU_WIFI";


// ============================================================
// CONFIGURACION MQTT
// ============================================================

// Conexion exclusiva mediante MQTT sobre TLS.

const char* MQTT_SERVIDOR = "broker.emqx.io";

const int MQTT_PUERTO_TLS = 8883;


const char* MQTT_CLIENT_ID = "esp32_monitor_a7k2";


// ============================================================
// TEMAS MQTT
// ============================================================

// Los nombres deben coincidir exactamente con los
// utilizados por la aplicacion movil MonitorTemperatura.

const char* TOPIC_TEMPERATURA =
  "monitor_a7k2/temperatura";

const char* TOPIC_HUMEDAD =
  "monitor_a7k2/humedad";

const char* TOPIC_VENTILADOR_ESTADO =
  "monitor_a7k2/ventilador/estado";

const char* TOPIC_VENTILADOR_ORDEN =
  "monitor_a7k2/ventilador/orden";

const char* TOPIC_CONEXION =
  "monitor_a7k2/conexion";


// ============================================================
// CERTIFICADO TLS
// ============================================================

// Certificado CA publicado por EMQX:
// https://assets.emqx.com/data/broker.emqx.io-ca.crt
// Certificado raiz DigiCert Global Root CA.

const char* CERTIFICADO_CA = R"EOF(
-----BEGIN CERTIFICATE-----
MIIDrzCCApegAwIBAgIQCDvgVpBCRrGhdWrJWZHHSjANBgkqhkiG9w0BAQUFADBh
MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3
d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBD
QTAeFw0wNjExMTAwMDAwMDBaFw0zMTExMTAwMDAwMDBaMGExCzAJBgNVBAYTAlVT
MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j
b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IENBMIIBIjANBgkqhkiG
9w0BAQEFAAOCAQ8AMIIBCgKCAQEA4jvhEXLeqKTTo1eqUKKPC3eQyaKl7hLOllsB
CSDMAZOnTjC3U/dDxGkAV53ijSLdhwZAAIEJzs4bg7/fzTtxRuLWZscFs3YnFo97
nh6Vfe63SKMI2tavegw5BmV/Sl0fvBf4q77uKNd0f3p4mVmFaG5cIzJLv07A6Fpt
43C/dxC//AH2hdmoRBBYMql1GNXRor5H4idq9Joz+EkIYIvUX7Q6hL+hqkpMfT7P
T19sdl6gSzeRntwi5m3OFBqOasv+zbMUZBfHWymeMr/y7vrTC0LUq7dBMtoM1O/4
gdW7jVg/tRvoSSiicNoxBN33shbyTApOB6jtSj1etX+jkMOvJwIDAQABo2MwYTAO
BgNVHQ8BAf8EBAMCAYYwDwYDVR0TAQH/BAUwAwEB/zAdBgNVHQ4EFgQUA95QNVbR
TLtm8KPiGxvDl7I90VUwHwYDVR0jBBgwFoAUA95QNVbRTLtm8KPiGxvDl7I90VUw
DQYJKoZIhvcNAQEFBQADggEBAMucN6pIExIK+t1EnE9SsPTfrgT1eXkIoyQY/Esr
hMAtudXH/vTBH1jLuG2cenTnmCmrEbXjcKChzUyImZOMkXDiqw8cvpOp/2PV5Adg
06O/nVsJ8dWO41P0jmP6P6fbtGbfYmbW0W5BjfIttep3Sp+dWOIrWcBAI+0tKIJF
PnlUkiaY4IBIqDfv8NZ5YBberOgOzW6sRBc4L0na4UU+Krk2U886UAb3LujEV0ls
YSEY1QSteDwsOoBrp+uvFRTp2InBuThs4pFsiv9kuXclVzDAGySj4dzp30d8tbQk
CAUw7C29C79Fv1C5qfPrmAESrciIxpg0X40KPMbp1ZWVbd4=
-----END CERTIFICATE-----
)EOF";


// ============================================================
// DEFINICION DE PINES
// ============================================================

const int RX_ARDUINO = 16;

const int TX_ARDUINO = 17;

const int RELE = 23;


// ============================================================
// CONFIGURACION DEL MODULO RELE
// ============================================================

// Configuracion inicial para un modulo activo en LOW.
// Confirmar segun el modulo y la interfaz utilizada.

const int RELE_ACTIVO = LOW;

const int RELE_INACTIVO = HIGH;


// ============================================================
// CONFIGURACION DE CLIENTES WIFI Y MQTT
// ============================================================

WiFiClientSecure clienteSeguro;


PubSubClient mqtt;


// ============================================================
// VARIABLES
// ============================================================

float temperatura = 0.0;

float humedad = 0.0;

bool ventiladorEncendido = false;

String datosArduino = "";

bool wifiInformado = false;

bool ntpIniciado = false;

bool estadoPendiente = true;


// ------------------------------------------------------------
// TEMPORIZADORES DE RECONEXION
// ------------------------------------------------------------

unsigned long ultimoIntentoWiFi = 0;

unsigned long ultimoIntentoMQTT = 0;

const unsigned long INTERVALO_RECONEXION = 5000;

// Una trama UART incompleta no se conserva indefinidamente.
const unsigned long TIEMPO_TRAMA_MS = 1000;


// ============================================================
// SETUP
// ============================================================

void activarEstadoSeguro();
void controlarVentilador(bool encender);

void setup() {

  // ----------------------------------------------------------
  // INICIAR MONITOR SERIE
  // ----------------------------------------------------------

  Serial.begin(115200);


  // ----------------------------------------------------------
  // INICIAR COMUNICACION CON ARDUINO UNO
  // ----------------------------------------------------------

  Serial2.setRxBufferSize(512);

  Serial2.begin(
    9600,
    SERIAL_8N1,
    RX_ARDUINO,
    TX_ARDUINO
  );

  datosArduino.reserve(64);


  // ----------------------------------------------------------
  // CONFIGURAR MODULO RELE
  // ----------------------------------------------------------

  digitalWrite(RELE, RELE_INACTIVO);

  pinMode(RELE, OUTPUT);


  // ----------------------------------------------------------
  // CONFIGURAR WIFI
  // ----------------------------------------------------------

  WiFi.mode(WIFI_STA);

  WiFi.setAutoReconnect(true);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);


  // ----------------------------------------------------------
  // CONFIGURAR MQTT
  // ----------------------------------------------------------

  clienteSeguro.setCACert(CERTIFICADO_CA);
  clienteSeguro.setHandshakeTimeout(5);

  mqtt.setClient(clienteSeguro);
  mqtt.setServer(MQTT_SERVIDOR, MQTT_PUERTO_TLS);


  // Configurar funcion para recibir mensajes MQTT.

  mqtt.setCallback(recibirMQTT);


  // Configurar tiempos de comunicacion.

  mqtt.setSocketTimeout(3);

  mqtt.setKeepAlive(15);


  // ----------------------------------------------------------
  // INFORMACION INICIAL EN MONITOR SERIE
  // ----------------------------------------------------------

  Serial.println("======================================");
  Serial.println("TEMPCONTROL - ESP32");
  Serial.println("======================================");

  Serial.println("Comunicacion serial iniciada.");
  Serial.println("Velocidad serial: 9600 baudios");
  Serial.println("Ventilador inicialmente apagado.");
  Serial.println("Conectando a WiFi...");
}


// ============================================================
// LOOP
// ============================================================

void loop() {

  // ----------------------------------------------------------
  // FAIL-SAFE: ante perdida de una conexion detectada,
  // pasar al estado de reposo del prototipo (ventilador OFF).
  // ----------------------------------------------------------

  if (WiFi.status() != WL_CONNECTED || !mqtt.connected()) {
    activarEstadoSeguro();
  }

  // ----------------------------------------------------------
  // RECIBIR INFORMACION DESDE ARDUINO UNO
  // ----------------------------------------------------------

  recibirArduino();


  // ----------------------------------------------------------
  // MANTENER CONEXION WIFI
  // ----------------------------------------------------------

  mantenerWiFi();


  // ----------------------------------------------------------
  // MANTENER CONEXION MQTT
  // ----------------------------------------------------------

  if (WiFi.status() == WL_CONNECTED) {

    mantenerMQTT();

    if (mqtt.connected()) {

      // Procesar mensajes recibidos desde el broker.

      mqtt.loop();

      // Comprobar si la conexion se perdio durante mqtt.loop().
      if (!mqtt.connected() || WiFi.status() != WL_CONNECTED) {
        activarEstadoSeguro();
        return;
      }

      // Publicar estado pendiente del ventilador.

      if (estadoPendiente) {

        publicarEstadoVentilador();
      }
    }
  }
}


// ============================================================
// MANTENER CONEXION WIFI
// ============================================================

void mantenerWiFi() {

  // ----------------------------------------------------------
  // WIFI CONECTADO
  // ----------------------------------------------------------

  if (WiFi.status() == WL_CONNECTED) {

    if (!wifiInformado) {

      wifiInformado = true;

      Serial.println("WiFi conectado correctamente.");

      Serial.print("Direccion IP: ");
      Serial.println(WiFi.localIP());
    }


    // --------------------------------------------------------
    // SINCRONIZAR HORA MEDIANTE NTP
    // --------------------------------------------------------

    if (!ntpIniciado) {

      configTime(
        0,
        0,
        "pool.ntp.org",
        "time.google.com"
      );

      ntpIniciado = true;

      Serial.println("Sincronizando hora mediante NTP...");
    }

    return;
  }


  // ----------------------------------------------------------
  // WIFI DESCONECTADO
  // ----------------------------------------------------------

  activarEstadoSeguro();

  if (wifiInformado) {

    wifiInformado = false;

    Serial.println("Conexion WiFi perdida.");

    // Cerrar la conexion de transporte anterior.

    clienteSeguro.stop();
  }


  // ----------------------------------------------------------
  // INTENTAR RECONECTAR WIFI
  // ----------------------------------------------------------

  if (millis() - ultimoIntentoWiFi >=
      INTERVALO_RECONEXION) {

    ultimoIntentoWiFi = millis();

    Serial.println("Reconectando WiFi...");

    WiFi.reconnect();
  }
}


// ============================================================
// COMPROBAR SINCRONIZACION DE HORA
// ============================================================

bool horaSincronizada() {

  time_t ahora = time(nullptr);

  // Comprobar que el reloj tenga una fecha valida.

  return ahora > 1704067200;
}


// ============================================================
// MANTENER CONEXION MQTT
// ============================================================

void mantenerMQTT() {

  if (mqtt.connected()) {

    return;
  }

  // Desactivar el actuador antes de cualquier nuevo intento.
  activarEstadoSeguro();

  // Esperar sincronizacion de hora antes de utilizar TLS.

  if (!horaSincronizada()) {

    return;
  }


  // ----------------------------------------------------------
  // INTENTAR CONEXION CADA 5 SEGUNDOS
  // ----------------------------------------------------------

  if (millis() - ultimoIntentoMQTT <
      INTERVALO_RECONEXION) {

    return;
  }

  ultimoIntentoMQTT = millis();

  Serial.println("Conectando al broker MQTT...");


  // ----------------------------------------------------------
  // CONECTAR CON LAST WILL
  // ----------------------------------------------------------

  // Si el ESP32 se desconecta inesperadamente,
  // el broker publica offline con QoS 1 y retain.

  bool conectado = mqtt.connect(
    MQTT_CLIENT_ID,
    TOPIC_CONEXION,
    1,
    true,
    "offline"
  );


  // ----------------------------------------------------------
  // CONEXION CORRECTA
  // ----------------------------------------------------------

  if (conectado) {

    Serial.println("Broker MQTT conectado.");


    // Suscribirse a las ordenes del ventilador con QoS 1.

    bool suscrito = mqtt.subscribe(
      TOPIC_VENTILADOR_ORDEN,
      1
    );

    if (!suscrito) {

      Serial.println("Error al solicitar suscripcion.");

      clienteSeguro.stop();

      return;
    }

    Serial.println("Solicitud de suscripcion enviada.");


    // Publicar estado de conexion como mensaje retenido.

    bool publicado = mqtt.publish(
      TOPIC_CONEXION,
      "online",
      true
    );

    if (!publicado) {

      Serial.println("Error al publicar conexion.");

      clienteSeguro.stop();

      return;
    }

    Serial.println("Estado de conexion: online");


    // Publicar estado actual del ventilador.

    estadoPendiente = true;

    publicarEstadoVentilador();
  }


  // ----------------------------------------------------------
  // ERROR DE CONEXION
  // ----------------------------------------------------------

  else {

    Serial.print("Error MQTT. Codigo: ");
    Serial.println(mqtt.state());
  }
}


// ============================================================
// RECIBIR INFORMACION DESDE ARDUINO UNO
// ============================================================

void recibirArduino() {

  static bool descartarLinea = false;
  static unsigned long ultimoCaracter = 0;

  if (datosArduino.length() > 0 &&
      millis() - ultimoCaracter >= TIEMPO_TRAMA_MS) {
    datosArduino = "";
    descartarLinea = true;  // descartar el resto hasta el siguiente salto de linea
    Serial.println("Trama serial incompleta descartada.");
  }

  while (Serial2.available()) {

    char caracter = Serial2.read();
    ultimoCaracter = millis();

    // Descartar caracteres de control inesperados para evitar
    // interpretar tramas truncadas o con bytes nulos.
    if (caracter != '\n' && caracter != '\r' &&
        (caracter < 32 || caracter > 126)) {
      datosArduino = "";
      descartarLinea = true;
      continue;
    }


    // --------------------------------------------------------
    // PROCESAR MENSAJE COMPLETO
    // --------------------------------------------------------

    if (caracter == '\n') {

      if (!descartarLinea) {

        datosArduino.trim();

        procesarDatosArduino(datosArduino);
      }

      datosArduino = "";

      descartarLinea = false;
    }


    // --------------------------------------------------------
    // GUARDAR CARACTERES RECIBIDOS
    // --------------------------------------------------------

    else if (caracter != '\r' && !descartarLinea) {

      if (datosArduino.length() < 64) {

        datosArduino += caracter;
      }

      else {

        datosArduino = "";

        descartarLinea = true;
      }
    }
  }
}


// ============================================================
// PROCESAR INFORMACION DEL ARDUINO
// ============================================================

void procesarDatosArduino(String datos) {

  // Formato esperado:
  // T:24.5;H:58


  // ----------------------------------------------------------
  // COMPROBAR FORMATO DEL MENSAJE
  // ----------------------------------------------------------

  if (!datos.startsWith("T:")) {

    return;
  }

  int posicionHumedad = datos.indexOf(";H:");

  if (posicionHumedad == -1) {

    return;
  }


  // ----------------------------------------------------------
  // EXTRAER TEMPERATURA
  // ----------------------------------------------------------

  String textoTemperatura = datos.substring(
    2,
    posicionHumedad
  );


  // ----------------------------------------------------------
  // EXTRAER HUMEDAD
  // ----------------------------------------------------------

  String textoHumedad = datos.substring(
    posicionHumedad + 3
  );


  // ----------------------------------------------------------
  // CONVERTIR DATOS A VALORES NUMERICOS
  // ----------------------------------------------------------

  char* finTemperatura;

  char* finHumedad;

  float nuevaTemperatura = strtof(
    textoTemperatura.c_str(),
    &finTemperatura
  );

  long nuevaHumedad = strtol(
    textoHumedad.c_str(),
    &finHumedad,
    10
  );


  // ----------------------------------------------------------
  // VALIDAR DATOS RECIBIDOS
  // ----------------------------------------------------------

  if (textoTemperatura.length() == 0 ||
      textoHumedad.length() == 0 ||
      *finTemperatura != '\0' ||
      *finHumedad != '\0' ||
      !isfinite(nuevaTemperatura) ||
      nuevaHumedad < 0 ||
      nuevaHumedad > 100) {

    Serial.println("Datos seriales invalidos.");

    return;
  }

  temperatura = nuevaTemperatura;

  humedad = nuevaHumedad;


  // ----------------------------------------------------------
  // MOSTRAR INFORMACION EN MONITOR SERIE
  // ----------------------------------------------------------

  Serial.print("Datos recibidos del Arduino: ");
  Serial.println(datos);

  Serial.print("Temperatura: ");
  Serial.print(temperatura, 1);
  Serial.print(" C");

  Serial.print(" | Humedad: ");
  Serial.print(humedad, 0);
  Serial.println(" %");


  // ----------------------------------------------------------
  // PUBLICAR INFORMACION EN MQTT
  // ----------------------------------------------------------

  if (mqtt.connected()) {

    publicarMediciones();
  }
}


// ============================================================
// PUBLICAR TEMPERATURA Y HUMEDAD
// ============================================================

void publicarMediciones() {

  String textoTemperatura = String(temperatura, 1);

  String textoHumedad = String(humedad, 0);


  // ----------------------------------------------------------
  // PUBLICAR TEMPERATURA
  // ----------------------------------------------------------

  // Enviar solamente el valor numerico, sin unidades.

  bool temperaturaEnviada = mqtt.publish(
    TOPIC_TEMPERATURA,
    textoTemperatura.c_str()
  );


  // ----------------------------------------------------------
  // PUBLICAR HUMEDAD
  // ----------------------------------------------------------

  // Enviar solamente el valor numerico, sin porcentaje.

  bool humedadEnviada = mqtt.publish(
    TOPIC_HUMEDAD,
    textoHumedad.c_str()
  );


  // ----------------------------------------------------------
  // MOSTRAR RESULTADO DE PUBLICACION
  // ----------------------------------------------------------

  if (temperaturaEnviada && humedadEnviada) {

    Serial.println("Mediciones enviadas a MQTT.");
  }

  else {

    Serial.println("Error al publicar mediciones.");
  }
}


// ============================================================
// RECIBIR MENSAJES MQTT
// ============================================================

void recibirMQTT(
  char* topic,
  byte* payload,
  unsigned int length
) {

  // Aceptar ordenes solo en el topic esperado y con enlace activo.
  if (topic == nullptr || payload == nullptr ||
      strcmp(topic, TOPIC_VENTILADOR_ORDEN) != 0 ||
      WiFi.status() != WL_CONNECTED || !mqtt.connected()) {
    return;
  }

  // Comparar los bytes completos: no aceptar mensajes parciales,
  // caracteres adicionales ni bytes nulos.
  if (length == 2 && memcmp(payload, "ON", 2) == 0) {
    Serial.println("Orden recibida desde la app: ON");
    controlarVentilador(true);
  }
  else if (length == 3 && memcmp(payload, "OFF", 3) == 0) {
    Serial.println("Orden recibida desde la app: OFF");
    controlarVentilador(false);
  }
  else {
    Serial.println("Orden no reconocida. No se modifica el rele.");
  }
}


// ============================================================
// CONTROLAR VENTILADOR MEDIANTE RELE
// ============================================================

void controlarVentilador(bool encender) {

  ventiladorEncendido = encender;


  // ----------------------------------------------------------
  // ENCENDER VENTILADOR
  // ----------------------------------------------------------

  if (encender) {

    digitalWrite(RELE, RELE_ACTIVO);

    Serial.println("Ventilador ENCENDIDO");
  }


  // ----------------------------------------------------------
  // APAGAR VENTILADOR
  // ----------------------------------------------------------

  else {

    digitalWrite(RELE, RELE_INACTIVO);

    Serial.println("Ventilador APAGADO");
  }


  // Indicar que el estado debe publicarse en MQTT.

  estadoPendiente = true;
}


// ============================================================
// ESTADO DE REPOSO ANTE PERDIDA DE CONEXION
// ============================================================
// OFF se adopta para este prototipo de laboratorio.
// En una instalacion industrial debe definirse segun el analisis de riesgo.

void activarEstadoSeguro() {
  if (ventiladorEncendido) {
    controlarVentilador(false);
    Serial.println("Fail-safe: ventilador apagado por perdida de conexion.");
  }
}


// ============================================================
// PUBLICAR ESTADO DEL VENTILADOR
// ============================================================

void publicarEstadoVentilador() {

  if (!mqtt.connected()) {

    return;
  }

  const char* estado;


  // ----------------------------------------------------------
  // OBTENER ESTADO ACTUAL
  // ----------------------------------------------------------

  if (ventiladorEncendido) {

    estado = "ON";
  }

  else {

    estado = "OFF";
  }


  // ----------------------------------------------------------
  // PUBLICAR ESTADO COMO MENSAJE RETENIDO
  // ----------------------------------------------------------

  bool publicado = mqtt.publish(
    TOPIC_VENTILADOR_ESTADO,
    estado,
    true
  );


  // ----------------------------------------------------------
  // MOSTRAR RESULTADO
  // ----------------------------------------------------------

  if (publicado) {

    estadoPendiente = false;

    Serial.print("Estado publicado: ");
    Serial.println(estado);
  }

  else {

    Serial.println("Error al publicar estado.");
  }
}
