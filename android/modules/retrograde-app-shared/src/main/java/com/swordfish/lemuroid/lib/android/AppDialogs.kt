package com.swordfish.lemuroid.lib.android

import android.app.Activity

/** NeoBandit: a small dialog in the app's own theme (see [AppDialogs]). */
class AppDialog(
    val message: String,
    val title: String? = null,
    /** In large letters under the message, to be typed elsewhere. */
    val code: String? = null,
    val confirm: String? = null,
    val onConfirm: () -> Unit = {},
    /** The confirm button doesn't close it. */
    val staysOpen: Boolean = false,
    /** Null: it can't be left without confirming. */
    val dismiss: String? = null,
    val onDismiss: () -> Unit = {},
    /** Its screen went away (e.g. recreated) before an answer. */
    val onLost: () -> Unit = {},
)

/** NeoBandit: what shows them; the application is one, for the modules that don't know the app's theme. */
interface AppDialogs {
    /** Returns what closes it, without an answer. */
    fun showDialog(
        activity: Activity,
        dialog: AppDialog,
    ): () -> Unit
}

fun Activity.showAppDialog(dialog: AppDialog): () -> Unit = (application as? AppDialogs)?.showDialog(this, dialog) ?: {}
