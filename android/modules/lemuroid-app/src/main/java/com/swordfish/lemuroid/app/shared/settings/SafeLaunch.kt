package com.swordfish.lemuroid.app.shared.settings

import android.content.ActivityNotFoundException
import android.content.Context
import android.widget.Toast
import androidx.activity.result.ActivityResultLauncher
import com.swordfish.lemuroid.R

/** Opens a system file or folder picker; some TVs and stripped ROMs have none, so say so instead of crashing. */
fun <I> ActivityResultLauncher<I>.launchPicker(
    context: Context,
    input: I,
) {
    try {
        launch(input)
    } catch (e: ActivityNotFoundException) {
        Toast.makeText(context, R.string.no_document_picker, Toast.LENGTH_LONG).show()
    }
}
