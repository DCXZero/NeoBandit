package com.swordfish.lemuroid.app.tv.shared

import android.app.ActivityManager
import android.app.UiModeManager
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.content.res.Configuration
import android.os.Build
import com.swordfish.lemuroid.app.shared.settings.StorageFrameworkPickerLauncher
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

        // NeoBandit: many TVs have no folder picker at all; check that one exists. TVs that have one
        // (even on Android 7) get the phone setup: the NeoBandit and ROMs folders can each go on the
        // device's own storage or a USB drive.
        // Android TV's stand-in package answers the picker intent with a "not supported" screen.
        val picker = Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).resolveActivity(packageManager)
        val hasFolderPicker = picker != null && picker.packageName !in PICKER_STUB_PACKAGES

        return isStandardHardware || hasFolderPicker
    }

    /**
     * NeoBandit: also true on TVs that aren't certified Android TV / Google TV (plain Android on a TV):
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
     * NeoBandit: TVs on Android 8.1 or older, or that the system marks as low on memory: the TV UI
     * loads smaller, lighter covers, fewer of them ahead, and skips the list's cover crossfade.
     */
    fun isLowEndTV(context: Context): Boolean =
        lowEndTV ?: run {
            val lowRam = context.getSystemService(ActivityManager::class.java)?.isLowRamDevice == true
            (isTV(context) && (Build.VERSION.SDK_INT < Build.VERSION_CODES.P || lowRam)).also { lowEndTV = it }
        }

    /**
     * NeoBandit: TVs without Android's folder picker, on Android 10 or older: those let the app browse the storage by
     * itself.
     */
    fun usesOwnFolderPicker(context: Context): Boolean =
        Build.VERSION.SDK_INT <= Build.VERSION_CODES.Q && !isSAFSupported(context)

    /** NeoBandit: false on TVs without a picker on Android 11 or newer: games go in the app's own folder. */
    fun canPickFolders(context: Context): Boolean = isSAFSupported(context) || usesOwnFolderPicker(context)

    /** NeoBandit: "Choose ROMs folder" on a TV. */
    fun launchRomsFolderPicker(context: Context) {
        if (canPickFolders(context)) {
            StorageFrameworkPickerLauncher.pickFolder(context)
        } else {
            TVSetupActivity.showAppFolder(context)
        }
    }
}
