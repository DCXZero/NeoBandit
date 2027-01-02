package com.swordfish.lemuroid.app.shared

import androidx.compose.ui.text.AnnotatedString
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.font.Font
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontSynthesis
import androidx.compose.ui.text.withStyle
import com.swordfish.lemuroid.R

/** NeoBandit: PlayStation's symbols in our own font (scripts/symbols): others have them in odd sizes. */
private val STYLE = SpanStyle(fontFamily = FontFamily(Font(R.font.symbols)), fontSynthesis = FontSynthesis.None)
private const val SYMBOLS = "✕○□△"

fun withSymbols(text: String): AnnotatedString =
    buildAnnotatedString {
        text.forEach { if (it in SYMBOLS) withStyle(STYLE) { append(it) } else append(it) }
    }
