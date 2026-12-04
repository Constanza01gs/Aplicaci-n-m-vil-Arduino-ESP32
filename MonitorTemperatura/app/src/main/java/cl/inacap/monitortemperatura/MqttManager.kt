package cl.inacap.monitortemperatura
import android.os.Handler
import android.os.Looper
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.update
import org.eclipse.paho.client.mqttv3.IMqttDeliveryToken
import org.eclipse.paho.client.mqttv3.MqttCallbackExtended
import org.eclipse.paho.client.mqttv3.MqttClient
import org.eclipse.paho.client.mqttv3.MqttConnectOptions
import org.eclipse.paho.client.mqttv3.MqttMessage
import org.eclipse.paho.client.mqttv3.persist.MemoryPersistence
import com.google.firebase.auth.FirebaseAuth
import com.google.firebase.firestore.FieldValue
import com.google.firebase.firestore.FirebaseFirestore

data class DatosSensor(
    val temperatura: String = "--",
    val humedad: String = "--",
    val ventilador: String = "SIN INFORMACIÓN",
    val dispositivoConectado: Boolean = false,
    val brokerConectado: Boolean = false
)

object MqttManager {
    private const val BROKER = "ssl://broker.emqx.io:8883"
    private const val PREFIJO = "monitor_a7k2"
    private const val T_TEMP = "$PREFIJO/temperatura"
    private const val T_HUM = "$PREFIJO/humedad"
    private const val T_VENT_ESTADO = "$PREFIJO/ventilador/estado"
    private const val T_VENT_ORDEN = "$PREFIJO/ventilador/orden"
    private const val T_CONEXION = "$PREFIJO/conexion"

    private val _datos = MutableStateFlow(DatosSensor())
    val datos: StateFlow<DatosSensor> = _datos

    private var cliente: MqttClient? = null
    private const val INTERVALO_GUARDADO_MS = 30_000L
    private var ultimoGuardado = 0L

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
    }

    fun conectar() {
        if (cliente != null) return
        Thread {
            try {
                val c = MqttClient(BROKER, MqttClient.generateClientId(), MemoryPersistence())
                c.setCallback(object : MqttCallbackExtended {
                    override fun connectComplete(reconnect: Boolean, serverURI: String?) {
                        try {
                            c.subscribe(
                                arrayOf(T_TEMP, T_HUM, T_VENT_ESTADO, T_CONEXION),
                                intArrayOf(1, 1, 1, 1)
                            )
                        } catch (e: Exception) {
                        }
                        _datos.update { it.copy(brokerConectado = true) }
                    }

                    override fun connectionLost(cause: Throwable?) {
                        _datos.update { it.copy(brokerConectado = false, dispositivoConectado = false) }
                    }

                    override fun messageArrived(topic: String?, message: MqttMessage?) {
                        val texto = message?.toString()?.trim() ?: return
                        _datos.update { d ->
                            when (topic) {
                                T_TEMP -> d.copy(temperatura = texto)
                                T_HUM -> d.copy(humedad = texto)
                                T_VENT_ESTADO -> d.copy(ventilador = if (texto == "ON") "ENCENDIDO" else "APAGADO")
                                T_CONEXION -> d.copy(dispositivoConectado = texto == "online")
                                else -> d
                            }
                        }
                        if (topic == T_TEMP) guardarLectura()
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
                cliente = null
                _datos.update { it.copy(brokerConectado = false) }
            }
        }.start()
    }

    fun enviarOrdenVentilador(orden: String, alTerminar: (Boolean) -> Unit) {
        Thread {
            val ok = try {
                val c = cliente
                if (c != null && c.isConnected) {
                    c.publish(T_VENT_ORDEN, MqttMessage(orden.toByteArray()).apply { qos = 1 })
                    true
                } else {
                    false
                }
            } catch (e: Exception) {
                false
            }
            Handler(Looper.getMainLooper()).post { alTerminar(ok) }
        }.start()
    }

    fun desconectar() {
        val c = cliente
        cliente = null
        _datos.value = DatosSensor()
        Thread {
            try {
                c?.disconnect()
                c?.close()
            } catch (e: Exception) {
            }
        }.start()
    }
}
