package cl.inacap.monitortemperatura.Screens
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.unit.dp
import androidx.navigation.NavHostController
import com.google.firebase.auth.FirebaseAuth
import com.google.firebase.firestore.DocumentSnapshot
import com.google.firebase.firestore.FirebaseFirestore
import com.google.firebase.firestore.ListenerRegistration
import com.google.firebase.firestore.Query
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

private data class Lectura(
    val temperatura: Double,
    val humedad: Double?,
    val estado: String,
    val fecha: Date?
)

@Composable
fun HistorialScreen(navController: NavHostController) {
    val uid = FirebaseAuth.getInstance().currentUser?.uid
    var lecturas by remember { mutableStateOf<List<Lectura>>(emptyList()) }
    var cargando by remember { mutableStateOf(true) }
    var error by remember { mutableStateOf("") }
    val formato = remember { SimpleDateFormat("dd/MM/yyyy HH:mm:ss", Locale("es", "CL")) }

    DisposableEffect(uid) {
        var registro: ListenerRegistration? = null
        if (uid != null) {
            registro = FirebaseFirestore.getInstance()
                .collection("usuarios").document(uid)
                .collection("lecturas")
                .orderBy("fecha", Query.Direction.DESCENDING)
                .limit(50)
                .addSnapshotListener { datos, e ->
                    cargando = false
                    if (e != null) {
                        error = "No se pudo cargar el historial."
                    } else {
                        error = ""
                        lecturas = datos?.documents?.map { doc ->
                            Lectura(
                                temperatura = doc.getDouble("temperatura") ?: 0.0,
                                humedad = doc.getDouble("humedad"),
                                estado = doc.getString("estado") ?: "",
                                fecha = doc.getTimestamp(
                                    "fecha",
                                    DocumentSnapshot.ServerTimestampBehavior.ESTIMATE
                                )?.toDate()
                            )
                        } ?: emptyList()
                    }
                }
        } else {
            cargando = false
        }
        onDispose { registro?.remove() }
    }

    Scaffold { innerPadding ->
        Column(
            modifier = Modifier
                .fillMaxSize()
                .padding(innerPadding)
                .padding(16.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            Text("Historial de temperaturas")
            Button(onClick = { navController.popBackStack() }) {
                Text("Volver")
            }

            when {
                cargando -> Text("Cargando...")
                error.isNotEmpty() -> Text(error)
                lecturas.isEmpty() -> Text("Aún no hay registros. Se guardan automáticamente mientras la app recibe datos del dispositivo.")
                else -> LazyColumn(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    items(lecturas) { l ->
                        val alerta = l.estado == "ALERTA"
                        Card(
                            modifier = Modifier.fillMaxWidth(),
                            colors = CardDefaults.cardColors(
                                containerColor = if (alerta) Color(0xFFFFCDD2) else Color(0xFFC8E6C9),
                                contentColor = Color.Black
                            )
                        ) {
                            Column(modifier = Modifier.padding(12.dp)) {
                                Text("${l.temperatura} °C" + (l.humedad?.let { "  ·  $it %" } ?: "") + "  ·  ${l.estado}")
                                Text(l.fecha?.let { formato.format(it) } ?: "Guardando...")
                            }
                        }
                    }
                }
            }
        }
    }
}
