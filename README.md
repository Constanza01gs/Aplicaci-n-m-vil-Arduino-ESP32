# Aplicación móvil - Arduino UNO y ESP32

## Descripción del proyecto

Proyecto desarrollado para la Evaluación 3 de la asignatura Aplicaciones Móviles para IoT de INACAP.

Aplicación móvil es un sistema de monitoreo de temperatura y humedad ambiental que integra dispositivos IoT con una aplicación móvil Android mediante comunicación WiFi y el protocolo MQTT.

## Objetivos

- Monitorear la temperatura y humedad ambiental.
- Visualizar las mediciones en una pantalla LCD.
- Generar alertas cuando la temperatura alcance los 27 °C.
- Transmitir información a la aplicación móvil.
- Permitir el control remoto del ventilador.

## Componentes utilizados

- Arduino UNO.
- ESP32.
- Sensor DHT11.
- Pantalla LCD 16x2 con módulo I2C.
- LED verde y rojo.
- Buzzer.
- Módulo relé.
- Ventilador de 12 V.
- Protoboard y cables de conexión.

## Estructura del repositorio

- Arduino/Arduino.ino: lectura del sensor, visualización LCD, alertas y comunicación serial.
- ESP32/ESP32.ino: conexión WiFi, comunicación MQTT y control del relé.

## Tecnologías utilizadas

- Arduino IDE.
- C/C++.
- Comunicación serial UART.
- WiFi.
- MQTT.
- TLS.
- Broker EMQX.
- Android.
- Firebase Authentication.
- Cloud Firestore.

## Librerías necesarias

### Arduino UNO

- Wire.
- LiquidCrystal_I2C.
- SoftwareSerial.
- DHT sensor library.
- Adafruit Unified Sensor.

### ESP32

- WiFi.
- WiFiClientSecure.
- PubSubClient.

## Configuración

1. Instalar Arduino IDE.
2. Instalar las librerías correspondientes.
3. Instalar el paquete de placas ESP32 de Espressif Systems.
4. Configurar las credenciales WiFi en el código del ESP32.
5. Seleccionar la placa y el puerto correspondiente.
6. Cargar los códigos en los respectivos microcontroladores.

## Resultados

Durante las pruebas se logró establecer la comunicación entre Arduino UNO, ESP32 y la aplicación móvil, permitiendo transmitir mediciones reales de temperatura y humedad, además de recibir instrucciones de control.

La activación física del ventilador y el funcionamiento de los indicadores luminosos y sonoros quedaron pendientes de resolución debido a dificultades durante las pruebas de hardware.

## Seguridad

Las credenciales WiFi reales no se incluyen en este repositorio. La programación contempla comunicación MQTT mediante TLS y validación de los datos transmitidos.

## Contexto académico

- Institución: INACAP.
- Carrera: Informática.
- Asignatura: Aplicaciones Móviles para IoT.
- Evaluación: 3.
- Año: 2026.