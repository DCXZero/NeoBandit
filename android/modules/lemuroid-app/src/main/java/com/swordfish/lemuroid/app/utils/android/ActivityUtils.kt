package com.swordfish.lemuroid.app.utils.android

import android.app.Activity
import com.swordfish.lemuroid.lib.android.AppDialog
import com.swordfish.lemuroid.lib.android.showAppDialog

fun Activity.displayErrorDialog(
    messageId: Int,
    actionLabelId: Int,
    action: () -> Unit,
) {
    displayErrorDialog(resources.getString(messageId), resources.getString(actionLabelId), action)
}

fun Activity.displayErrorDialog(
    message: String,
    actionLabel: String,
    action: () -> Unit,
) {
    showAppDialog(AppDialog(message, confirm = actionLabel, onConfirm = action))
}
