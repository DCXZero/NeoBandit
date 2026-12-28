package com.swordfish.lemuroid.ext.feature.savesync

import com.swordfish.lemuroid.drive.DriveAccess
import okhttp3.FormBody
import okhttp3.OkHttpClient
import okhttp3.Request
import org.json.JSONObject
import java.io.IOException
import java.util.concurrent.TimeUnit

/**
 * Google's sign-in for TVs and limited input devices, over plain HTTPS: the user types a short code
 * at google.com/device, on any device, and the app asks Google until that's done.
 * https://developers.google.com/identity/protocols/oauth2/limited-input-device
 * Every call blocks, and throws IOException when Google can't be reached.
 */
class GoogleDeviceSignIn(
    private val clientId: String,
    private val clientSecret: String,
    private val accountsUrl: String = "https://oauth2.googleapis.com",
    private val userInfoUrl: String = "https://www.googleapis.com/oauth2/v3/userinfo",
) {
    /** What the user types ([userCode]) and where ([pageUrl]). Good until [expiresAt]. */
    data class Code(
        val deviceCode: String,
        val userCode: String,
        val pageUrl: String,
        val expiresAt: Long,
        val intervalSeconds: Long,
    )

    data class Token(
        val accessToken: String,
        val expiresAt: Long,
        /** Only when signing in. */
        val refreshToken: String?,
    )

    sealed interface Answer {
        data class Allowed(
            val token: Token,
        ) : Answer

        data object NotYet : Answer

        data object TooOften : Answer

        /** Google's answer is final: [error] is its name for it. */
        data class Refused(
            val error: String,
        ) : Answer
    }

    /** [error] is Google's name for what's wrong. */
    class RefusedException(
        val error: String,
    ) : IOException("Google refused: $error")

    private val client =
        OkHttpClient
            .Builder()
            .callTimeout(30, TimeUnit.SECONDS)
            .build()

    fun requestCode(): Code {
        val (status, json) =
            post(
                "$accountsUrl/device/code",
                "client_id" to clientId,
                "scope" to "$EMAIL ${DriveAccess.SCOPE}",
            )
        if (status != 200) throw RefusedException(errorOf(status, json))
        return Code(
            deviceCode = json.getString("device_code"),
            userCode = json.getString("user_code"),
            pageUrl = json.getString("verification_url"),
            expiresAt = inSeconds(json.getLong("expires_in")),
            intervalSeconds = json.optLong("interval", DEFAULT_INTERVAL_SECONDS),
        )
    }

    /** Whether the user has typed [code] and allowed access. */
    fun check(code: Code): Answer {
        val (status, json) =
            post(
                "$accountsUrl/token",
                "client_id" to clientId,
                "client_secret" to clientSecret,
                "device_code" to code.deviceCode,
                "grant_type" to "urn:ietf:params:oauth:grant-type:device_code",
            )
        if (status == 200) {
            // Access to Drive can be left unticked while signing in.
            if (DriveAccess.SCOPE !in json.optString("scope").split(' ')) return Answer.Refused("no_drive_access")
            val token = tokenOf(json)
            return if (token.refreshToken == null) Answer.Refused("no_refresh_token") else Answer.Allowed(token)
        }
        return when (val error = errorOf(status, json)) {
            "authorization_pending" -> Answer.NotYet
            "slow_down" -> Answer.TooOften
            else -> if (status >= 500) Answer.NotYet else Answer.Refused(error)
        }
    }

    /** A new access token. Throws [RefusedException] "invalid_grant" once access has been withdrawn. */
    fun refresh(refreshToken: String): Token {
        val (status, json) =
            post(
                "$accountsUrl/token",
                "client_id" to clientId,
                "client_secret" to clientSecret,
                "refresh_token" to refreshToken,
                "grant_type" to "refresh_token",
            )
        if (status != 200) throw RefusedException(errorOf(status, json))
        return tokenOf(json)
    }

    /** The account's email, to show which one is linked; null if Google doesn't say. */
    fun email(accessToken: String): String? {
        val request =
            Request
                .Builder()
                .url(userInfoUrl)
                .header("Authorization", "Bearer $accessToken")
                .build()
        val (status, json) = send(request)
        return json.optString("email").takeIf { status == 200 && it.isNotEmpty() }
    }

    private fun tokenOf(json: JSONObject) =
        Token(
            json.getString("access_token"),
            inSeconds(json.getLong("expires_in")),
            json.optString("refresh_token").takeIf { it.isNotEmpty() },
        )

    private fun errorOf(
        status: Int,
        json: JSONObject,
    ): String = json.optString("error").ifEmpty { json.optString("error_code") }.ifEmpty { "HTTP $status" }

    private fun inSeconds(seconds: Long) = System.currentTimeMillis() + TimeUnit.SECONDS.toMillis(seconds)

    private fun post(
        url: String,
        vararg fields: Pair<String, String>,
    ): Pair<Int, JSONObject> {
        val body = FormBody.Builder()
        for ((name, value) in fields) body.add(name, value)
        return send(
            Request
                .Builder()
                .url(url)
                .post(body.build())
                .build(),
        )
    }

    private fun send(request: Request): Pair<Int, JSONObject> =
        client.newCall(request).execute().use { response ->
            val text = response.body.string()
            response.code to (runCatching { JSONObject(text) }.getOrNull() ?: JSONObject())
        }

    companion object {
        private const val EMAIL = "email"
        private const val DEFAULT_INTERVAL_SECONDS = 5L
    }
}
