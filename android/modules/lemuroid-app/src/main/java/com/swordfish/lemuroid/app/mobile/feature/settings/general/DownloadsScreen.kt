package com.swordfish.lemuroid.app.mobile.feature.settings.general

import android.content.Context
import android.text.format.Formatter
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Download
import androidx.compose.material3.Button
import androidx.compose.material3.Checkbox
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TriStateCheckbox
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.state.ToggleableState
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.shared.cheats.CheatsDownloadWork
import com.swordfish.lemuroid.app.shared.covers.CoversDownloadWork
import com.swordfish.lemuroid.app.shared.library.DownloadSettings
import com.swordfish.lemuroid.app.shared.library.LibraryIndexScheduler
import com.swordfish.lemuroid.app.shared.loading.LoadingAnimation
import com.swordfish.lemuroid.app.shared.notices.AppNotices
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidCardSettingsGroup
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsPage
import com.swordfish.lemuroid.app.utils.android.settings.LocalTVSettingsPage
import com.swordfish.lemuroid.lib.core.CoreUpdater
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.SystemID
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import kotlinx.coroutines.delay

/**
 * NeoBandit: "Download resources". Cores, covers and cheats are normally fetched when needed; this
 * downloads them now (optionally only over Wi-Fi), for the games and consoles in the library.
 */
class CoreDownloads(
    private val appContext: Context,
    private val retrogradeDb: RetrogradeDatabase,
    private val coreUpdater: CoreUpdater,
) {
    /**
     * A core, labelled "Nintendo" after the consoles it runs; [inLibrary] when one of those
     * consoles has games in the library.
     */
    data class Choice(
        val coreID: CoreID,
        val label: String,
        val status: CoreUpdater.CoreStatus,
        val inLibrary: Boolean,
    ) {
        val section: Section
            get() =
                when {
                    status.bundled -> Section.INCLUDED
                    status.installed -> Section.DOWNLOADED
                    else -> Section.AVAILABLE
                }
    }

    /** NeoBandit: how the list is grouped, in this order. */
    enum class Section(
        val titleId: Int,
    ) {
        AVAILABLE(R.string.downloads_section_available),
        DOWNLOADED(R.string.downloads_section_downloaded),
        INCLUDED(R.string.downloads_section_included),
    }

    /**
     * Every core NeoBandit can use, grouped: available for download (those for consoles in the
     * library first), downloaded, included with the app.
     */
    suspend fun choices(): List<Choice> {
        val librarySystems = retrogradeDb.gameDao().selectSystems().toSet()
        // NeoBandit: cores this phone can't run (e.g. 3DS on 32-bit phones) aren't offered.
        val byCore =
            GameSystem
                .all()
                .filter { system ->
                    val only = system.systemCoreConfigs.first().supportedOnlyArchitectures
                    only == null ||
                        android.os.Build.SUPPORTED_ABIS
                            .any { it in only }
                }.groupBy { it.systemCoreConfigs.first().coreID }
        val statuses = coreUpdater.coreStatus(appContext, byCore.keys.toList())
        return byCore
            .map { (coreID, coreSystems) ->
                // NeoBandit: full console names ("Super Nintendo", not "SNES") for casual players; the
                // core's name only for arcade, where two cores run the same kind of games.
                val names =
                    coreSystems
                        .map {
                            when (it.id) {
                                SystemID.FBNEO, SystemID.MAME2003PLUS -> {
                                    "${appContext.getString(
                                        com.swordfish.lemuroid.lib.R.string.game_system_title_arcade,
                                    )} (${coreID.coreDisplayName})"
                                }

                                else -> {
                                    appContext.getString(it.titleResId)
                                }
                            }
                        }.distinct()
                        .sorted()
                Choice(
                    coreID = coreID,
                    label = names.joinToString(", "),
                    status = statuses[coreID] ?: CoreUpdater.CoreStatus(false, null),
                    inLibrary = coreSystems.any { it.id.dbname in librarySystems },
                )
            }.sortedWith(compareBy<Choice>({ it.section }, { !it.inLibrary }, { it.label.lowercase() }))
    }

    fun start(
        cores: List<CoreID>,
        covers: Boolean,
        cheats: Boolean,
        wifiOnly: Boolean,
    ) {
        if (cores.isNotEmpty()) LibraryIndexScheduler.scheduleCoreDownload(appContext, cores, wifiOnly)
        if (covers) CoversDownloadWork.start(appContext, wifiOnly)
        // NeoBandit: cheat files are tiny (most under 10 KB; a whole library is a few MB), so they
        // don't wait for Wi-Fi.
        if (cheats) CheatsDownloadWork.start(appContext, wifiOnly = false)
    }
}

val LocalCoreDownloads = staticCompositionLocalOf<CoreDownloads?> { null }

/**
 * NeoBandit: the "Download resources" page: covers, cheats and Wi-Fi first, then every core by
 * section (available, downloaded, included), and a Download button that stays at the bottom.
 */
@Composable
fun DownloadsScreen(
    modifier: Modifier = Modifier,
    onStarted: () -> Unit,
) {
    val context = LocalContext.current
    val downloads = LocalCoreDownloads.current ?: return
    var choices by remember { mutableStateOf<List<CoreDownloads.Choice>?>(null) }
    val selectedCores = remember { mutableStateListOf<CoreID>() }
    var covers by remember { mutableStateOf(true) }
    var cheats by remember { mutableStateOf(true) }
    var wifiOnly by remember { mutableStateOf(DownloadSettings.wifiOnly(context)) }
    // Once started, the page is leaving: a second tap would start again and leave Settings too.
    var started by remember { mutableStateOf(false) }

    LaunchedEffect(Unit) {
        val loaded = runCatching { downloads.choices() }.getOrDefault(emptyList())
        // Cores for the consoles in the library are ticked; the others can be added.
        selectedCores.addAll(loaded.filter { it.inLibrary && !it.status.installed }.map { it.coreID })
        choices = loaded
        // While open, the list follows downloads finishing in the background.
        while (true) {
            delay(REFRESH_MS)
            val refreshed = runCatching { downloads.choices() }.getOrNull() ?: continue
            selectedCores.removeAll { id -> refreshed.any { it.coreID == id && it.status.installed } }
            choices = refreshed
        }
    }

    val start = {
        started = true
        downloads.start(selectedCores.toList(), covers, cheats, wifiOnly)
        AppNotices.show(context, R.string.downloads_started)
        onStarted()
    }
    val canStart = !started && (covers || cheats || selectedCores.isNotEmpty())
    val onTV = LocalTVSettingsPage.current

    Column(modifier = modifier.fillMaxSize()) {
        LemuroidSettingsPage(modifier = Modifier.weight(1f)) {
            Text(
                modifier = Modifier.padding(horizontal = 16.dp),
                text = stringResource(R.string.downloads_message),
                style = MaterialTheme.typography.bodyMedium,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            LemuroidCardSettingsGroup(title = { Text(text = stringResource(R.string.downloads_action)) }) {
                // At the end, a remote would only get there after every core.
                if (onTV) {
                    LemuroidSettingsMenuLink(
                        enabled = canStart,
                        icon = { Icon(Icons.Filled.Download, contentDescription = null) },
                        title = { Text(text = stringResource(R.string.downloads_action)) },
                        onClick = start,
                    )
                }
                CheckRow(stringResource(R.string.downloads_covers), null, covers) { covers = !covers }
                CheckRow(stringResource(R.string.downloads_cheats), null, cheats) { cheats = !cheats }
                LemuroidSettingsMenuLink(
                    title = { Text(text = stringResource(R.string.downloads_wifi_only)) },
                    action = { Switch(checked = wifiOnly, onCheckedChange = null) },
                    onClick = { wifiOnly = !wifiOnly },
                )
            }

            val loaded = choices
            if (loaded == null) {
                LoadingAnimation(modifier = Modifier.align(Alignment.CenterHorizontally).padding(24.dp))
            } else {
                CoreDownloads.Section.entries.forEach { section ->
                    val cores = loaded.filter { it.section == section }
                    if (cores.isNotEmpty()) {
                        LemuroidCardSettingsGroup(title = { Text(text = stringResource(section.titleId)) }) {
                            if (section == CoreDownloads.Section.AVAILABLE) {
                                AllCoresRow(cores.map { it.coreID }, selectedCores)
                                HorizontalDivider()
                            }
                            cores.forEach { CoreRow(it, selectedCores) }
                        }
                    }
                }
            }
        }
        if (onTV) return@Column
        HorizontalDivider()
        Button(
            modifier = Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 8.dp),
            enabled = canStart,
            onClick = start,
        ) { Text(text = stringResource(R.string.downloads_action)) }
    }
}

private const val REFRESH_MS = 3000L

/** Ticks or unticks every core available for download. */
@Composable
private fun AllCoresRow(
    available: List<CoreID>,
    selectedCores: MutableList<CoreID>,
) {
    val state =
        when {
            selectedCores.isEmpty() -> ToggleableState.Off
            selectedCores.containsAll(available) -> ToggleableState.On
            else -> ToggleableState.Indeterminate
        }
    LemuroidSettingsMenuLink(
        icon = { TriStateCheckbox(state = state, onClick = null) },
        title = { Text(text = stringResource(R.string.downloads_all_cores)) },
        subtitle = {
            Text(
                text = stringResource(R.string.downloads_cores_selected, selectedCores.size, available.size),
            )
        },
        onClick = {
            val all = state != ToggleableState.On
            selectedCores.clear()
            if (all) selectedCores.addAll(available)
        },
    )
}

@Composable
private fun CoreRow(
    choice: CoreDownloads.Choice,
    selectedCores: MutableList<CoreID>,
) {
    val context = LocalContext.current
    val detail =
        when (choice.section) {
            CoreDownloads.Section.AVAILABLE -> {
                choice.status.sizeBytes?.let {
                    Formatter.formatShortFileSize(
                        context,
                        it,
                    )
                }
            }

            else -> {
                null
            }
        }
    if (choice.section == CoreDownloads.Section.AVAILABLE) {
        val selected = choice.coreID in selectedCores
        CheckRow(choice.label, detail, selected) {
            if (selected) selectedCores.remove(choice.coreID) else selectedCores.add(choice.coreID)
        }
    } else {
        // Already on the device: listed, nothing to choose.
        LemuroidSettingsMenuLink(
            enabled = false,
            title = { Text(text = choice.label) },
            onClick = { },
        )
    }
}

@Composable
private fun CheckRow(
    label: String,
    detail: String?,
    checked: Boolean,
    onToggle: () -> Unit,
) {
    LemuroidSettingsMenuLink(
        icon = { Checkbox(checked = checked, onCheckedChange = null) },
        title = { Text(text = label) },
        subtitle = detail?.let { { Text(text = it) } },
        onClick = onToggle,
    )
}
