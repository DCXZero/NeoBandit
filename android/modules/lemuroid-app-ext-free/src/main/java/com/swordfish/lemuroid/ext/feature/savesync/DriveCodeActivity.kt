package com.swordfish.lemuroid.ext.feature.savesync

import android.content.ActivityNotFoundException
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Bundle
import android.view.WindowManager
import android.widget.Toast
import androidx.activity.ComponentActivity
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.lifecycleScope
import androidx.lifecycle.repeatOnLifecycle
import com.swordfish.lemuroid.ext.R
import com.swordfish.lemuroid.lib.android.AppDialog
import com.swordfish.lemuroid.lib.android.showAppDialog
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import timber.log.Timber
import java.io.IOException
import com.swordfish.lemuroid.drive.R as DriveR

/**
 * Links Google Drive, or unlinks it if it's already linked. Shows the code to type at
 * google.com/device: on this phone (the page opens with the code copied) or, for a TV, on another
 * device. Google is only asked while this screen is visible, so it doesn't matter what Android does
 * with the app while the user is in the browser.
 */
class DriveCodeActivity : ComponentActivity() {
    private val account by lazy { DriveAccount.of(this) }
    private var code: GoogleDeviceSignIn.Code? = null
    private var closeDialog: () -> Unit = {}

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        if (savedInstanceState == null && account.accountEmail() != null) {
            lifecycleScope.launch {
                withContext(Dispatchers.IO) { account.unlink() }
                finishWith(getString(DriveR.string.gdrive_sign_out_success))
            }
            return
        }
        // The code stays on screen while it's typed on another device.
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        code = savedInstanceState?.let(::readCode)
        code?.let(::showCode)
        lifecycleScope.launch { repeatOnLifecycle(Lifecycle.State.STARTED) { waitForUser() } }
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        code?.let {
            outState.putStringArray(STATE_CODE, arrayOf(it.deviceCode, it.userCode, it.pageUrl))
            outState.putLongArray(STATE_TIMES, longArrayOf(it.expiresAt, it.intervalSeconds))
        }
    }

    private fun readCode(state: Bundle): GoogleDeviceSignIn.Code? {
        val texts = state.getStringArray(STATE_CODE) ?: return null
        val times = state.getLongArray(STATE_TIMES) ?: return null
        return GoogleDeviceSignIn.Code(texts[0], texts[1], texts[2], times[0], times[1])
    }

    private suspend fun waitForUser() {
        try {
            var interval = 0L
            while (true) {
                var current = code
                if (current == null || current.expiresAt <= System.currentTimeMillis()) {
                    // The first one, or the last one ran out: codes last half an hour.
                    current = withContext(Dispatchers.IO) { account.signIn.requestCode() }
                    code = current
                    showCode(current)
                }
                interval = maxOf(interval, current.intervalSeconds)
                delay(interval * 1000)
                when (val answer = check(current)) {
                    is GoogleDeviceSignIn.Answer.Allowed -> {
                        val email = withContext(Dispatchers.IO) { account.link(answer.token) }
                        finishWith(getString(DriveR.string.gdrive_sign_in_success, email ?: "Google Drive"))
                        return
                    }

                    is GoogleDeviceSignIn.Answer.Refused -> {
                        if (answer.error == "expired_token") code = null else return fail(answer.error)
                    }

                    GoogleDeviceSignIn.Answer.TooOften -> {
                        interval += SLOWER_SECONDS
                    }

                    GoogleDeviceSignIn.Answer.NotYet -> {
                        Unit
                    }
                }
            }
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            Timber.e(e, "Google sign-in failed")
            fail((e as? GoogleDeviceSignIn.RefusedException)?.error ?: e.message.orEmpty())
        }
    }

    /** A short loss of connection (common when coming back to the app) doesn't end the sign-in. */
    private suspend fun check(code: GoogleDeviceSignIn.Code): GoogleDeviceSignIn.Answer =
        withContext(Dispatchers.IO) {
            try {
                account.signIn.check(code)
            } catch (e: IOException) {
                Timber.w(e, "Could not ask Google about the sign-in")
                GoogleDeviceSignIn.Answer.NotYet
            }
        }

    private fun showCode(code: GoogleDeviceSignIn.Code) {
        closeDialog()
        val address = code.pageUrl.removePrefix("https://").removePrefix("www.")
        closeDialog =
            showAppDialog(
                AppDialog(
                    message = getString(R.string.gdrive_code_message, address),
                    title = "Google Drive",
                    code = code.userCode,
                    confirm = if (isTv()) null else getString(R.string.gdrive_code_open),
                    onConfirm = { openPage(code) },
                    staysOpen = true,
                    dismiss = getString(android.R.string.cancel),
                    onDismiss = ::finish,
                ),
            )
    }

    private fun openPage(code: GoogleDeviceSignIn.Code) {
        getSystemService(ClipboardManager::class.java)
            ?.setPrimaryClip(ClipData.newPlainText("Google Drive", code.userCode))
        try {
            startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(code.pageUrl)))
        } catch (e: ActivityNotFoundException) {
            Timber.w(e, "No browser") // The address is on screen, for another device.
        }
    }

    private fun isTv(): Boolean = packageManager.hasSystemFeature(PackageManager.FEATURE_LEANBACK)

    private fun fail(error: String) = finishWith(getString(DriveR.string.gdrive_sign_in_failed, error, "-"))

    private fun finishWith(message: String) {
        Toast.makeText(applicationContext, message, Toast.LENGTH_LONG).show()
        finish()
    }

    private companion object {
        const val STATE_CODE = "code"
        const val STATE_TIMES = "times"
        const val SLOWER_SECONDS = 5L
    }
}
