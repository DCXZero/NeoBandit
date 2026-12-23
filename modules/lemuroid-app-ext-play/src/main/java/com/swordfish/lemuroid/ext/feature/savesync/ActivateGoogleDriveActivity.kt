package com.swordfish.lemuroid.ext.feature.savesync

import android.content.Intent
import android.os.Bundle
import android.widget.Toast
import androidx.activity.ComponentActivity
import androidx.activity.result.IntentSenderRequest
import androidx.activity.result.contract.ActivityResultContracts
import com.google.android.gms.auth.api.identity.AuthorizationResult
import com.google.android.gms.auth.api.identity.Identity
import com.google.android.gms.common.ConnectionResult
import com.google.android.gms.common.GoogleApiAvailability
import com.google.android.gms.common.api.ApiException
import com.swordfish.lemuroid.ext.R
import timber.log.Timber
import com.swordfish.lemuroid.drive.R as DriveR

/** Connects Google Drive save sync, or disconnects it if it's already connected. */
class ActivateGoogleDriveActivity : ComponentActivity() {
    // The account picker / consent screen, through the activity result API.
    private val authorizeLauncher =
        registerForActivityResult(ActivityResultContracts.StartIntentSenderForResult()) { result ->
            onAuthorizeResult(result.data)
        }

    // NeoBandit: what this screen is doing, kept across recreation (e.g. rotating while Google
    // answers): the request started by the previous instance can't reach this one.
    private var action: String? = null
    private var awaitingResult = false

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        outState.putString(STATE_ACTION, action)
        outState.putBoolean(STATE_AWAITING, awaitingResult)
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        if (savedInstanceState != null) {
            action = savedInstanceState.getString(STATE_ACTION)
            awaitingResult = savedInstanceState.getBoolean(STATE_AWAITING)
            when {
                awaitingResult -> Unit

                // The account picker's result comes to this instance.
                action == ACTION_CONNECT -> connect()

                action == ACTION_DISCONNECT -> disconnect()

                else -> finish()
            }
            return
        }

        val apiAvailability = GoogleApiAvailability.getInstance()
        val errorCode = apiAvailability.isGooglePlayServicesAvailable(this)
        when {
            errorCode != ConnectionResult.SUCCESS -> {
                Toast.makeText(this, R.string.gdrive_missing_play_services, Toast.LENGTH_LONG).show()
                finish()
            }

            DriveAuth.isConnected(this) -> {
                disconnect()
            }

            else -> {
                connect()
            }
        }
    }

    private fun connect() {
        action = ACTION_CONNECT
        DriveAuth
            .authorize(this, email = null)
            .addOnSuccessListener { result ->
                val pendingIntent = result.pendingIntent
                if (result.hasResolution() && pendingIntent != null) {
                    // The user picks an account and allows access.
                    runCatching {
                        authorizeLauncher.launch(IntentSenderRequest.Builder(pendingIntent.intentSender).build())
                        awaitingResult = true
                    }.onFailure { onFailed(it) }
                } else {
                    onConnected(result)
                }
            }.addOnFailureListener { onFailed(it) }
    }

    private fun onAuthorizeResult(data: Intent?) {
        awaitingResult = false
        runCatching { Identity.getAuthorizationClient(this).getAuthorizationResultFromIntent(data) }
            .onSuccess { onConnected(it) }
            .onFailure { onFailed(it) }
    }

    private fun onConnected(result: AuthorizationResult) {
        val email = DriveAuth.onAuthorized(this, result)
        val token = result.accessToken
        if (email != null || token == null) {
            onSignedIn(email)
            return
        }
        // NeoBandit: the account's email wasn't given: ask Google for it before closing, so
        // Settings shows which account is linked.
        Thread {
            val fetched = DriveAuth.fetchAndStoreEmail(applicationContext, token)
            runOnUiThread { onSignedIn(fetched) }
        }.start()
    }

    private fun onSignedIn(email: String?) {
        Toast
            .makeText(
                this,
                getString(DriveR.string.gdrive_sign_in_success, email ?: "Google Drive"),
                Toast.LENGTH_SHORT,
            ).show()
        finish()
    }

    private fun onFailed(error: Throwable) {
        val statusCode = (error as? ApiException)?.statusCode?.toString() ?: "-"
        val message = getString(DriveR.string.gdrive_sign_in_failed, error.message, statusCode)
        Timber.e(error, message)
        Toast.makeText(this, message, Toast.LENGTH_SHORT).show()
        finish()
    }

    private fun disconnect() {
        action = ACTION_DISCONNECT
        DriveAuth.disconnect(this).addOnCompleteListener {
            if (!it.isSuccessful) Timber.e(it.exception, "Could not revoke Google Drive access")
            Toast.makeText(this, DriveR.string.gdrive_sign_out_success, Toast.LENGTH_SHORT).show()
            finish()
        }
    }

    private companion object {
        const val STATE_ACTION = "action"
        const val STATE_AWAITING = "awaiting"
        const val ACTION_CONNECT = "connect"
        const val ACTION_DISCONNECT = "disconnect"
    }
}
