package com.swordfish.lemuroid.app.mobile.shared.compose.ui

import android.content.Context
import android.content.SharedPreferences
import android.os.Build
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.LocalIndication
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.ColorScheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Shapes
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
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.tv.shared.TVHelper
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper

/** On TVs: the corners of the desktop's full screen UI. */
private val TV_SHAPES =
    Shapes(
        small = RoundedCornerShape(4.dp),
        medium = RoundedCornerShape(6.dp),
        large = RoundedCornerShape(9.dp),
        extraLarge = RoundedCornerShape(9.dp),
    )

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
    val systemDark = isSystemInDarkTheme() || rememberIsTV()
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
    val tintColor = remember(appColor, darkTheme) { appColorSample(context, appColor, darkTheme) }
    val colors =
        when {
            pureBlack -> baseColors.plainBackground(darkTheme).pureBlack()
            else -> baseColors.plainBackground(darkTheme)
        }

    val isTV = rememberIsTV()

    // NeoBandit: standard Material 3 colours (the main screens add the Background tint).
    // Switching theme, app color or pure black fades the colours instead of jumping.
    val shapes = if (isTV) TV_SHAPES else MaterialTheme.shapes
    MaterialTheme(colorScheme = animateColorScheme(colors), shapes = shapes) {
        CompositionLocalProvider(
            LocalPureBlack provides pureBlack,
            LocalBackgroundTint provides (tint && !pureBlack),
            LocalTintColor provides tintColor,
            LocalDarkTheme provides darkTheme,
        ) {
            // NeoBandit: a clear focus highlight for the D-pad on TVs.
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
private const val APP_COLOR_SKY = "sky"

/**
 * NeoBandit: a fixed colour: [base] is the colour itself (also the Background tint's), [light] the accent on
 * the dark theme and [dark] the one on the light theme, both easy to read there. [soft] and [deep] are behind
 * what's selected on the light and the dark theme, and the text on each other.
 */
class AppColorPreset(
    val base: Int,
    val light: Int,
    val dark: Int,
    val soft: Int,
    val deep: Int,
)

private fun preset(vararg rgb: Int) = rgb.map { it or OPAQUE }.let { AppColorPreset(it[0], it[1], it[2], it[3], it[4]) }

private const val OPAQUE = 0xFF000000.toInt()

/**
 * NeoBandit: the App color setting's fixed colours, the same on the desktop (PRESETS in theme.cpp). Tailwind CSS's
 * (MIT License, Copyright (c) Tailwind Labs, Inc.), except brown.
 */
val APP_COLOR_PRESETS: List<Pair<String, AppColorPreset>> =
    listOf(
        "red" to preset(0xDC2626, 0xF87171, 0xB91C1C, 0xFECACA, 0x991B1B),
        "orange" to preset(0xF97316, 0xFB923C, 0xC2410C, 0xFED7AA, 0x9A3412),
        "amber" to preset(0xF59E0B, 0xFBBF24, 0xB45309, 0xFDE68A, 0x92400E),
        "yellow" to preset(0xEAB308, 0xFACC15, 0xA16207, 0xFEF08A, 0x854D0E),
        "lime" to preset(0x84CC16, 0xA3E635, 0x4D7C0F, 0xD9F99D, 0x3F6212),
        "green" to preset(0x22C55E, 0x4ADE80, 0x15803D, 0xBBF7D0, 0x166534),
        "emerald" to preset(0x10B981, 0x34D399, 0x047857, 0xA7F3D0, 0x065F46),
        "teal" to preset(0x14B8A6, 0x2DD4BF, 0x0F766E, 0x99F6E4, 0x115E59),
        "cyan" to preset(0x06B6D4, 0x22D3EE, 0x0E7490, 0xA5F3FC, 0x155E75),
        "sky" to preset(0x0EA5E9, 0x38BDF8, 0x0369A1, 0xBAE6FD, 0x075985),
        "blue" to preset(0x2563EB, 0x60A5FA, 0x1D4ED8, 0xBFDBFE, 0x1E40AF),
        "indigo" to preset(0x4F46E5, 0x818CF8, 0x4338CA, 0xC7D2FE, 0x3730A3),
        "violet" to preset(0x7C3AED, 0xA78BFA, 0x6D28D9, 0xDDD6FE, 0x5B21B6),
        "purple" to preset(0x9333EA, 0xC084FC, 0x7E22CE, 0xE9D5FF, 0x6B21A8),
        "fuchsia" to preset(0xC026D3, 0xE879F9, 0xA21CAF, 0xF5D0FE, 0x86198F),
        "pink" to preset(0xDB2777, 0xF472B6, 0xBE185D, 0xFBCFE8, 0x9D174D),
        "rose" to preset(0xE11D48, 0xFB7185, 0xBE123C, 0xFECDD3, 0x9F1239),
        "brown" to preset(0x966440, 0xC69A7B, 0x7D5236, 0xEAD5C6, 0x5E3D28),
        "slate" to preset(0x64748B, 0x94A3B8, 0x475569, 0xCBD5E1, 0x334155),
        "gray" to preset(0x737373, 0xA3A3A3, 0x525252, 0xD4D4D4, 0x404040),
    )

/** Wallpaper colours need Android 12. */
fun wallpaperColorsSupported(): Boolean = Build.VERSION.SDK_INT >= Build.VERSION_CODES.S

/** NeoBandit: the App color when never chosen: the wallpaper's where there is one, sky elsewhere, as on a TV. */
@Composable
fun defaultAppColor(): String {
    val context = LocalContext.current
    return remember {
        if (wallpaperColorsSupported() &&
            !TVHelper.isTV(context)
        ) {
            APP_COLOR_WALLPAPER
        } else {
            APP_COLOR_SKY
        }
    }
}

/** NeoBandit: the colour scheme for an App color value (see the setting); the default's for an unknown one. */
fun appColorScheme(
    context: Context,
    appColor: String,
    darkTheme: Boolean,
): ColorScheme {
    val presets = APP_COLOR_PRESETS.toMap()
    val preset = presets[appColor]
    if (preset != null || Build.VERSION.SDK_INT < Build.VERSION_CODES.S) {
        return SeededColors.scheme(preset ?: presets.getValue(APP_COLOR_SKY), darkTheme)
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

/** NeoBandit: an App color value's own colour: in the list of colours and for the Background tint. */
fun appColorSample(
    context: Context,
    appColor: String,
    darkTheme: Boolean,
): Color =
    APP_COLOR_PRESETS.firstOrNull { it.first == appColor }?.let { Color(it.second.base) }
        ?: appColorScheme(context, appColor, darkTheme).primary

private const val MIN_VIVID_SEED_CHROMA = 6.0

/** NeoBandit: true when the app shows its dark theme (from the Theme setting or the system). */
val LocalDarkTheme = staticCompositionLocalOf { true }

/** NeoBandit: true when the pure black theme is showing. */
val LocalPureBlack = staticCompositionLocalOf { false }

/** NeoBandit: true when the background has the accent colour's hue (never on pure black). */
val LocalBackgroundTint = staticCompositionLocalOf { false }

/** NeoBandit: the Background tint's colour, as on the desktop. */
val LocalTintColor = staticCompositionLocalOf { Color.Gray }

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

/**
 * NeoBandit: backgrounds, surfaces, texts and lines without a trace of colour, the same on the desktop (DARK and
 * LIGHT in theme.cpp): Tailwind CSS's neutral greys. And its red for errors.
 */
private fun ColorScheme.plainBackground(darkTheme: Boolean): ColorScheme {
    fun gray(
        dark: Long,
        light: Long,
    ) = Color(if (darkTheme) dark else light)
    val page = gray(dark = NEUTRAL_900, light = NEUTRAL_100)
    val raised = gray(dark = NEUTRAL_800, light = WHITE)
    val text = gray(dark = NEUTRAL_200, light = NEUTRAL_900)
    return copy(
        background = page,
        onBackground = text,
        surface = page,
        onSurface = text,
        surfaceDim = page,
        surfaceBright = gray(dark = NEUTRAL_700, light = WHITE),
        surfaceVariant = gray(dark = NEUTRAL_700, light = NEUTRAL_200),
        onSurfaceVariant = gray(dark = NEUTRAL_400, light = NEUTRAL_600),
        surfaceContainerLowest = page,
        surfaceContainerLow = raised,
        surfaceContainer = raised,
        surfaceContainerHigh = raised,
        surfaceContainerHighest = gray(dark = NEUTRAL_700, light = NEUTRAL_200),
        inverseSurface = gray(dark = NEUTRAL_200, light = NEUTRAL_800),
        inverseOnSurface = gray(dark = NEUTRAL_800, light = NEUTRAL_100),
        outline = gray(dark = NEUTRAL_400, light = NEUTRAL_500),
        outlineVariant = gray(dark = NEUTRAL_700, light = NEUTRAL_300),
        error = Color(if (darkTheme) 0xFFF87171 else 0xFFDC2626),
    )
}

private const val WHITE = 0xFFFFFFFF
private const val NEUTRAL_100 = 0xFFF5F5F5
private const val NEUTRAL_200 = 0xFFE5E5E5
private const val NEUTRAL_300 = 0xFFD4D4D4
private const val NEUTRAL_400 = 0xFFA3A3A3
private const val NEUTRAL_500 = 0xFF737373
private const val NEUTRAL_600 = 0xFF525252
private const val NEUTRAL_700 = 0xFF404040
private const val NEUTRAL_800 = 0xFF262626
private const val NEUTRAL_900 = 0xFF171717
private const val NEUTRAL_950 = 0xFF0A0A0A

/** NeoBandit: a panel on the page: on dark, as light as what's raised, but it lets the tint through. */
val ColorScheme.panel: Color
    get() = if (background.luminance() < 0.5f) Color.White.copy(alpha = 0.063f) else Color.White

/** Black background and surfaces; cards and bars stay slightly lighter so they remain visible. */
private fun ColorScheme.pureBlack(): ColorScheme =
    copy(
        background = Color.Black,
        surface = Color.Black,
        surfaceDim = Color.Black,
        surfaceContainerLowest = Color.Black,
        surfaceContainerLow = Color(NEUTRAL_950),
        surfaceContainer = Color(NEUTRAL_900),
        surfaceContainerHigh = Color(NEUTRAL_900),
        surfaceContainerHighest = Color(NEUTRAL_800),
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
 * any of its own drawing) is already light, dark or black as chosen, instead of following the phone.
 */
object AppNightMode {
    private const val PREF_APPLIED = "app_theme_night_mode_applied"

    fun apply(activity: android.app.Activity) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.S) return
        val preferences = SharedPreferencesHelper.getSharedPreferences(activity)
        val choice = preferences.getString(activity.getString(R.string.pref_key_theme), THEME_SYSTEM)
        // 0: the app's own.
        val opening = if (choice == THEME_BLACK) R.style.LemuroidMaterialTheme_Black else 0
        runCatching { activity.splashScreen.setSplashScreenTheme(opening) }
        // A TV's is dark: they have no such setting.
        val dark = choice == THEME_DARK || choice == THEME_BLACK || (choice != THEME_LIGHT && TVHelper.isTV(activity))
        val mode =
            when {
                dark -> android.app.UiModeManager.MODE_NIGHT_YES
                choice == THEME_LIGHT -> android.app.UiModeManager.MODE_NIGHT_NO
                else -> android.app.UiModeManager.MODE_NIGHT_AUTO
            }
        // Only when it changes: setting it again would restart the screen for nothing.
        if (preferences.getInt(PREF_APPLIED, -1) == mode) return
        runCatching {
            activity.getSystemService(android.app.UiModeManager::class.java)?.setApplicationNightMode(mode)
            preferences.edit().putInt(PREF_APPLIED, mode).apply()
        }
    }
}
