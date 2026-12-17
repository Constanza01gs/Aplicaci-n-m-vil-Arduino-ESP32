package cl.inacap.monitortemperatura.Screens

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
import cl.inacap.monitortemperatura.AlmacenSeguro
import com.google.firebase.FirebaseNetworkException
import com.google.firebase.FirebaseTooManyRequestsException
import com.google.firebase.auth.FirebaseAuth

@Composable
fun LoginScreen(navController: NavHostController) {
    val auth = FirebaseAuth.getInstance()
    val contexto = LocalContext.current
    val almacen = remember { AlmacenSeguro(contexto) }
    val maximo = AlmacenSeguro.MAX_INTENTOS

    var correo by remember { mutableStateOf("") }
    var clave by remember { mutableStateOf("") }
    var mensaje by remember { mutableStateOf("") }
    var cargando by remember { mutableStateOf(false) }
    var intentos by remember(correo) { mutableStateOf(almacen.intentos(correo)) }
    val bloqueado = intentos >= maximo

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
                keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Email),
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
                enabled = !bloqueado && !cargando,
                onClick = {
                    val c = correo.trim()
                    if (c.isBlank() || clave.isBlank()) {
                        mensaje = "Ingrese correo y contraseña"
                    } else {
                        cargando = true
                        mensaje = ""
                        auth.signInWithEmailAndPassword(c, clave)
                            .addOnCompleteListener { tarea ->
                                cargando = false
                                if (tarea.isSuccessful) {
                                    almacen.reiniciar(c)
                                    irAPrincipal()
                                } else {
                                    clave = ""
                                    when (tarea.exception) {
                                        is FirebaseNetworkException ->
                                            mensaje = "Sin conexión a Internet. Verifique su red."
                                        is FirebaseTooManyRequestsException ->
                                            mensaje = "Demasiados intentos. Espere unos minutos e intente de nuevo."
                                        else -> {
                                            val nuevos = almacen.intentos(c) + 1
                                            almacen.guardarIntentos(c, nuevos)
                                            intentos = nuevos
                                            mensaje = if (nuevos >= maximo) {
                                                "Cuenta bloqueada por $maximo intentos fallidos. Recupere su contraseña."
                                            } else {
                                                "No se pudo iniciar sesión. Intentos restantes: ${maximo - nuevos}"
                                            }
                                        }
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
                enabled = !cargando,
                onClick = {
                    val c = correo.trim()
                    if (c.isBlank() || clave.length < 6) {
                        mensaje = "Ingrese un correo y una contraseña de al menos 6 caracteres"
                    } else {
                        cargando = true
                        auth.createUserWithEmailAndPassword(c, clave)
                            .addOnCompleteListener { tarea ->
                                cargando = false
                                if (tarea.isSuccessful) {
                                    irAPrincipal()
                                } else if (tarea.exception is FirebaseNetworkException) {
                                    mensaje = "Sin conexión a Internet. Verifique su red."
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
                enabled = !cargando,
                onClick = {
                    val c = correo.trim()
                    if (c.isBlank()) {
                        mensaje = "Ingrese su correo para recuperar la contraseña"
                    } else {
                        val espera = almacen.segundosParaRecuperar(c)
                        if (espera > 0) {
                            mensaje = "Ya se envió una solicitud. Espere $espera s para pedir otra."
                        } else {
                            cargando = true
                            auth.sendPasswordResetEmail(c)
                                .addOnCompleteListener { tarea ->
                                    cargando = false
                                    if (tarea.isSuccessful) {
                                        val estabaBloqueado = almacen.intentos(c) >= maximo
                                        almacen.registrarRecuperacion(c)
                                        intentos = almacen.intentos(c)
                                        mensaje = if (estabaBloqueado) {
                                            "Si el correo está registrado, recibirá un enlace para restablecer su contraseña. Tiene 1 intento para ingresar con la nueva."
                                        } else {
                                            "Si el correo está registrado, recibirá un enlace para restablecer su contraseña."
                                        }
                                    } else if (tarea.exception is FirebaseNetworkException) {
                                        mensaje = "Sin conexión a Internet. Verifique su red."
                                    } else {
                                        mensaje = "No se pudo enviar el correo. Intente de nuevo."
                                    }
                                }
                        }
                    }
                }
            ) {
                Text("¿Olvidó su contraseña?")
            }

            Spacer(modifier = Modifier.height(16.dp))
            if (bloqueado) {
                Text("Ingreso bloqueado por intentos fallidos. Use «¿Olvidó su contraseña?».")
            }
            if (cargando) {
                Text("Procesando...")
            }
            Text(mensaje)
        }
    }
}