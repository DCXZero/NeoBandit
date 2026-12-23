package com.swordfish.lemuroid.app.mobile.shared.compose.ui

import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.platform.LocalContext
import com.swordfish.lemuroid.app.tv.shared.TVHelper

/**
 * NeoBandit: true on TVs, where the shared screens (settings, in-game menu) hide what only makes
 * sense on a phone: touch controls, vibration, tilt, screen rotation.
 */
@Composable
fun rememberIsTV(): Boolean {
    val context = LocalContext.current
    return remember { TVHelper.isTV(context.applicationContext) }
}
