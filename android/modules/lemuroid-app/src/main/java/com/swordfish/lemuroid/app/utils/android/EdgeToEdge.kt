package com.swordfish.lemuroid.app.utils.android

import android.app.Activity
import android.os.Build
import android.view.WindowManager
import androidx.core.view.WindowCompat

/**
 * NeoBandit: draws the screen behind the status and navigation bars, like androidx's
 * enableEdgeToEdge(), but without Window.setStatusBarColor/setNavigationBarColor (deprecated on
 * Android 15 and flagged by Google Play). The bars' transparent colours and contrast settings come from
 * the activity's theme instead (LemuroidMaterialTheme.Main and .Menu).
 */
fun Activity.drawBehindSystemBars() {
    WindowCompat.setDecorFitsSystemWindows(window, false)
    // Android 9-10 get "short edges" from the theme (that value is deprecated in code on Android 15).
    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
        window.attributes.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
    }
}
