package com.swordfish.lemuroid.app.mobile.shared.compose.ui

import android.content.Context
import android.content.SharedPreferences
import android.os.Build
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.LocalIndication
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.material3.ColorScheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.dynamicDarkColorScheme
import androidx.compose.material3.dynamicLightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.State
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.luminance
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper

/**
 * NeoBandit theme options (Settings > General): Theme (light, dark or black for OLED screens), App color (the
 * wallpaper's, the wallpaper's made more vivid, or a fixed colour) and Tint
 * background (its soft light and shades behind everything). Changes apply right away.
 */
@Composable
fun AppTheme(
    darkTheme: Boolean? = null,
    content: @Composable () -> Unit,
) {
    val themeChoice by rememberStringPreference(stringResource(R.string.pref_key_theme), THEME_SYSTEM)
    val systemDark = isSystemInDarkTheme()
    val dark =
        darkTheme ?: when (themeChoice) {
            THEME_DARK, THEME_BLACK -> true
            THEME_LIGHT -> false
            else -> systemDark
        }
    AppColors(dark, dark && themeChoice == THEME_BLACK, content)
}

/** NeoBandit: values of the Theme setting (Settings > General and the first-launch setup). */
const val THEME_SYSTEM = "system"
const val THEME_DARK = "dark"
const val THEME_LIGHT = "light"
const val THEME_BLACK = "black"

@Composable
private fun AppColors(
    darkTheme: Boolean,
    pureBlack: Boolean,
    content: @Composable () -> Unit,
) {
    val context = LocalContext.current
    val appColor by rememberStringPreference(stringResource(R.string.pref_key_app_color), defaultAppColor())
    val tint by rememberBooleanPreference(stringResource(R.string.pref_key_background_tint), true)

    val baseColors = remember(appColor, darkTheme) { appColorScheme(context, appColor, darkTheme) }
    val colors =
        when {
            pureBlack -> baseColors.pureBlack()

            // White has no room for a tint that's as bright.
            tint && !darkTheme -> baseColors.plainBackground(darkTheme).copy(background = TINTED_WHITE)

            else -> baseColors.plainBackground(darkTheme)
        }

    // NeoBandit: standard Material 3 colours (the main screens add the Background tint).
    // Switching theme, app color or pure black fades the colours instead of jumping.
    MaterialTheme(colorScheme = animateColorScheme(colors)) {
        CompositionLocalProvider(
            LocalPureBlack provides pureBlack,
            LocalBackgroundTint provides (tint && !pureBlack),
            LocalDarkTheme provides darkTheme,
        ) {
            // NeoBandit: a clear focus highlight for the D-pad on TVs.
            val isTV =
                remember {
                    com.swordfish.lemuroid.app.tv.shared.TVHelper
                        .isTV(context)
                }
            if (isTV) {
                val highlight = FocusHighlightIndication(MaterialTheme.colorScheme.primary)
                CompositionLocalProvider(LocalIndication provides highlight, content = content)
            } else {
                content()
            }
        }
    }
}

/** NeoBandit: values of the App color setting. */
const val APP_COLOR_WALLPAPER = "wallpaper"
const val APP_COLOR_WALLPAPER_VIVID = "wallpaper_vivid"
private const val APP_COLOR_BLUE = "blue"

/**
 * NeoBandit: a fixed colour: [base] is the colour itself, [light] the accent on the dark theme and [dark]
 * the one on the light theme, both easy to read there.
 */
class AppColorPreset(
    val base: Int,
    val light: Int,
    val dark: Int,
)

/**
 * NeoBandit: the App color setting's fixed colours, the same on the desktop (PRESETS in theme.cpp). Tailwind CSS's
 * (MIT License, Copyright (c) Tailwind Labs, Inc.), except brown.
 */
val APP_COLOR_PRESETS: List<Pair<String, AppColorPreset>> =
    listOf(
        "red" to AppColorPreset(0xFFDC2626.toInt(), 0xFFF87171.toInt(), 0xFFB91C1C.toInt()),
        "orange" to AppColorPreset(0xFFF97316.toInt(), 0xFFFB923C.toInt(), 0xFFC2410C.toInt()),
        "amber" to AppColorPreset(0xFFF59E0B.toInt(), 0xFFFBBF24.toInt(), 0xFFB45309.toInt()),
        "yellow" to AppColorPreset(0xFFEAB308.toInt(), 0xFFFACC15.toInt(), 0xFFA16207.toInt()),
        "lime" to AppColorPreset(0xFF84CC16.toInt(), 0xFFA3E635.toInt(), 0xFF4D7C0F.toInt()),
        "green" to AppColorPreset(0xFF22C55E.toInt(), 0xFF4ADE80.toInt(), 0xFF15803D.toInt()),
        "emerald" to AppColorPreset(0xFF10B981.toInt(), 0xFF34D399.toInt(), 0xFF047857.toInt()),
        "teal" to AppColorPreset(0xFF14B8A6.toInt(), 0xFF2DD4BF.toInt(), 0xFF0F766E.toInt()),
        "cyan" to AppColorPreset(0xFF06B6D4.toInt(), 0xFF22D3EE.toInt(), 0xFF0E7490.toInt()),
        "sky" to AppColorPreset(0xFF0EA5E9.toInt(), 0xFF38BDF8.toInt(), 0xFF0369A1.toInt()),
        "blue" to AppColorPreset(0xFF2563EB.toInt(), 0xFF60A5FA.toInt(), 0xFF1D4ED8.toInt()),
        "indigo" to AppColorPreset(0xFF4F46E5.toInt(), 0xFF818CF8.toInt(), 0xFF4338CA.toInt()),
        "violet" to AppColorPreset(0xFF7C3AED.toInt(), 0xFFA78BFA.toInt(), 0xFF6D28D9.toInt()),
        "purple" to AppColorPreset(0xFF9333EA.toInt(), 0xFFC084FC.toInt(), 0xFF7E22CE.toInt()),
        "fuchsia" to AppColorPreset(0xFFC026D3.toInt(), 0xFFE879F9.toInt(), 0xFFA21CAF.toInt()),
        "pink" to AppColorPreset(0xFFDB2777.toInt(), 0xFFF472B6.toInt(), 0xFFBE185D.toInt()),
        "rose" to AppColorPreset(0xFFE11D48.toInt(), 0xFFFB7185.toInt(), 0xFFBE123C.toInt()),
        "brown" to AppColorPreset(0xFF966440.toInt(), 0xFFC69A7B.toInt(), 0xFF7D5236.toInt()),
        "slate" to AppColorPreset(0xFF64748B.toInt(), 0xFF94A3B8.toInt(), 0xFF475569.toInt()),
        "gray" to AppColorPreset(0xFF737373.toInt(), 0xFFA3A3A3.toInt(), 0xFF525252.toInt()),
    )

/** Wallpaper colours need Android 12. */
fun wallpaperColorsSupported(): Boolean = Build.VERSION.SDK_INT >= Build.VERSION_CODES.S

/** NeoBandit: the App color when never chosen: the wallpaper's where there is one, blue elsewhere. */
fun defaultAppColor(): String = if (wallpaperColorsSupported()) APP_COLOR_WALLPAPER else APP_COLOR_BLUE

/** NeoBandit: the colour scheme for an App color value (see the setting); the default's for an unknown one. */
fun appColorScheme(
    context: Context,
    appColor: String,
    darkTheme: Boolean,
): ColorScheme {
    val presets = APP_COLOR_PRESETS.toMap()
    val preset = presets[appColor]
    if (preset != null || Build.VERSION.SDK_INT < Build.VERSION_CODES.S) {
        return SeededColors.scheme(preset ?: presets.getValue(APP_COLOR_BLUE), darkTheme)
    }
    if (appColor == APP_COLOR_WALLPAPER_VIVID) {
        // Android's seed colour from the wallpaper (or the colour picked in the phone's wallpaper
        // settings). Its hue is kept; the scheme is built more colourful than Android's own. An almost
        // grey wallpaper colour has no real hue to boost: Android's own scheme is kept then.
        val seed = context.getColor(android.R.color.system_accent1_500)
        if (SeededColors.chromaOf(seed) >= MIN_VIVID_SEED_CHROMA) return SeededColors.vividScheme(seed, darkTheme)
    }
    return if (darkTheme) dynamicDarkColorScheme(context) else dynamicLightColorScheme(context)
}

private const val MIN_VIVID_SEED_CHROMA = 6.0
private val TINTED_WHITE = Color(0xFFF4F4F4)

/** NeoBandit: true when the app shows its dark theme (from the Theme setting or the system). */
val LocalDarkTheme = staticCompositionLocalOf { true }

/** NeoBandit: true when the pure black theme is showing. */
val LocalPureBlack = staticCompositionLocalOf { false }

/** NeoBandit: true when the background has the accent colour's hue (never on pure black). */
val LocalBackgroundTint = staticCompositionLocalOf { false }

/** NeoBandit: every colour of [target], animated when it changes (theme switches). */
@Composable
private fun animateColorScheme(target: ColorScheme): ColorScheme {
    val spec = tween<Color>(THEME_FADE_MS)

    @Composable
    fun Color.animated() = animateColorAsState(this, spec, label = "theme").value
    return target.copy(
        primary = target.primary.animated(),
        onPrimary = target.onPrimary.animated(),
        primaryContainer = target.primaryContainer.animated(),
        onPrimaryContainer = target.onPrimaryContainer.animated(),
        inversePrimary = target.inversePrimary.animated(),
        secondary = target.secondary.animated(),
        onSecondary = target.onSecondary.animated(),
        secondaryContainer = target.secondaryContainer.animated(),
        onSecondaryContainer = target.onSecondaryContainer.animated(),
        tertiary = target.tertiary.animated(),
        onTertiary = target.onTertiary.animated(),
        tertiaryContainer = target.tertiaryContainer.animated(),
        onTertiaryContainer = target.onTertiaryContainer.animated(),
        background = target.background.animated(),
        onBackground = target.onBackground.animated(),
        surface = target.surface.animated(),
        onSurface = target.onSurface.animated(),
        surfaceVariant = target.surfaceVariant.animated(),
        onSurfaceVariant = target.onSurfaceVariant.animated(),
        surfaceTint = target.surfaceTint.animated(),
        inverseSurface = target.inverseSurface.animated(),
        inverseOnSurface = target.inverseOnSurface.animated(),
        error = target.error.animated(),
        onError = target.onError.animated(),
        errorContainer = target.errorContainer.animated(),
        onErrorContainer = target.onErrorContainer.animated(),
        outline = target.outline.animated(),
        outlineVariant = target.outlineVariant.animated(),
        scrim = target.scrim.animated(),
        surfaceBright = target.surfaceBright.animated(),
        surfaceDim = target.surfaceDim.animated(),
        surfaceContainer = target.surfaceContainer.animated(),
        surfaceContainerHigh = target.surfaceContainerHigh.animated(),
        surfaceContainerHighest = target.surfaceContainerHighest.animated(),
        surfaceContainerLow = target.surfaceContainerLow.animated(),
        surfaceContainerLowest = target.surfaceContainerLowest.animated(),
    )
}

private const val THEME_FADE_MS = 400

/** NeoBandit: backgrounds and surfaces without a trace of colour, white or dark grey. */
private fun ColorScheme.plainBackground(darkTheme: Boolean): ColorScheme =
    copy(
        background = if (darkTheme) SeededColors.gray(background) else Color.White,
        surface = if (darkTheme) SeededColors.gray(surface) else Color.White,
        surfaceDim = SeededColors.gray(surfaceDim),
        surfaceBright = SeededColors.gray(surfaceBright),
        surfaceVariant = SeededColors.gray(surfaceVariant),
        surfaceContainerLowest = SeededColors.gray(surfaceContainerLowest),
        surfaceContainerLow = SeededColors.gray(surfaceContainerLow),
        surfaceContainer = SeededColors.gray(surfaceContainer),
        surfaceContainerHigh = SeededColors.gray(surfaceContainerHigh),
        surfaceContainerHighest = SeededColors.gray(surfaceContainerHighest),
        outlineVariant = SeededColors.gray(outlineVariant),
    )

/** Black background and surfaces; cards and bars stay slightly lighter so they remain visible. */
private fun ColorScheme.pureBlack(): ColorScheme =
    copy(
        background = Color.Black,
        surface = Color.Black,
        surfaceDim = Color.Black,
        surfaceContainerLowest = Color.Black,
        surfaceContainerLow = Color(0xFF0B0B0B),
        surfaceContainer = Color(0xFF121212),
        surfaceContainerHigh = Color(0xFF1A1A1A),
        surfaceContainerHighest = Color(0xFF222222),
        // Main text (game, console and setting names) pure white; secondary text keeps its colour.
        onBackground = Color.White,
        onSurface = Color.White,
    )

/** A string preference that recomposes when it changes (e.g. from the Settings screen). */
@Composable
fun rememberStringPreference(
    key: String,
    default: String,
): State<String> {
    val context = LocalContext.current
    val preferences = remember { SharedPreferencesHelper.getSharedPreferences(context.applicationContext) }
    val state = remember(key) { mutableStateOf(preferences.getString(key, default) ?: default) }
    DisposableEffect(key) {
        val listener =
            SharedPreferences.OnSharedPreferenceChangeListener { prefs, changedKey ->
                // null: all settings were cleared (Reset settings).
                if (changedKey == key || changedKey == null) state.value = prefs.getString(key, default) ?: default
            }
        preferences.registerOnSharedPreferenceChangeListener(listener)
        onDispose { preferences.unregisterOnSharedPreferenceChangeListener(listener) }
    }
    return state
}

/** A boolean preference that recomposes when it changes (e.g. from the Settings screen). */
@Composable
fun rememberBooleanPreference(
    key: String,
    default: Boolean,
): State<Boolean> {
    val context = LocalContext.current
    val preferences = remember { SharedPreferencesHelper.getSharedPreferences(context.applicationContext) }
    val state = remember(key) { mutableStateOf(preferences.getBoolean(key, default)) }
    DisposableEffect(key) {
        val listener =
            SharedPreferences.OnSharedPreferenceChangeListener { prefs, changedKey ->
                // null: all settings were cleared (Reset settings).
                if (changedKey == key || changedKey == null) state.value = prefs.getBoolean(key, default)
            }
        preferences.registerOnSharedPreferenceChangeListener(listener)
        onDispose { preferences.unregisterOnSharedPreferenceChangeListener(listener) }
    }
    return state
}

/** NeoBandit: dark status and navigation bar icons on the light theme, light ones on the dark theme. */
@Composable
fun ThemedSystemBars() {
    val view = androidx.compose.ui.platform.LocalView.current
    val light = MaterialTheme.colorScheme.background.luminance() > 0.5f
    if (view.isInEditMode) return
    androidx.compose.runtime.SideEffect {
        val window = (view.context as? android.app.Activity)?.window ?: return@SideEffect
        androidx.core.view.WindowCompat.getInsetsController(window, view).apply {
            isAppearanceLightStatusBars = light
            isAppearanceLightNavigationBars = light
        }
    }
}

/**
 * NeoBandit: tells Android 12+ the Theme setting, so the window shown while the app opens (before
 * any of its own drawing) is already light or dark as chosen, instead of following the phone.
 */
object AppNightMode {
    private const val PREF_APPLIED = "app_theme_night_mode_applied"

    fun apply(context: android.content.Context) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.S) return
        val preferences = SharedPreferencesHelper.getSharedPreferences(context)
        val choice = preferences.getString(context.getString(R.string.pref_key_theme), THEME_SYSTEM)
        val mode =
            when (choice) {
                THEME_DARK, THEME_BLACK -> android.app.UiModeManager.MODE_NIGHT_YES
                THEME_LIGHT -> android.app.UiModeManager.MODE_NIGHT_NO
                else -> android.app.UiModeManager.MODE_NIGHT_AUTO
            }
        // Only when it changes: setting it again would restart the screen for nothing.
        if (preferences.getInt(PREF_APPLIED, -1) == mode) return
        runCatching {
            context.getSystemService(android.app.UiModeManager::class.java)?.setApplicationNightMode(mode)
            preferences.edit().putInt(PREF_APPLIED, mode).apply()
        }
    }
}
