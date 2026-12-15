package com.swordfish.lemuroid.app.tv.shared

import android.app.ActivityManager
import android.app.UiModeManager
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.content.res.Configuration
import android.os.Build
import com.swordfish.lemuroid.app.shared.settings.StorageFrameworkPickerLauncher
import com.swordfish.lemuroid.app.tv.folderpicker.TVFolderPickerLauncher
import com.swordfish.lemuroid.app.tv.setup.TVSetupActivity
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper

object TVHelper {
    private val PICKER_STUB_PACKAGES = setOf("com.android.tv.frameworkpackagestubs")

    fun isSAFSupported(context: Context): Boolean {
        val packageManager = context.packageManager

        val isStandardHardware =
            listOf(
                !isTV(context),
                !packageManager.hasSystemFeature("android.hardware.type.watch"),
                !packageManager.hasSystemFeature("android.hardware.type.automotive"),
            ).all { it }

        // Lemuroid-S: many TVs have no folder picker at all; check that one exists. TVs that have one
        // (even on Android 7) get the phone setup: the Lemuroid-S and ROMs folders can each go on the
        // device's own storage or a USB drive.
        // Android TV's stand-in package answers the picker intent with a "not supported" screen.
        val picker = Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).resolveActivity(packageManager)
        val hasFolderPicker = picker != null && picker.packageName !in PICKER_STUB_PACKAGES

        return isStandardHardware || hasFolderPicker
    }

    /**
     * Lemuroid-S: also true on TVs that aren't certified Android TV / Google TV (plain Android on a TV):
     * they often lack the television feature, but run in TV mode, have the leanback feature or have
     * no touchscreen at all.
     */
    fun isTV(context: Context): Boolean {
        val packageManager = context.packageManager
        val uiModeManager = context.getSystemService(Context.UI_MODE_SERVICE) as? UiModeManager
        val noTouch =
            !packageManager.hasSystemFeature(PackageManager.FEATURE_TOUCHSCREEN) &&
                !packageManager.hasSystemFeature(PackageManager.FEATURE_FAKETOUCH)
        return packageManager.hasSystemFeature("android.hardware.type.television") ||
            packageManager.hasSystemFeature(PackageManager.FEATURE_LEANBACK) ||
            uiModeManager?.currentModeType == Configuration.UI_MODE_TYPE_TELEVISION ||
            noTouch
    }

    @Volatile
    private var lowEndTV: Boolean? = null

    /**
     * Lemuroid-S: TVs on Android 8.1 or older, or that the system marks as low on memory: the TV UI
     * loads smaller, lighter covers, fewer of them ahead, and skips the list's cover crossfade.
     */
    fun isLowEndTV(context: Context): Boolean =
        lowEndTV ?: run {
            val lowRam = context.getSystemService(ActivityManager::class.java)?.isLowRamDevice == true
            (isTV(context) && (Build.VERSION.SDK_INT < Build.VERSION_CODES.P || lowRam)).also { lowEndTV = it }
        }

    /** Lemuroid-S: "Choose ROMs folder" on a TV: the best picker this TV has. */
    fun launchRomsFolderPicker(context: Context) {
        when {
            isSAFSupported(context) -> StorageFrameworkPickerLauncher.pickFolder(context)

            // Android 10 and older can still browse storage with the storage permission.
            Build.VERSION.SDK_INT <= Build.VERSION_CODES.Q -> TVFolderPickerLauncher.pickFolder(context)

            // No folder picker: games go in the app's own folder.
            else -> TVSetupActivity.showAppFolder(context)
        }
    }
}
