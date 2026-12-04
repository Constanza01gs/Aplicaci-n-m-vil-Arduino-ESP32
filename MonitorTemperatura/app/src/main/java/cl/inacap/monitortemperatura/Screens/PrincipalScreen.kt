package cl.inacap.monitortemperatura.Screens
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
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
import androidx.compose.ui.unit.dp
import androidx.navigation.NavHostController
import cl.inacap.monitortemperatura.MqttManager
import com.google.firebase.auth.FirebaseAuth

@Composable
fun PrincipalScreen(navController: NavHostController) {
    val auth = FirebaseAuth.getInstance()
    val correo = auth.currentUser?.email ?: "Usuario"
    val datos by MqttManager.datos.collectAsState()
    var aviso by remember { mutableStateOf("") }

    LaunchedEffect(Unit) { MqttManager.conectar() }

    val t = datos.temperatura.toDoubleOrNull()
    val estado = when {
        t == null -> "SIN DATOS"
        t >= 27.0 -> "ALERTA"
        else -> "NORMAL"
    }

    fun enviar(orden: String) {
        if (!datos.dispositivoConectado) {
            aviso = "No fue posible ejecutar la instrucción: sin conexión con el dispositivo."
        } else {
            MqttManager.enviarOrdenVentilador(orden) { ok ->
                aviso = if (ok) {
                    "Orden enviada al dispositivo."
                } else {
                    "No fue posible ejecutar la instrucción: sin conexión con el dispositivo."
                }
            }
        }
    }

    Scaffold { innerPadding ->
        Column(
            modifier = Modifier
                .fillMaxSize()
                .padding(innerPadding)
                .padding(24.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            Text("Sesión iniciada: $correo")
            Text("Temperatura: ${datos.temperatura} °C")
            Text("Humedad: ${datos.humedad} %")
            Text("Estado del sistema: $estado")
            Text("Conexión con el broker: " + if (datos.brokerConectado) "CONECTADO" else "DESCONECTADO")
            Text("Conexión con el dispositivo: " + if (datos.dispositivoConectado) "CONECTADO" else "DESCONECTADO")
            Text("Ventilador: ${datos.ventilador}")

            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Button(onClick = { enviar("ON") }) { Text("Encender ventilador") }
                Button(onClick = { enviar("OFF") }) { Text("Apagar ventilador") }
            }

            Text(aviso)
            Button(onClick = { navController.navigate("historial") }) {
                Text("Ver historial")
            }
            OutlinedButton(onClick = {
                MqttManager.desconectar()
                auth.signOut()
                navController.navigate("login") {
                    popUpTo("principal") { inclusive = true }
                }
            }) {
                Text("Cerrar sesión")
            }
        }
    }
}