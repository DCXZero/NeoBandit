package com.swordfish.lemuroid.app.shared.storage

import android.content.Context
import android.content.Intent
import android.net.Uri
import androidx.activity.result.contract.ActivityResultContracts
import com.swordfish.lemuroid.app.tv.folderpicker.TVFolderPickerActivity
import com.swordfish.lemuroid.app.tv.shared.TVHelper

/**
 * NeoBandit: Android's folder picker, showing the device's own storage too. Android 7 to 9 hide it
 * unless "Show internal storage" is picked from the picker's menu, which TVs often don't offer:
 * only USB drives and SD cards were listed there. TVs without that picker get the app's own.
 */
class FolderPickerContract : ActivityResultContracts.OpenDocumentTree() {
    override fun createIntent(
        context: Context,
        input: Uri?,
    ): Intent {
        if (TVHelper.usesOwnFolderPicker(context)) return TVFolderPickerActivity.intent(context, input)
        return super
            .createIntent(context, input)
            .putExtra("android.content.extra.SHOW_ADVANCED", true)
            .putExtra("android.provider.extra.SHOW_ADVANCED", true)
    }
}
