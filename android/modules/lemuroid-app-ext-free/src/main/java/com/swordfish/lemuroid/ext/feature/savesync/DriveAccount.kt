package com.swordfish.lemuroid.ext.feature.savesync

import android.content.Context
import com.swordfish.lemuroid.drive.DriveAccess
import com.swordfish.lemuroid.ext.BuildConfig
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import timber.log.Timber

/**
 * The Google account linked in this version of the app. Its sign-in stays in the app's private
 * storage (left out of Android's backups: see backup_rules.xml).
 */
class DriveAccount private constructor(
    appContext: Context,
) : DriveAccess {
    val signIn = GoogleDeviceSignIn(BuildConfig.GOOGLE_CLIENT_ID, BuildConfig.GOOGLE_CLIENT_SECRET)

    private val preferences = SharedPreferencesHelper.getDriveAccountPreferences(appContext)
    private var current: GoogleDeviceSignIn.Token? = null

    override fun accountEmail(): String? =
        if (preferences.contains(REFRESH_TOKEN)) preferences.getString(EMAIL, null).orEmpty() else null

    /** Keeps the account that [token] was given for. Returns its email, if known. */
    @Synchronized
    fun link(token: GoogleDeviceSignIn.Token): String? {
        val email = emailOf(token)
        current = token
        preferences
            .edit()
            .putString(REFRESH_TOKEN, token.refreshToken)
            .putString(EMAIL, email)
            .commit()
        return email
    }

    /** Forgets the account on this device. The others that use it stay linked. */
    @Synchronized
    fun unlink() {
        current = null
        preferences.edit().clear().commit()
    }

    @Synchronized
    override fun accessToken(): String? {
        val refreshToken = preferences.getString(REFRESH_TOKEN, null) ?: return null
        current?.let { if (it.expiresAt > System.currentTimeMillis() + MARGIN_MS) return it.accessToken }
        return try {
            val token = signIn.refresh(refreshToken)
            current = token
            if (accountEmail().isNullOrEmpty()) emailOf(token)?.let { preferences.edit().putString(EMAIL, it).commit() }
            token.accessToken
        } catch (e: Exception) {
            Timber.e(e, "Could not get a Google Drive access token")
            // Access was withdrawn in the Google account: it has to be linked again.
            if (e is GoogleDeviceSignIn.RefusedException && e.error == "invalid_grant") unlink()
            null
        }
    }

    @Synchronized
    override fun clearToken(token: String) {
        if (current?.accessToken == token) current = null
    }

    private fun emailOf(token: GoogleDeviceSignIn.Token): String? =
        runCatching { signIn.email(token.accessToken) }
            .onFailure { Timber.e(it, "Could not read the Google account's email") }
            .getOrNull()

    companion object {
        private const val REFRESH_TOKEN = "refresh_token"
        private const val EMAIL = "email"
        private const val MARGIN_MS = 5 * 60 * 1000L

        val isAvailable: Boolean = BuildConfig.GOOGLE_CLIENT_ID.isNotEmpty()

        @Volatile
        private var instance: DriveAccount? = null

        fun of(context: Context): DriveAccount =
            instance ?: synchronized(this) {
                instance ?: DriveAccount(context.applicationContext).also { instance = it }
            }
    }
}
