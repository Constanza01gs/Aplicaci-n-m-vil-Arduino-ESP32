package cl.inacap.monitortemperatura.Screens
import android.content.Context
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.Button
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.unit.dp
import androidx.navigation.NavHostController
import com.google.firebase.FirebaseNetworkException
import com.google.firebase.auth.FirebaseAuth

private const val MAX_INTENTOS = 3

@Composable
fun LoginScreen(navController: NavHostController) {
    val auth = FirebaseAuth.getInstance()
    val prefs = LocalContext.current.getSharedPreferences("seguridad", Context.MODE_PRIVATE)

    var correo by remember { mutableStateOf("") }
    var clave by remember { mutableStateOf("") }
    var mensaje by remember { mutableStateOf("") }

    // Intentos fallidos guardados para el correo que se está escribiendo
    var intentos by remember(correo) {
        mutableStateOf(prefs.getInt("intentos_" + correo.trim().lowercase(), 0))
    }
    val bloqueado = intentos >= MAX_INTENTOS

    fun guardarIntentos(n: Int) {
        prefs.edit().putInt("intentos_" + correo.trim().lowercase(), n).apply()
        intentos = n
    }

    fun irAPrincipal() {
        navController.navigate("principal") {
            popUpTo("login") { inclusive = true }
        }
    }

    Scaffold { innerPadding ->
        Column(
            modifier = Modifier
                .fillMaxSize()
                .padding(innerPadding)
                .padding(24.dp),
            verticalArrangement = Arrangement.Center,
            horizontalAlignment = Alignment.CenterHorizontally
        ) {
            Text("Monitor de Temperatura")
            Spacer(modifier = Modifier.height(24.dp))

            OutlinedTextField(
                value = correo,
                onValueChange = { correo = it },
                label = { Text("Correo") },
                singleLine = true,
                modifier = Modifier.fillMaxWidth()
            )
            Spacer(modifier = Modifier.height(12.dp))

            OutlinedTextField(
                value = clave,
                onValueChange = { clave = it },
                label = { Text("Contraseña") },
                singleLine = true,
                visualTransformation = PasswordVisualTransformation(),
                keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Password),
                modifier = Modifier.fillMaxWidth()
            )
            Spacer(modifier = Modifier.height(16.dp))

            Button(
                enabled = !bloqueado,
                onClick = {
                    if (correo.isBlank() || clave.isBlank()) {
                        mensaje = "Ingrese correo y contraseña"
                    } else {
                        auth.signInWithEmailAndPassword(correo.trim(), clave)
                            .addOnCompleteListener { tarea ->
                                if (tarea.isSuccessful) {
                                    guardarIntentos(0)
                                    irAPrincipal()
                                } else if (tarea.exception is FirebaseNetworkException) {
                                    mensaje = "Sin conexión a Internet"
                                } else {
                                    val nuevos = intentos + 1
                                    guardarIntentos(nuevos)
                                    mensaje = if (nuevos >= MAX_INTENTOS) {
                                        "Cuenta bloqueada por $MAX_INTENTOS intentos fallidos. Recupere su contraseña."
                                    } else {
                                        "No se pudo iniciar sesión. Intentos restantes: ${MAX_INTENTOS - nuevos}"
                                    }
                                }
                            }
                    }
                },
                modifier = Modifier.fillMaxWidth()
            ) {
                Text("Iniciar sesión")
            }

            OutlinedButton(
                onClick = {
                    if (correo.isBlank() || clave.length < 6) {
                        mensaje = "Ingrese un correo y una contraseña de al menos 6 caracteres"
                    } else {
                        auth.createUserWithEmailAndPassword(correo.trim(), clave)
                            .addOnCompleteListener { tarea ->
                                if (tarea.isSuccessful) {
                                    irAPrincipal()
                                } else {
                                    mensaje = "No se pudo crear la cuenta. ¿El correo ya está registrado?"
                                }
                            }
                    }
                },
                modifier = Modifier.fillMaxWidth()
            ) {
                Text("Registrarse")
            }

            TextButton(
                onClick = {
                    if (correo.isBlank()) {
                        mensaje = "Ingrese su correo para recuperar la contraseña"
                    } else {
                        guardarIntentos(0)  // reinicia el contador local y habilita el botón de ingreso
                        auth.sendPasswordResetEmail(correo.trim())
                            .addOnCompleteListener { tarea ->
                                mensaje = if (tarea.isSuccessful) {
                                    "Si el correo está registrado, recibirá un enlace para restablecer su contraseña."
                                } else {
                                    "No se pudo enviar el correo. Revise el correo ingresado y su conexión."
                                }
                            }
                    }
                }
            ) {
                Text("¿Olvidó su contraseña?")
            }

            Spacer(modifier = Modifier.height(16.dp))
            Text(mensaje)
        }
    }
}
