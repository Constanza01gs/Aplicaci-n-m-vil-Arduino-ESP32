package cl.inacap.monitortemperatura

import android.content.Context
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import android.util.Base64
import android.util.Log
import java.security.KeyStore
import java.security.MessageDigest
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec

/**
 * Control de acceso: guarda el contador de intentos fallidos CIFRADO
 * (AES-256-GCM, clave en Android Keystore, no exportable).
 */
class AlmacenSeguro(context: Context) {

    companion object {
        const val MAX_INTENTOS = 3
        private const val ALIAS_CLAVE = "clave_control_acceso"
        private const val ARCHIVO = "control_acceso"
        private const val ESPERA_RECUPERACION_MS = 5 * 60 * 1000L
    }

    private val prefs =
        context.applicationContext.getSharedPreferences(ARCHIVO, Context.MODE_PRIVATE)

    private fun obtenerClave(): SecretKey {
        val ks = KeyStore.getInstance("AndroidKeyStore").apply { load(null) }
        val existente = ks.getKey(ALIAS_CLAVE, null)
        if (existente is SecretKey) return existente
        val generador =
            KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore")
        generador.init(
            KeyGenParameterSpec.Builder(
                ALIAS_CLAVE,
                KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT
            )
                .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                .setKeySize(256)
                .build()
        )
        return generador.generateKey()
    }

    private fun cifrar(texto: String): String {
        val cipher = Cipher.getInstance("AES/GCM/NoPadding")
        cipher.init(Cipher.ENCRYPT_MODE, obtenerClave())
        val cifrado = cipher.doFinal(texto.toByteArray(Charsets.UTF_8))
        return Base64.encodeToString(cipher.iv + cifrado, Base64.NO_WRAP)
    }

    private fun descifrar(texto: String): String? {
        return try {
            val bytes = Base64.decode(texto, Base64.NO_WRAP)
            val iv = bytes.copyOfRange(0, 12)
            val cifrado = bytes.copyOfRange(12, bytes.size)
            val cipher = Cipher.getInstance("AES/GCM/NoPadding")
            cipher.init(Cipher.DECRYPT_MODE, obtenerClave(), GCMParameterSpec(128, iv))
            String(cipher.doFinal(cifrado), Charsets.UTF_8)
        } catch (e: Exception) {
            null
        }
    }

    // El correo no se guarda: solo su hash SHA-256 como nombre de la clave
    private fun nombreClave(prefijo: String, correo: String): String {
        val hash = MessageDigest.getInstance("SHA-256")
            .digest(correo.trim().lowercase().toByteArray(Charsets.UTF_8))
        return prefijo + hash.joinToString("") { "%02x".format(it) }
    }

    private fun escribir(nombre: String, valor: String) {
        try {
            prefs.edit().putString(nombre, cifrar(valor)).apply()
        } catch (e: Exception) {
            Log.e("AlmacenSeguro", "No se pudo guardar el dato cifrado", e)
        }
    }

    fun intentos(correo: String): Int {
        val crudo = prefs.getString(nombreClave("i_", correo), null) ?: return 0
        // Si el dato fue alterado o no se puede leer, se bloquea por seguridad
        return descifrar(crudo)?.toIntOrNull() ?: MAX_INTENTOS
    }

    fun guardarIntentos(correo: String, n: Int) {
        escribir(nombreClave("i_", correo), n.toString())
    }

    fun reiniciar(correo: String) {
        prefs.edit().remove(nombreClave("i_", correo)).apply()
    }

    /** Segundos que faltan para poder pedir otra recuperación (0 si ya se puede). */
    fun segundosParaRecuperar(correo: String): Long {
        val crudo = prefs.getString(nombreClave("r_", correo), null) ?: return 0L
        val ultima = descifrar(crudo)?.toLongOrNull() ?: return ESPERA_RECUPERACION_MS / 1000
        val faltan = ESPERA_RECUPERACION_MS - (System.currentTimeMillis() - ultima)
        return if (faltan > 0) faltan / 1000 + 1 else 0L
    }

    /** Registra la recuperación y, si la cuenta estaba bloqueada, concede UN solo intento. */
    fun registrarRecuperacion(correo: String) {
        escribir(nombreClave("r_", correo), System.currentTimeMillis().toString())
        if (intentos(correo) >= MAX_INTENTOS) {
            guardarIntentos(correo, MAX_INTENTOS - 1)
        }
    }
}