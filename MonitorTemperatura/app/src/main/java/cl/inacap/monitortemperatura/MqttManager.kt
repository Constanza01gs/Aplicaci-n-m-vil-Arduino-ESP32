package cl.inacap.monitortemperatura

import android.os.Handler
import android.os.Looper
import android.util.Log
import com.google.firebase.auth.FirebaseAuth
import com.google.firebase.firestore.FieldValue
import com.google.firebase.firestore.FirebaseFirestore
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.update
import org.eclipse.paho.client.mqttv3.IMqttDeliveryToken
import org.eclipse.paho.client.mqttv3.MqttCallbackExtended
import org.eclipse.paho.client.mqttv3.MqttClient
import org.eclipse.paho.client.mqttv3.MqttConnectOptions
import org.eclipse.paho.client.mqttv3.MqttMessage
import org.eclipse.paho.client.mqttv3.persist.MemoryPersistence

enum class EstadoConexion { CONECTANDO, CONECTADO, DESCONECTADO, ERROR }

data class DatosSensor(
    val temperatura: String = "--",
    val humedad: String = "--",
    val ventilador: String = "SIN INFORMACIÓN",
    val dispositivoConectado: Boolean = false,
    val estadoBroker: EstadoConexion = EstadoConexion.DESCONECTADO,
    val mensajeError: String = ""
) {
    val brokerConectado: Boolean get() = estadoBroker == EstadoConexion.CONECTADO
}

object MqttManager {
    private const val TAG = "MqttManager"
    private const val BROKER = "ssl://broker.emqx.io:8883"
    private const val PREFIJO = "monitor_a7k2"
    private const val T_TEMP = "$PREFIJO/temperatura"
    private const val T_HUM = "$PREFIJO/humedad"
    private const val T_VENT_ESTADO = "$PREFIJO/ventilador/estado"
    private const val T_VENT_ORDEN = "$PREFIJO/ventilador/orden"
    private const val T_CONEXION = "$PREFIJO/conexion"

    private const val INTERVALO_GUARDADO_MS = 30_000L
    private const val TIEMPO_SIN_DATOS_MS = 15_000L
    private const val REVISION_MS = 5_000L
    private const val TEMP_MIN = 0.0
    private const val TEMP_MAX = 60.0

    private val _datos = MutableStateFlow(DatosSensor())
    val datos: StateFlow<DatosSensor> = _datos

    private var cliente: MqttClient? = null
    private var ultimoGuardado = 0L
    private var ultimaLectura = 0L
    private val manejador = Handler(Looper.getMainLooper())

    // Si dejan de llegar lecturas válidas, la pantalla no muestra datos viejos
    private val vigilante = object : Runnable {
        override fun run() {
            val sinDatos = ultimaLectura != 0L &&
                    System.currentTimeMillis() - ultimaLectura > TIEMPO_SIN_DATOS_MS
            if (sinDatos) {
                ultimaLectura = 0L
                _datos.update { it.copy(temperatura = "--", humedad = "--") }
            }
            manejador.postDelayed(this, REVISION_MS)
        }
    }

    fun conectar() {
        if (cliente != null) return
        _datos.update { it.copy(estadoBroker = EstadoConexion.CONECTANDO, mensajeError = "") }
        manejador.removeCallbacks(vigilante)
        manejador.postDelayed(vigilante, REVISION_MS)
        Thread {
            try {
                val c = MqttClient(BROKER, MqttClient.generateClientId(), MemoryPersistence())
                c.setCallback(object : MqttCallbackExtended {
                    override fun connectComplete(reconnect: Boolean, serverURI: String?) {
                        val suscrito = try {
                            c.subscribe(
                                arrayOf(T_TEMP, T_HUM, T_VENT_ESTADO, T_CONEXION),
                                intArrayOf(1, 1, 1, 1)
                            )
                            true
                        } catch (e: Exception) {
                            Log.e(TAG, "Error al suscribirse", e)
                            false
                        }
                        _datos.update {
                            if (suscrito) {
                                it.copy(estadoBroker = EstadoConexion.CONECTADO, mensajeError = "")
                            } else {
                                it.copy(
                                    estadoBroker = EstadoConexion.ERROR,
                                    mensajeError = "No se pudo suscribir a los temas del dispositivo."
                                )
                            }
                        }
                    }

                    override fun connectionLost(cause: Throwable?) {
                        // Sin conexión válida: se limpia todo el estado
                        ultimaLectura = 0L
                        _datos.update {
                            DatosSensor(
                                estadoBroker = EstadoConexion.DESCONECTADO,
                                mensajeError = "Se perdió la conexión. Reintentando..."
                            )
                        }
                    }

                    override fun messageArrived(topic: String?, message: MqttMessage?) {
                        procesarMensaje(topic, message?.toString())
                    }

                    override fun deliveryComplete(token: IMqttDeliveryToken?) {}
                })
                val opciones = MqttConnectOptions().apply {
                    isCleanSession = true
                    isAutomaticReconnect = true
                    connectionTimeout = 10
                    keepAliveInterval = 30
                }
                cliente = c
                c.connect(opciones)
            } catch (e: Exception) {
                Log.e(TAG, "Error de conexión MQTT", e)
                cliente = null
                _datos.update {
                    it.copy(
                        estadoBroker = EstadoConexion.ERROR,
                        mensajeError = "No se pudo conectar con el broker. Verifique su conexión a Internet."
                    )
                }
            }
        }.start()
    }

    // Valida cada mensaje: lo incompleto, fuera de rango o desconocido se ignora
    private fun procesarMensaje(topic: String?, texto: String?) {
        val valor = texto?.trim()
        if (topic == null || valor.isNullOrEmpty()) return

        when (topic) {
            T_TEMP -> {
                val t = valor.toDoubleOrNull()
                if (t == null || t.isNaN() || t < TEMP_MIN || t > TEMP_MAX) {
                    Log.w(TAG, "Temperatura inválida ignorada: $valor")
                    return
                }
                ultimaLectura = System.currentTimeMillis()
                _datos.update { it.copy(temperatura = valor) }
                guardarLectura()
            }
            T_HUM -> {
                val h = valor.toDoubleOrNull()
                if (h == null || h.isNaN() || h < 0.0 || h > 100.0) {
                    Log.w(TAG, "Humedad inválida ignorada: $valor")
                    return
                }
                _datos.update { it.copy(humedad = valor) }
            }
            T_VENT_ESTADO -> when (valor) {
                "ON" -> _datos.update { it.copy(ventilador = "ENCENDIDO") }
                "OFF" -> _datos.update { it.copy(ventilador = "APAGADO") }
                else -> Log.w(TAG, "Estado de ventilador inválido ignorado: $valor")
            }
            T_CONEXION -> when (valor) {
                "online" -> _datos.update { it.copy(dispositivoConectado = true) }
                "offline" -> {
                    ultimaLectura = 0L
                    _datos.update {
                        it.copy(
                            temperatura = "--",
                            humedad = "--",
                            ventilador = "SIN INFORMACIÓN",
                            dispositivoConectado = false
                        )
                    }
                }
                else -> Log.w(TAG, "Estado de conexión inválido ignorado: $valor")
            }
        }
    }

    private fun guardarLectura() {
        val uid = FirebaseAuth.getInstance().currentUser?.uid ?: return
        val d = _datos.value
        val t = d.temperatura.toDoubleOrNull() ?: return
        val ahora = System.currentTimeMillis()
        if (ahora - ultimoGuardado < INTERVALO_GUARDADO_MS) return
        ultimoGuardado = ahora

        val lectura = hashMapOf<String, Any>(
            "temperatura" to t,
            "estado" to if (t >= 27.0) "ALERTA" else "NORMAL",
            "fecha" to FieldValue.serverTimestamp()
        )
        d.humedad.toDoubleOrNull()?.let { lectura["humedad"] = it }

        FirebaseFirestore.getInstance()
            .collection("usuarios").document(uid)
            .collection("lecturas")
            .add(lectura)
            .addOnFailureListener { e -> Log.w(TAG, "No se pudo guardar la lectura", e) }
    }

    // Solo se envía si la orden es válida y hay conexión con el broker Y con el dispositivo
    fun enviarOrdenVentilador(orden: String, alTerminar: (Boolean) -> Unit) {
        val d = _datos.value
        val c = cliente
        val valida = (orden == "ON" || orden == "OFF") &&
                c != null && c.isConnected && d.brokerConectado && d.dispositivoConectado
        if (!valida) {
            alTerminar(false)
            return
        }
        Thread {
            val ok = try {
                c!!.publish(T_VENT_ORDEN, MqttMessage(orden.toByteArray()).apply { qos = 1 })
                true
            } catch (e: Exception) {
                Log.w(TAG, "No se pudo enviar la orden", e)
                false
            }
            Handler(Looper.getMainLooper()).post { alTerminar(ok) }
        }.start()
    }

    fun desconectar() {
        manejador.removeCallbacks(vigilante)
        val c = cliente
        cliente = null
        ultimaLectura = 0L
        ultimoGuardado = 0L
        _datos.value = DatosSensor()
        Thread {
            try {
                c?.disconnect()
                c?.close()
            } catch (e: Exception) {
                Log.w(TAG, "Error al desconectar", e)
            }
        }.start()
    }
}