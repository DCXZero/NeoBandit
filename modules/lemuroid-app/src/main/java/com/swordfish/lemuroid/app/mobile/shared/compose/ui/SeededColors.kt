package com.swordfish.lemuroid.app.mobile.shared.compose.ui

import android.annotation.SuppressLint
import androidx.compose.material3.ColorScheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.ui.graphics.Color
import com.google.android.material.color.utilities.DynamicColor
import com.google.android.material.color.utilities.DynamicScheme
import com.google.android.material.color.utilities.Hct
import com.google.android.material.color.utilities.MaterialDynamicColors
import com.google.android.material.color.utilities.TonalPalette
import com.google.android.material.color.utilities.Variant

/**
 * NeoBandit: Material 3 colour schemes built from one hue (App color setting), with Google's Material
 * colour utilities (the ones Android uses for wallpaper colours, shipped in Material Components).
 *
 * The palettes are more colourful than Android's own wallpaper style ("tonal spot"), which often looks
 * dull: the accent is about twice as saturated, the other colours a bit more, while backgrounds and
 * text stay almost neutral so everything remains easy to read.
 */
@SuppressLint("RestrictedApi")
object SeededColors {
    private const val PRIMARY_CHROMA = 64.0
    private const val SECONDARY_CHROMA = 24.0
    private const val TERTIARY_CHROMA = 32.0
    private const val TERTIARY_HUE_SHIFT = 60.0
    private const val NEUTRAL_CHROMA = 6.0
    private const val NEUTRAL_VARIANT_CHROMA = 10.0

    fun hueOf(argb: Int): Double = Hct.fromInt(argb).hue

    fun chromaOf(argb: Int): Double = Hct.fromInt(argb).chroma

    /**
     * [lighterAccent]: the accent one step lighter than Material's (pink: a candy-like pink instead of a
     * deep one). Text on it stays readable: white on the light theme's accent keeps a 4.5:1 contrast.
     * [primaryChroma]: the accent's strength (pink is drawn more vivid than the others).
     */
    fun scheme(
        hue: Double,
        dark: Boolean,
        lighterAccent: Boolean = false,
        primaryChroma: Double = PRIMARY_CHROMA,
    ): ColorScheme {
        val scheme =
            DynamicScheme(
                Hct.from(hue, primaryChroma, 50.0),
                Variant.TONAL_SPOT,
                dark,
                0.0,
                TonalPalette.fromHueAndChroma(hue, primaryChroma),
                TonalPalette.fromHueAndChroma(hue, SECONDARY_CHROMA),
                TonalPalette.fromHueAndChroma((hue + TERTIARY_HUE_SHIFT) % 360.0, TERTIARY_CHROMA),
                TonalPalette.fromHueAndChroma(hue, NEUTRAL_CHROMA),
                TonalPalette.fromHueAndChroma(hue, NEUTRAL_VARIANT_CHROMA),
            )
        val m = MaterialDynamicColors()

        fun DynamicColor.c() = Color(getArgb(scheme))
        val base = if (dark) darkColorScheme() else lightColorScheme()
        val colors =
            base.copy(
                primary = m.primary().c(),
                onPrimary = m.onPrimary().c(),
                primaryContainer = m.primaryContainer().c(),
                onPrimaryContainer = m.onPrimaryContainer().c(),
                inversePrimary = m.inversePrimary().c(),
                secondary = m.secondary().c(),
                onSecondary = m.onSecondary().c(),
                secondaryContainer = m.secondaryContainer().c(),
                onSecondaryContainer = m.onSecondaryContainer().c(),
                tertiary = m.tertiary().c(),
                onTertiary = m.onTertiary().c(),
                tertiaryContainer = m.tertiaryContainer().c(),
                onTertiaryContainer = m.onTertiaryContainer().c(),
                background = m.background().c(),
                onBackground = m.onBackground().c(),
                surface = m.surface().c(),
                onSurface = m.onSurface().c(),
                surfaceVariant = m.surfaceVariant().c(),
                onSurfaceVariant = m.onSurfaceVariant().c(),
                surfaceTint = m.surfaceTint().c(),
                inverseSurface = m.inverseSurface().c(),
                inverseOnSurface = m.inverseOnSurface().c(),
                error = m.error().c(),
                onError = m.onError().c(),
                errorContainer = m.errorContainer().c(),
                onErrorContainer = m.onErrorContainer().c(),
                outline = m.outline().c(),
                outlineVariant = m.outlineVariant().c(),
                scrim = m.scrim().c(),
                surfaceBright = m.surfaceBright().c(),
                surfaceDim = m.surfaceDim().c(),
                surfaceContainerLowest = m.surfaceContainerLowest().c(),
                surfaceContainerLow = m.surfaceContainerLow().c(),
                surfaceContainer = m.surfaceContainer().c(),
                surfaceContainerHigh = m.surfaceContainerHigh().c(),
                surfaceContainerHighest = m.surfaceContainerHighest().c(),
            )
        if (!lighterAccent) return colors
        val accent = TonalPalette.fromHueAndChroma(hue, primaryChroma)

        fun tone(t: Int) = Color(accent.tone(t))
        return if (dark) {
            colors.copy(
                primary = tone(LIGHTER_DARK_PRIMARY),
                surfaceTint = tone(LIGHTER_DARK_PRIMARY),
                primaryContainer = tone(LIGHTER_DARK_CONTAINER),
                inversePrimary = tone(LIGHTER_LIGHT_PRIMARY),
            )
        } else {
            colors.copy(
                primary = tone(LIGHTER_LIGHT_PRIMARY),
                surfaceTint = tone(LIGHTER_LIGHT_PRIMARY),
                primaryContainer = tone(LIGHTER_LIGHT_CONTAINER),
                inversePrimary = tone(LIGHTER_DARK_PRIMARY),
            )
        }
    }

    // Material's tones are 40/90 (light theme) and 80/30 (dark theme).
    private const val LIGHTER_LIGHT_PRIMARY = 48
    private const val LIGHTER_LIGHT_CONTAINER = 92
    private const val LIGHTER_DARK_PRIMARY = 85
    private const val LIGHTER_DARK_CONTAINER = 35
}
