package com.swordfish.lemuroid.app.mobile.feature.settings.about

import android.content.Context
import android.content.Intent
import androidx.compose.foundation.focusable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsFocusedAsState
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyListScope
import androidx.compose.foundation.lazy.items
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.ContentCopy
import androidx.compose.material.icons.filled.ExpandLess
import androidx.compose.material.icons.filled.ExpandMore
import androidx.compose.material.icons.filled.Share
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.State
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink
import com.swordfish.lemuroid.app.utils.android.settings.LocalTVSettingsPage
import com.swordfish.lemuroid.app.utils.android.settings.tvRowBackground
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.SystemID
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import timber.log.Timber

/** NeoBandit: the end of what the app and its games wrote in the system's log, the newest first. */
@Composable
fun LogScreen(modifier: Modifier = Modifier) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val lines by loaded(emptyList()) { readLog() }
    ReadingList(modifier) {
        if (lines.isNotEmpty()) {
            // With the version info: they belong together in a report.
            val report =
                suspend {
                    VersionReport.create(context) + "\n\n" + lines.joinToString("\n").takeLast(MOST_SHARED)
                }
            item {
                LemuroidSettingsMenuLink(
                    icon = { Icon(Icons.Filled.ContentCopy, contentDescription = null) },
                    title = { Text(text = stringResource(R.string.about_copy)) },
                    onClick = { scope.launch { context.copy(report()) } },
                )
            }
            item {
                // A TV has nothing to share it with.
                if (LocalTVSettingsPage.current) return@item
                LemuroidSettingsMenuLink(
                    icon = { Icon(Icons.Filled.Share, contentDescription = null) },
                    title = { Text(text = stringResource(R.string.about_share)) },
                    onClick = { scope.launch { context.share(report()) } },
                )
            }
        }
        items(lines.asReversed()) {
            ReadText(it, MaterialTheme.typography.bodySmall.copy(fontFamily = FontFamily.Monospace))
        }
    }
}

/** NeoBandit: every system the app plays, and the core that emulates it: by maker, as in the desktop app. */
@Composable
fun SystemsListScreen(modifier: Modifier = Modifier) {
    ReadingList(modifier) {
        val left = GameSystem.all().toMutableList()
        MAKERS.forEachIndexed { index, (maker, ids) ->
            val systems = ids.mapNotNull { id -> left.find { it.id == id } }
            left.removeAll(systems)
            item { Heading(maker()) }
            // New ones are with the last, until they get a place.
            items(if (index == MAKERS.lastIndex) systems + left else systems) { system ->
                LemuroidSettingsMenuLink(
                    title = { Text(text = stringResource(system.titleResId)) },
                    subtitle = {
                        Text(
                            text =
                                system.systemCoreConfigs
                                    .first()
                                    .coreID.coreDisplayName,
                        )
                    },
                    onClick = {},
                )
            }
        }
    }
}

private val MAKERS: List<Pair<@Composable () -> String, List<SystemID>>> =
    listOf(
        Pair(
            { "Nintendo" },
            listOf(
                SystemID.NES,
                SystemID.SNES,
                SystemID.N64,
                SystemID.VIRTUALBOY,
                SystemID.GB,
                SystemID.GBC,
                SystemID.GBA,
                SystemID.NDS,
                SystemID.NINTENDO_3DS,
                SystemID.POKEMINI,
            ),
        ),
        Pair({ "Sony" }, listOf(SystemID.PSX, SystemID.PSP)),
        Pair(
            { "Sega" },
            listOf(
                SystemID.SG1000,
                SystemID.SMS,
                SystemID.GENESIS,
                SystemID.SEGACD,
                SystemID.SEGA32X,
                SystemID.DREAMCAST,
                SystemID.GG,
            ),
        ),
        Pair({ stringResource(R.string.about_systems_arcade) }, listOf(SystemID.FBNEO, SystemID.MAME2003PLUS)),
        Pair({ "SNK" }, listOf(SystemID.NEOGEOCD, SystemID.NGP, SystemID.NGC)),
        Pair({ "Atari" }, listOf(SystemID.ATARI2600, SystemID.ATARI5200, SystemID.ATARI7800, SystemID.LYNX)),
        Pair(
            { stringResource(R.string.about_systems_others) },
            listOf(
                SystemID.PC_ENGINE,
                SystemID.WS,
                SystemID.WSC,
                SystemID.COLECOVISION,
                SystemID.INTELLIVISION,
                SystemID.VECTREX,
                SystemID.DOS,
            ),
        ),
    )

/** NeoBandit: the projects the app is made with: the desktop app's own list. */
@Composable
fun CreditsScreen(modifier: Modifier = Modifier) {
    val context = LocalContext.current
    val lines by loaded(emptyList()) { context.readAbout("credits.tsv").lines().filter { it.isNotEmpty() } }
    ReadingList(modifier) {
        items(lines) { line ->
            if (line.startsWith("# ")) return@items Heading(line.drop(2))
            val (name, authors, use, license, page) = line.split('\t')
            LemuroidSettingsMenuLink(
                title = { Text(text = name) },
                subtitle = {
                    Text(
                        text = listOf(authors, use, license).filter { it.isNotEmpty() }.joinToString(" · "),
                    )
                },
                onClick = { context.openUrl(page) },
            )
        }
    }
}

private class License(
    /** Of the part that starts with it. */
    val heading: String?,
    val name: String,
    val paragraphs: List<String>,
) {
    /** The names of some come with it. */
    val address = name.substringAfter(" (http", "").takeIf { it.isNotEmpty() }?.let { "http" + it.removeSuffix(")") }
}

/** NeoBandit: the app's license and those of all that's in it: each one opens under its name. */
@Composable
fun LicensesScreen(modifier: Modifier = Modifier) {
    val context = LocalContext.current
    val licenses by loaded(emptyList()) {
        listOf(License(null, "NeoBandit (GPL-3.0)", paragraphsOf(context.readAbout("COPYING")))) +
            othersLicenses(context.readAbout("THIRD-PARTY-LICENSES.txt"))
    }
    var opened by rememberSaveable { mutableStateOf<Int?>(null) }
    ReadingList(modifier) {
        licenses.forEachIndexed { index, license ->
            license.heading?.let { item(key = "heading$index") { Heading(it) } }
            item(key = index) {
                LemuroidSettingsMenuLink(
                    title = { Text(text = license.name.substringBefore(" (http")) },
                    subtitle = license.address?.let { { Text(text = it) } },
                    action = {
                        val icon = if (opened == index) Icons.Filled.ExpandLess else Icons.Filled.ExpandMore
                        Icon(icon, contentDescription = null)
                    },
                    onClick = { opened = index.takeIf { opened != index } },
                )
            }
            if (opened == index) {
                items(license.paragraphs) { ReadText(it, MaterialTheme.typography.bodySmall) }
            }
        }
    }
}

/**
 * Titles have a line of "=" over and under them, and the projects' names are between hyphens. As
 * BigScreen::othersLicensesPage() of the desktop app.
 */
private fun othersLicenses(text: String): List<License> {
    val marks = Regex("\\n={100}\\n([^\\n]+)\\n={100}\\n|(?<=\\n\\n)\\n--- ([^\\n]+) ---\\n").findAll(text).toList()
    var heading: String? = null
    val result = mutableListOf<License>()
    marks.forEachIndexed { index, mark ->
        val part = mark.groupValues[1]
        if (part.isNotEmpty()) heading = part
        val end = marks.getOrNull(index + 1)?.range?.first ?: text.length
        val paragraphs = paragraphsOf(text.substring(mark.range.last + 1, end))
        if (paragraphs.isEmpty()) return@forEachIndexed
        // What's before the projects of a part has its name.
        result += License(heading, mark.groupValues[2].ifEmpty { part }, paragraphs)
        heading = null
    }
    return result
}

private val LIST_LINE = Regex("\\n(?=\\s*(- |\\* |\\d+\\. ))")

/** Their lines are cut for another width: only the paragraphs and lists stay. */
private fun paragraphsOf(text: String) =
    text
        .split(Regex("\\n\\s*\\n"))
        .map { paragraph ->
            paragraph
                .trim()
                .replace(LIST_LINE, "\r")
                .replace('\n', ' ')
                .split('\r')
                .joinToString("\n") { it.trim().replace(Regex("\\s+"), " ") }
        }.filter { it.isNotEmpty() }

private fun Context.readAbout(name: String) = assets.open("about/$name").bufferedReader().use { it.readText() }

private fun readLog(): List<String> =
    runCatching {
        // An app only gets its own lines: also the games', which have another process.
        val process =
            ProcessBuilder(
                "logcat",
                "-d",
                "-v",
                "time",
                "-t",
                "$MOST_LINES",
            ).redirectErrorStream(true).start()
        process.inputStream
            .bufferedReader()
            .useLines { lines -> lines.map { it.take(MOST_LINE) }.toList() }
    }.onFailure { Timber.e(it, "The log can't be read") }.getOrDefault(emptyList())

private fun Context.share(text: String) {
    val send = Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, text)
    startActivity(Intent.createChooser(send, null))
}

/** Read once, not on the main thread. */
@Composable
private fun <T> loaded(
    empty: T,
    load: () -> T,
): State<T> = produceState(empty) { value = withContext(Dispatchers.IO) { load() } }

@Composable
private fun ReadingList(
    modifier: Modifier,
    content: LazyListScope.() -> Unit,
) {
    LazyColumn(
        modifier = modifier.fillMaxSize(),
        contentPadding = PaddingValues(vertical = 12.dp),
        content = content,
    )
}

@Composable
private fun Heading(text: String) {
    Text(
        text = text,
        style = MaterialTheme.typography.titleSmall,
        fontWeight = FontWeight.SemiBold,
        color = MaterialTheme.colorScheme.primary,
        modifier = Modifier.padding(start = 16.dp, end = 16.dp, top = 16.dp, bottom = 4.dp),
    )
}

/** On a TV the cursor goes over it: it's how pages scroll. */
@Composable
private fun ReadText(
    text: String,
    style: TextStyle,
) {
    val onTV = LocalTVSettingsPage.current
    val interaction = remember { MutableInteractionSource() }
    val focused by interaction.collectIsFocusedAsState()
    Box(
        modifier =
            Modifier
                .fillMaxWidth()
                .then(if (onTV) Modifier.focusable(interactionSource = interaction) else Modifier)
                .tvRowBackground(focused, enabled = false)
                .padding(horizontal = if (onTV) 0.dp else 16.dp, vertical = 4.dp),
    ) {
        Text(text = text, style = style, color = MaterialTheme.colorScheme.onSurfaceVariant)
    }
}

private const val MOST_LINES = 600
private const val MOST_LINE = 300

/** In characters: Android has a limit for what one app sends to another. */
private const val MOST_SHARED = 100_000
