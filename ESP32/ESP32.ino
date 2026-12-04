
/*
 * ============================================================
 * SISTEMA IoT DE MONITOREO Y ALERTA DE TEMPERATURA
 * TEMPCONTROL - EVALUACION 3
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


// ============================================================
// CONFIGURACION WIFI
// ============================================================

// Reemplazar por los datos de la red WiFi.

const char* WIFI_SSID = "NOMBRE_DE_TU_WIFI";

const char* WIFI_PASSWORD = "CONTRASENA_DE_TU_WIFI";


// ============================================================
// CONFIGURACION MQTT
// ============================================================

// true: Conexion segura mediante TLS, puerto 8883.
// false: Conexion temporal de prueba, puerto 1883.

const bool USAR_TLS = true;

const char* MQTT_SERVIDOR = "broker.emqx.io";

const int MQTT_PUERTO_TLS = 8883;

const int MQTT_PUERTO_PRUEBA = 1883;

const char* MQTT_CLIENT_ID = "esp32_monitor_a7k2";


// ============================================================
// TEMAS MQTT
// ============================================================

// Los nombres deben coincidir exactamente con los
// utilizados por la aplicacion movil TempControl.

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

// Descargar certificado desde:
//
// https://assets.emqx.com/data/broker.emqx.io-ca.crt
//
// Reemplazar el contenido por el certificado PEM completo.

const char* CERTIFICADO_CA = R"EOF(
-----BEGIN CERTIFICATE-----
PEGAR_AQUI_EL_CERTIFICADO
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

WiFiClient clientePrueba;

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


// ============================================================
// SETUP
// ============================================================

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

  if (USAR_TLS) {

    clienteSeguro.setCACert(CERTIFICADO_CA);

    clienteSeguro.setHandshakeTimeout(5);

    mqtt.setClient(clienteSeguro);

    mqtt.setServer(
      MQTT_SERVIDOR,
      MQTT_PUERTO_TLS
    );
  }

  else {

    mqtt.setClient(clientePrueba);

    mqtt.setServer(
      MQTT_SERVIDOR,
      MQTT_PUERTO_PRUEBA
    );
  }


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

    if (!ntpIniciado && USAR_TLS) {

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

  if (wifiInformado) {

    wifiInformado = false;

    Serial.println("Conexion WiFi perdida.");

    // Cerrar la conexion de transporte anterior.

    if (USAR_TLS) {

      clienteSeguro.stop();
    }

    else {

      clientePrueba.stop();
    }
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


  // Esperar sincronizacion de hora antes de utilizar TLS.

  if (USAR_TLS && !horaSincronizada()) {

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

      if (USAR_TLS) {

        clienteSeguro.stop();
      }

      else {

        clientePrueba.stop();
      }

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

      if (USAR_TLS) {

        clienteSeguro.stop();
      }

      else {

        clientePrueba.stop();
      }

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

  while (Serial2.available()) {

    char caracter = Serial2.read();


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

  // Comprobar que el mensaje corresponde al ventilador.

  if (String(topic) != TOPIC_VENTILADOR_ORDEN) {

    return;
  }


  // ----------------------------------------------------------
  // OBTENER MENSAJE RECIBIDO
  // ----------------------------------------------------------

  String mensaje = "";

  if (length > 3) {

    return;
  }

  for (unsigned int i = 0; i < length; i++) {

    mensaje += (char)payload[i];
  }

  Serial.print("Orden recibida desde la app: ");
  Serial.println(mensaje);


  // ----------------------------------------------------------
  // COMANDO ON
  // ----------------------------------------------------------

  if (mensaje == "ON") {

    controlarVentilador(true);
  }


  // ----------------------------------------------------------
  // COMANDO OFF
  // ----------------------------------------------------------

  else if (mensaje == "OFF") {

    controlarVentilador(false);
  }


  // ----------------------------------------------------------
  // COMANDO NO RECONOCIDO
  // ----------------------------------------------------------

  else {

    Serial.println("Orden no reconocida.");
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
