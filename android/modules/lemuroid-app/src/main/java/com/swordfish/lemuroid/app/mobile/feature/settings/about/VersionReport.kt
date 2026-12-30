package com.swordfish.lemuroid.app.mobile.feature.settings.about

import android.app.ActivityManager
import android.content.Context
import android.hardware.display.DisplayManager
import android.opengl.EGL14
import android.opengl.EGLConfig
import android.opengl.GLES20
import android.os.Build
import android.view.Display
import android.view.InputDevice
import com.swordfish.lemuroid.BuildConfig
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.shared.game.GraphicsApi
import com.swordfish.lemuroid.app.tv.shared.TVHelper
import com.swordfish.lemuroid.lib.core.CoresRelease
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.libretrodroid.LibretroDroid
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.util.Locale
import kotlin.math.roundToInt

/**
 * NeoBandit: this version and the device, for who is told of a problem: a line for each thing, in English, and with
 * nothing about who uses it. The desktop app has the same (versionreport.cpp).
 */
object VersionReport {
    suspend fun create(context: Context): String =
        withContext(Dispatchers.IO) {
            val store = if (BuildConfig.FLAVOR.contains("play", ignoreCase = true)) "Google Play" else "GitHub"
            val tv = if (TVHelper.isTV(context)) "TV" else "phone or tablet"
            val setting =
                SharedPreferencesHelper
                    .getSharedPreferences(context)
                    .getString(context.getString(R.string.pref_key_graphics_api), null) ?: GraphicsApi.AUTOMATIC
            listOf(
                "NeoBandit ${BuildConfig.VERSION_NAME} (${BuildConfig.VERSION_CODE}), $store, cores ${CoresRelease.VERSION}",
                "Device: ${Build.MANUFACTURER} ${Build.MODEL} (${Build.DEVICE}), $tv",
                "Android ${Build.VERSION.RELEASE} (API ${Build.VERSION.SDK_INT}), ${Build.SUPPORTED_ABIS.joinToString()}",
                "CPU: ${processor()}, ${Runtime.getRuntime().availableProcessors()} cores",
                "RAM: ${memory(context)} GB",
                "Graphics: ${openGL() ?: "no OpenGL"}; Vulkan: ${vulkan() ?: "no"} (setting: $setting)",
                "Screen: ${screen(context)}",
                "Language: ${context.resources.configuration.locales[0].toLanguageTag()}",
                "Gamepads: ${gamepads().ifEmpty { listOf("none") }.joinToString()}",
            ).joinToString("\n")
        }

    private fun processor() =
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            "${Build.SOC_MANUFACTURER} ${Build.SOC_MODEL}"
        } else {
            Build.HARDWARE
        }

    private fun memory(context: Context): String {
        val info = ActivityManager.MemoryInfo()
        context.getSystemService(ActivityManager::class.java).getMemoryInfo(info)
        return String.format(Locale.ROOT, "%.1f", info.totalMem / (1024f * 1024 * 1024))
    }

    private fun screen(context: Context): String {
        val display = context.getSystemService(DisplayManager::class.java).getDisplay(Display.DEFAULT_DISPLAY)
        val mode = display?.mode ?: return "?"
        val density = context.resources.displayMetrics.densityDpi
        return "${mode.physicalWidth}x${mode.physicalHeight}, ${mode.refreshRate.roundToInt()} Hz, $density dpi"
    }

    private fun gamepads() =
        InputDevice
            .getDeviceIds()
            .toList()
            .mapNotNull { InputDevice.getDevice(it) }
            .filter { !it.isVirtual && it.supportsSource(InputDevice.SOURCE_GAMEPAD) }
            .map { it.name }

    private fun vulkan() = runCatching { LibretroDroid.findVulkan(false) }.getOrNull()

    /** The graphics card and its driver, as OpenGL says them: it only does with something to draw on. */
    private fun openGL(): String? {
        val display = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY)
        if (!EGL14.eglInitialize(display, IntArray(1), 0, IntArray(1), 0)) return null
        val configs = arrayOfNulls<EGLConfig>(1)
        val wanted =
            intArrayOf(
                EGL14.EGL_RENDERABLE_TYPE,
                EGL14.EGL_OPENGL_ES2_BIT,
                EGL14.EGL_SURFACE_TYPE,
                EGL14.EGL_PBUFFER_BIT,
                EGL14.EGL_NONE,
            )
        val found = IntArray(1)
        EGL14.eglChooseConfig(display, wanted, 0, configs, 0, 1, found, 0)
        val config = configs[0] ?: return null
        val version = intArrayOf(EGL14.EGL_CONTEXT_CLIENT_VERSION, 2, EGL14.EGL_NONE)
        val glContext = EGL14.eglCreateContext(display, config, EGL14.EGL_NO_CONTEXT, version, 0)
        val size = intArrayOf(EGL14.EGL_WIDTH, 1, EGL14.EGL_HEIGHT, 1, EGL14.EGL_NONE)
        val surface = EGL14.eglCreatePbufferSurface(display, config, size, 0)
        return try {
            if (EGL14.eglMakeCurrent(display, surface, surface, glContext)) {
                "${GLES20.glGetString(GLES20.GL_RENDERER)}, ${GLES20.glGetString(GLES20.GL_VERSION)}"
            } else {
                null
            }
        } finally {
            // Not eglTerminate(): the app's own windows are drawn with the same display.
            EGL14.eglMakeCurrent(display, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_CONTEXT)
            EGL14.eglDestroySurface(display, surface)
            EGL14.eglDestroyContext(display, glContext)
        }
    }
}
