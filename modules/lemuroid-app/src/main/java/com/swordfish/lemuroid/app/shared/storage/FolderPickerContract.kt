package com.swordfish.lemuroid.app.shared.storage

import android.content.Context
import android.content.Intent
import android.net.Uri
import androidx.activity.result.contract.ActivityResultContracts

/**
 * NeoBandit: Android's folder picker, showing the device's own storage too. Android 7 to 9 hide it
 * unless "Show internal storage" is picked from the picker's menu, which TVs often don't offer:
 * only USB drives and SD cards were listed there.
 */
class FolderPickerContract : ActivityResultContracts.OpenDocumentTree() {
    override fun createIntent(
        context: Context,
        input: Uri?,
    ): Intent = super.createIntent(context, input).showDeviceStorage()
}

/** Asks Android's folder picker to list the device's own storage (see [FolderPickerContract]). */
fun Intent.showDeviceStorage(): Intent =
    apply {
        putExtra("android.content.extra.SHOW_ADVANCED", true)
        putExtra("android.provider.extra.SHOW_ADVANCED", true)
    }
