package com.swordfish.lemuroid.app.mobile.shared.compose.ui

import android.annotation.SuppressLint
import androidx.compose.material3.ColorScheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.toArgb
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
 * dull: the accent is about twice as saturated, the other colours clearly more, while backgrounds and
 * text stay almost neutral so everything remains easy to read.
 */
@SuppressLint("RestrictedApi")
object SeededColors {
    private const val PRIMARY_CHROMA = 64.0
    private const val VIVID_CHROMA = 90.0

    /** More than any colour has. */
    private const val MAX_CHROMA = 200.0
    private const val SOFT_CHROMA = 56.0
    private const val SECONDARY_CHROMA = 40.0
    private const val TERTIARY_CHROMA = 40.0
    private const val TERTIARY_HUE_SHIFT = 60.0
    private const val NEUTRAL_CHROMA = 6.0
    private const val NEUTRAL_VARIANT_CHROMA = 10.0
    private const val GRAY_CHROMA = 6.0

    /** Brown and slate have less; the rest of their schemes isn't more colourful than they are. */
    private const val MUTED_CHROMA = 32.0

    fun chromaOf(argb: Int): Double = Hct.fromInt(argb).chroma

    /** As light as [color], without its colour. */
    fun gray(color: Color): Color = Color(Hct.from(0.0, 0.0, Hct.fromInt(color.toArgb()).tone).toInt())

    /** A fixed colour's scheme, with its own shades instead of Material's; those have only what's almost neutral. */
    fun scheme(
        preset: AppColorPreset,
        dark: Boolean,
    ): ColorScheme {
        val chroma = chromaOf(preset.base)
        val (accent, other) = if (dark) preset.light to preset.dark else preset.dark to preset.light
        val (container, content) = if (dark) preset.deep to preset.soft else preset.soft to preset.deep
        return scheme(preset.base, dark, if (chroma < MUTED_CHROMA) chroma else maxOf(PRIMARY_CHROMA, chroma))
            .withAccents(Color(accent), Color(other))
            .withContainers(Color(container), Color(content))
    }

    /** One colour for all that's coloured. */
    private fun ColorScheme.withContainers(
        container: Color,
        content: Color,
    ) = copy(
        primaryContainer = container,
        onPrimaryContainer = content,
        secondary = primary,
        onSecondary = onPrimary,
        secondaryContainer = container,
        onSecondaryContainer = content,
        tertiary = primary,
        onTertiary = onPrimary,
        tertiaryContainer = container,
        onTertiaryContainer = content,
    )

    /** From the hue of [seed], with strong accents that can be read. */
    fun vividScheme(
        seed: Int,
        dark: Boolean,
    ): ColorScheme {
        val hue = Hct.fromInt(seed).hue
        // Each hue is strongest at a tone of its own.
        val strongest = (62..76 step 2).map { Hct.from(hue, MAX_CHROMA, it.toDouble()) }.maxBy { it.chroma }
        // Softer and a little lighter than that one, which glares on a dark page.
        val onDark = Hct.from(hue, minOf(strongest.chroma * 0.85, SOFT_CHROMA), strongest.tone + 4)
        val onLight = Hct.from(hue, MAX_CHROMA, 43.0)
        val (accent, other) = if (dark) onDark to onLight else onLight to onDark
        return scheme(seed, dark, VIVID_CHROMA).withAccents(Color(accent.toInt()), Color(other.toInt()))
    }

    private fun ColorScheme.withAccents(
        accent: Color,
        inverse: Color,
    ) = copy(primary = accent, surfaceTint = accent, inversePrimary = inverse)

    /** From the hue of [seed]; an almost grey one gives pure greys. [primaryChroma]: the accent's strength. */
    fun scheme(
        seed: Int,
        dark: Boolean,
        primaryChroma: Double = PRIMARY_CHROMA,
    ): ColorScheme {
        val hue = Hct.fromInt(seed).hue
        val most = if (chromaOf(seed) < GRAY_CHROMA) 0.0 else primaryChroma

        fun palette(
            chroma: Double,
            shift: Double = 0.0,
        ) = TonalPalette.fromHueAndChroma((hue + shift) % 360.0, minOf(chroma, most))
        val scheme =
            DynamicScheme(
                Hct.from(hue, minOf(primaryChroma, most), 50.0),
                Variant.TONAL_SPOT,
                dark,
                0.0,
                palette(primaryChroma),
                palette(SECONDARY_CHROMA),
                palette(TERTIARY_CHROMA, TERTIARY_HUE_SHIFT),
                palette(NEUTRAL_CHROMA),
                palette(NEUTRAL_VARIANT_CHROMA),
            )
        val m = MaterialDynamicColors()

        fun DynamicColor.c() = Color(getArgb(scheme))
        val base = if (dark) darkColorScheme() else lightColorScheme()
        return base.copy(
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
    }
}
