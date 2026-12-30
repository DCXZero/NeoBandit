package com.swordfish.lemuroid.app.shared.settings

import android.content.ActivityNotFoundException
import android.content.Context
import androidx.activity.result.ActivityResultLauncher
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.shared.notices.AppNotices

/** Opens a system file or folder picker; some TVs and stripped ROMs have none, so say so instead of crashing. */
fun <I> ActivityResultLauncher<I>.launchPicker(
    context: Context,
    input: I,
) {
    try {
        launch(input)
    } catch (e: ActivityNotFoundException) {
        AppNotices.show(context, R.string.no_document_picker, problem = true)
    }
}
