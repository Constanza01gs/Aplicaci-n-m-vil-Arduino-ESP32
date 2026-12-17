package cl.inacap.monitortemperatura.Screens

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.unit.dp
import androidx.navigation.NavHostController
import cl.inacap.monitortemperatura.EstadoConexion
import cl.inacap.monitortemperatura.MqttManager
import com.google.firebase.auth.FirebaseAuth
import com.google.firebase.auth.FirebaseAuthInvalidCredentialsException
import com.google.firebase.auth.FirebaseAuthInvalidUserException

private fun colorEstado(e: EstadoConexion): Color = when (e) {
    EstadoConexion.CONECTADO -> Color(0xFF2E7D32)
    EstadoConexion.CONECTANDO -> Color(0xFFF9A825)
    EstadoConexion.DESCONECTADO -> Color(0xFFC62828)
    EstadoConexion.ERROR -> Color(0xFFC62828)
}

private fun textoEstado(e: EstadoConexion): String = when (e) {
    EstadoConexion.CONECTADO -> "CONECTADO"
    EstadoConexion.CONECTANDO -> "CONECTANDO..."
    EstadoConexion.DESCONECTADO -> "DESCONECTADO"
    EstadoConexion.ERROR -> "ERROR"
}

@Composable
fun PrincipalScreen(navController: NavHostController) {
    val auth = FirebaseAuth.getInstance()
    val correo = auth.currentUser?.email ?: "Usuario"
    val datos by MqttManager.datos.collectAsState()
    var aviso by remember { mutableStateOf("") }

    fun cerrarSesion() {
        MqttManager.desconectar()
        auth.signOut()
        navController.navigate("login") {
            popUpTo("principal") { inclusive = true }
        }
    }

    LaunchedEffect(Unit) {
        MqttManager.conectar()
        // Verifica que la cuenta siga vigente; si fue deshabilitada o eliminada, cierra la sesión
        auth.currentUser?.reload()?.addOnFailureListener { e ->
            if (e is FirebaseAuthInvalidUserException || e is FirebaseAuthInvalidCredentialsException) {
                cerrarSesion()
            }
        }
    }

    val t = datos.temperatura.toDoubleOrNull()
    val estado = when {
        t == null -> "SIN DATOS"
        t >= 27.0 -> "ALERTA"
        else -> "NORMAL"
    }
    val puedeEnviar = datos.brokerConectado && datos.dispositivoConectado

    fun enviar(orden: String) {
        MqttManager.enviarOrdenVentilador(orden) { ok ->
            aviso = if (ok) {
                "Orden enviada al dispositivo."
            } else {
                "No fue posible ejecutar la instrucción: sin conexión válida con el dispositivo."
            }
        }
    }

    Scaffold { innerPadding ->
        Column(
            modifier = Modifier
                .fillMaxSize()
                .padding(innerPadding)
                .padding(24.dp)
                .verticalScroll(rememberScrollState()),
            verticalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            Text("Sesión iniciada: $correo")
            Text(
                "Conexión con el broker: ${textoEstado(datos.estadoBroker)}",
                color = colorEstado(datos.estadoBroker)
            )
            if (datos.mensajeError.isNotEmpty()) {
                Text(datos.mensajeError, color = Color(0xFFC62828))
            }
            if (datos.estadoBroker == EstadoConexion.ERROR) {
                Button(onClick = { MqttManager.conectar() }) {
                    Text("Reintentar conexión")
                }
            }

            Text("Conexión con el dispositivo: " + if (datos.dispositivoConectado) "CONECTADO" else "DESCONECTADO")
            Text("Temperatura: ${datos.temperatura} °C")
            Text("Humedad: ${datos.humedad} %")
            Text("Estado del sistema: $estado")
            Text("Ventilador: ${datos.ventilador}")

            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Button(enabled = puedeEnviar, onClick = { enviar("ON") }) {
                    Text("Encender ventilador")
                }
                Button(enabled = puedeEnviar, onClick = { enviar("OFF") }) {
                    Text("Apagar ventilador")
                }
            }
            if (!puedeEnviar) {
                Text("Órdenes bloqueadas: sin conexión válida con el dispositivo.")
            }
            Text(aviso)

            Button(onClick = { navController.navigate("historial") }) {
                Text("Ver historial")
            }

            OutlinedButton(onClick = { cerrarSesion() }) {
                Text("Cerrar sesión")
            }
        }
    }
}