package cl.inacap.monitortemperatura

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.tooling.preview.Preview
import androidx.navigation.compose.NavHost
import androidx.navigation.compose.composable
import androidx.navigation.compose.rememberNavController
import cl.inacap.monitortemperatura.Screens.HistorialScreen
import cl.inacap.monitortemperatura.Screens.LoginScreen
import cl.inacap.monitortemperatura.Screens.PrincipalScreen
import cl.inacap.monitortemperatura.ui.theme.MonitorTemperaturaTheme
import com.google.firebase.auth.FirebaseAuth

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        setContent {
            MonitorTemperaturaTheme {
                NavegacionApp()
            }
        }
    }
}

@Composable
fun Greeting(name: String, modifier: Modifier = Modifier) {
    Text(
        text = "Hello $name!",
        modifier = modifier
    )
}

@Preview(showBackground = true)
@Composable
fun GreetingPreview() {
    MonitorTemperaturaTheme {
        Greeting("Android")
    }
}

@Composable
fun NavegacionApp() {
    val navController = rememberNavController()
    val inicio = if (FirebaseAuth.getInstance().currentUser != null) "principal" else "login"

    NavHost(navController = navController, startDestination = inicio) {
        composable("login") { LoginScreen(navController) }
        composable("principal") { PrincipalScreen(navController) }
        composable("historial") { HistorialScreen(navController) }
    }
}