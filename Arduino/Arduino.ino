
/*
 * ============================================================
 * SISTEMA IoT DE MONITOREO Y ALERTA DE TEMPERATURA
 * APLICACION MOVIL - EVALUACION 3
 * ARDUINO UNO
 * ============================================================
 *
 * FUNCIONAMIENTO:
 *
 * - El sensor DHT11 mide temperatura y humedad.
 *
 * - La pantalla LCD 16x2 I2C muestra la temperatura
 *   y el estado del sistema.
 *
 * - Estado NORMAL:
 *     Temperatura menor a 27 C.
 *     LED verde encendido.
 *     LED rojo apagado.
 *     Buzzer apagado.
 *
 * - Estado ALERTA:
 *     Temperatura igual o mayor a 27 C.
 *     LED verde apagado.
 *     LED rojo encendido.
 *     Buzzer activado.
 *
 * - El ESP32 reemplaza al modulo Bluetooth HC-05.
 *
 * - El Arduino transmite temperatura y humedad al ESP32
 *   mediante comunicacion serial a 9600 baudios.
 *
 * - Formato de transmision:
 *     T:24.5;H:58
 *
 * - Los datos se transmiten cada 3 segundos.
 *
 * - El ESP32 publica los datos mediante MQTT para
 *   la aplicacion movil Aplicacion movil.
 *
 * - El ESP32 controla el ventilador mediante un rele,
 *   segun las ordenes recibidas desde la aplicacion.
 *
 * - Desde el Monitor Serie se puede escribir el comando
 *   PRUEBA para comprobar manualmente el funcionamiento
 *   del LED rojo y del buzzer durante 3 segundos.
 *
 * ============================================================
 * CONEXIONES DEL CIRCUITO
 * ============================================================
 *
 * ARDUINO UNO           DHT11
 * ------------          -----
 * Pin 7          ------> S (senal)
 * 5V             ------> + (positivo)
 * GND            ------> - (negativo)
 *
 * ARDUINO UNO           LEDS
 * ------------          ----
 * Pin 8          ------> LED VERDE + resistencia 220 ohm
 * Pin 9          ------> LED ROJO  + resistencia 220 ohm
 * GND            ------> Catodo de los LEDs
 *
 * ARDUINO UNO           BUZZER
 * ------------          ------
 * Pin 10         ------> Positivo (+)
 * GND            ------> Negativo (-)
 *
 * ARDUINO UNO           LCD 16x2 I2C
 * ------------          ------------
 * 5V             ------> VCC
 * GND            ------> GND
 * A4             ------> SDA
 * A5             ------> SCL
 *
 * ARDUINO UNO           ESP32
 * ------------          -----
 * Pin 12 (TX)    ------> GPIO16 (RX2)
 *                        Mediante divisor de voltaje.
 *
 * GND            ------> GND
 *
 * Pin 11 (RX): Sin conexion.
 *
 * DIVISOR DE VOLTAJE:
 *
 * Arduino D12 --> Resistencia 1k --> Nodo --> ESP32 GPIO16
 *                                      |
 *                               Resistencia 2k
 *                                      |
 *                                     GND
 *
 * NOTA:
 *
 * El modulo rele y el ventilador son controlados
 * por el ESP32, no por el Arduino UNO.
 *
 * ============================================================
 */


// ============================================================
// LIBRERIAS
// ============================================================

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <SoftwareSerial.h>
#include <DHT.h>


// ============================================================
// DEFINICION DE PINES
// ============================================================

const int DHT_PIN   = 7;
const int LED_VERDE = 8;
const int LED_ROJO  = 9;
const int BUZZER    = 10;


// ============================================================
// CONFIGURACION DEL SENSOR DHT11
// ============================================================

#define DHTTYPE DHT11

DHT dht(DHT_PIN, DHTTYPE);


// ============================================================
// CONFIGURACION DE LA PANTALLA LCD I2C
// ============================================================

// Direccion I2C: 0x27.
// Pantalla: 16 columnas y 2 filas.

LiquidCrystal_I2C lcd(0x27, 16, 2);


// ============================================================
// CONFIGURACION DE LA COMUNICACION CON ESP32
// ============================================================

// Arduino RX (Pin 11): Sin conexion.
// Arduino TX (Pin 12): Conectado al GPIO16 del ESP32.
// Utilizar divisor de voltaje en la salida TX.

SoftwareSerial esp32(11, 12);  // RX, TX


// ============================================================
// VARIABLES
// ============================================================

float temperatura = 0.0;
float humedad = 0.0;


// Limite definido para activar la alerta.

const float LIMITE_ALERTA = 27.0;


// Estado de la lectura del sensor.

bool lecturaValida = false;


// ------------------------------------------------------------
// TEMPORIZADOR DE LECTURA
// ------------------------------------------------------------

unsigned long ultimaLectura = 0;

const unsigned long INTERVALO_LECTURA = 3000;


// ------------------------------------------------------------
// TEMPORIZADOR DE PRUEBA MANUAL
// ------------------------------------------------------------

bool pruebaActiva = false;

unsigned long inicioPrueba = 0;

const unsigned long DURACION_PRUEBA = 3000;


// ============================================================
// SETUP
// ============================================================

void setup() {

  // ----------------------------------------------------------
  // CONFIGURAR ACTUADORES
  // ----------------------------------------------------------

  pinMode(LED_VERDE, OUTPUT);
  pinMode(LED_ROJO, OUTPUT);
  pinMode(BUZZER, OUTPUT);


  // Comenzar con los actuadores apagados.

  digitalWrite(LED_VERDE, LOW);
  digitalWrite(LED_ROJO, LOW);
  digitalWrite(BUZZER, LOW);


  // ----------------------------------------------------------
  // INICIAR MONITOR SERIE
  // ----------------------------------------------------------

  Serial.begin(9600);

  Serial.setTimeout(100);


  // ----------------------------------------------------------
  // INICIAR COMUNICACION CON ESP32
  // ----------------------------------------------------------

  esp32.begin(9600);


  // ----------------------------------------------------------
  // INICIAR SENSOR DHT11
  // ----------------------------------------------------------

  dht.begin();


  // ----------------------------------------------------------
  // INICIAR PANTALLA LCD
  // ----------------------------------------------------------

  lcd.init();
  lcd.backlight();


  // ----------------------------------------------------------
  // MENSAJE INICIAL EN LCD
  // ----------------------------------------------------------

  lcd.setCursor(0, 0);
  lcd.print("MONITOR DE");

  lcd.setCursor(0, 1);
  lcd.print("TEMPERATURA");


  // ----------------------------------------------------------
  // INFORMACION INICIAL EN MONITOR SERIE
  // ----------------------------------------------------------

  Serial.println(
    "=== SISTEMA IoT DE MONITOREO DE TEMPERATURA ==="
  );

  Serial.println("Proyecto: Aplicacion movil");
  Serial.println("Sensor: DHT11");
  Serial.println("Limite de alerta: 27 C");
  Serial.println("Intervalo de lectura: 3 segundos");
  Serial.println("Comunicacion ESP32: 9600 baudios");
  Serial.println("Comando disponible: PRUEBA");

  delay(2000);

  lcd.clear();
}


// ============================================================
// LOOP
// ============================================================

void loop() {

  // ----------------------------------------------------------
  // RECIBIR COMANDOS DESDE EL MONITOR SERIE
  // ----------------------------------------------------------

  recibirMonitorSerie();


  // ----------------------------------------------------------
  // COMPROBAR ESTADO DE LA PRUEBA MANUAL
  // ----------------------------------------------------------

  actualizarPrueba();


  // ----------------------------------------------------------
  // LEER SENSOR CADA 3 SEGUNDOS
  // ----------------------------------------------------------

  if (millis() - ultimaLectura >= INTERVALO_LECTURA) {

    ultimaLectura = millis();

    leerSensor();
  }
}


// ============================================================
// LEER SENSOR DHT11
// ============================================================

void leerSensor() {

  humedad = dht.readHumidity();
  temperatura = dht.readTemperature();


  // ----------------------------------------------------------
  // COMPROBAR QUE LA LECTURA SEA CORRECTA
  // ----------------------------------------------------------

  if (isnan(temperatura) || isnan(humedad)) {

    lecturaValida = false;

    Serial.println("Error al leer el sensor DHT11.");

    if (!pruebaActiva) {

      mostrarErrorSensor();

      controlarAlerta();
    }

    // No transmitir datos invalidos al ESP32.

    return;
  }

  lecturaValida = true;


  // ----------------------------------------------------------
  // MOSTRAR DATOS EN EL MONITOR SERIE
  // ----------------------------------------------------------

  Serial.print("Temperatura: ");
  Serial.print(temperatura, 1);
  Serial.print(" C");

  Serial.print(" | Humedad: ");
  Serial.print(humedad, 0);
  Serial.print(" %");

  Serial.print(" | Estado: ");

  if (temperatura < LIMITE_ALERTA) {

    Serial.println("NORMAL");
  }

  else {

    Serial.println("ALERTA");
  }


  // ----------------------------------------------------------
  // EJECUTAR FUNCIONES DEL SISTEMA
  // ----------------------------------------------------------

  if (!pruebaActiva) {

    // Mostrar informacion en la pantalla LCD.

    mostrarTemperatura();

    // Controlar automaticamente LEDs y buzzer.

    controlarAlerta();
  }


  // ----------------------------------------------------------
  // TRANSMITIR INFORMACION AL ESP32
  // ----------------------------------------------------------

  enviarESP32();
}


// ============================================================
// MOSTRAR TEMPERATURA Y ESTADO EN LCD
// ============================================================

void mostrarTemperatura() {

  // ----------------------------------------------------------
  // PRIMERA FILA: TEMPERATURA
  // ----------------------------------------------------------

  lcd.setCursor(0, 0);
  lcd.print("                ");

  lcd.setCursor(0, 0);

  lcd.print("Temp: ");
  lcd.print(temperatura, 1);
  lcd.print(" C");


  // ----------------------------------------------------------
  // SEGUNDA FILA: ESTADO
  // ----------------------------------------------------------

  lcd.setCursor(0, 1);

  if (temperatura < LIMITE_ALERTA) {

    lcd.print("Estado: NORMAL  ");
  }

  else {

    lcd.print("Estado: ALERTA  ");
  }
}


// ============================================================
// MOSTRAR ERROR DEL SENSOR
// ============================================================

void mostrarErrorSensor() {

  lcd.setCursor(0, 0);
  lcd.print("ERROR SENSOR    ");

  lcd.setCursor(0, 1);
  lcd.print("Revisar DHT11   ");
}


// ============================================================
// CONTROL AUTOMATICO DE LA ALERTA
// ============================================================

void controlarAlerta() {

  // ----------------------------------------------------------
  // LECTURA INVALIDA
  // ----------------------------------------------------------

  if (!lecturaValida) {

    digitalWrite(LED_VERDE, LOW);
    digitalWrite(LED_ROJO, LOW);
    digitalWrite(BUZZER, LOW);

    return;
  }


  // ----------------------------------------------------------
  // ESTADO NORMAL
  // ----------------------------------------------------------

  if (temperatura < LIMITE_ALERTA) {

    // Encender LED verde.

    digitalWrite(LED_VERDE, HIGH);


    // Apagar LED rojo.

    digitalWrite(LED_ROJO, LOW);


    // Apagar buzzer.

    digitalWrite(BUZZER, LOW);
  }


  // ----------------------------------------------------------
  // ESTADO DE ALERTA
  // ----------------------------------------------------------

  else {

    // Apagar LED verde.

    digitalWrite(LED_VERDE, LOW);


    // Encender LED rojo.

    digitalWrite(LED_ROJO, HIGH);


    // Activar buzzer.

    digitalWrite(BUZZER, HIGH);
  }
}


// ============================================================
// PRUEBA MANUAL DE LOS ACTUADORES
// ============================================================

void realizarPrueba() {

  pruebaActiva = true;

  inicioPrueba = millis();


  // Mostrar mensaje de prueba en LCD.

  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("PRUEBA MANUAL");

  lcd.setCursor(0, 1);
  lcd.print("ALERTA ACTIVA");


  // Apagar LED verde.

  digitalWrite(LED_VERDE, LOW);


  // Encender LED rojo.

  digitalWrite(LED_ROJO, HIGH);


  // Activar buzzer.

  digitalWrite(BUZZER, HIGH);

  Serial.println("Prueba de alerta activada.");
}


// ============================================================
// FINALIZAR PRUEBA MANUAL
// ============================================================

void actualizarPrueba() {

  // Comprobar si transcurrieron los 3 segundos.

  if (pruebaActiva &&
      millis() - inicioPrueba >= DURACION_PRUEBA) {

    pruebaActiva = false;


    // Regresar al funcionamiento automatico.

    controlarAlerta();


    // Recuperar la informacion normal del LCD.

    lcd.clear();

    if (lecturaValida) {

      mostrarTemperatura();
    }

    else {

      mostrarErrorSensor();
    }

    Serial.println("Prueba finalizada.");
  }
}


// ============================================================
// RECIBIR COMANDOS DESDE EL MONITOR SERIE
// ============================================================

void recibirMonitorSerie() {

  // Verificar si se escribio informacion desde el computador.

  if (Serial.available()) {

    // Leer el comando hasta encontrar un salto de linea.

    String comando = Serial.readStringUntil('\n');


    // Eliminar espacios y saltos de linea.

    comando.trim();


    // Convertir el texto a mayusculas.

    comando.toUpperCase();


    // Mostrar el comando recibido.

    Serial.print("Comando recibido: ");
    Serial.println(comando);


    // --------------------------------------------------------
    // COMANDO PRUEBA
    // --------------------------------------------------------

    if (comando == "PRUEBA") {

      realizarPrueba();
    }


    // --------------------------------------------------------
    // COMANDO NO RECONOCIDO
    // --------------------------------------------------------

    else if (comando.length() > 0) {

      Serial.println("Comando no reconocido.");
      Serial.println("Use: PRUEBA");
    }
  }
}


// ============================================================
// ENVIAR INFORMACION AL ESP32
// ============================================================

void enviarESP32() {

  if (!lecturaValida) {

    return;
  }


  // ----------------------------------------------------------
  // ENVIAR TEMPERATURA
  // ----------------------------------------------------------

  esp32.print("T:");
  esp32.print(temperatura, 1);


  // ----------------------------------------------------------
  // ENVIAR HUMEDAD
  // ----------------------------------------------------------

  esp32.print(";H:");
  esp32.print(humedad, 0);


  // Finalizar mensaje con salto de linea.

  esp32.print('\n');


  // ----------------------------------------------------------
  // MOSTRAR INFORMACION ENVIADA EN MONITOR SERIE
  // ----------------------------------------------------------

  Serial.print("Datos enviados al ESP32: T:");
  Serial.print(temperatura, 1);

  Serial.print(";H:");
  Serial.println(humedad, 0);
}
