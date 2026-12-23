package com.swordfish.lemuroid.app.mobile.feature.settings.cores

import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.shared.coreoptions.CoreOptionsCache
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidCardSettingsGroup
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsPage
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.GameSystem

/**
 * NeoBandit: the settings of every core, one category per core. They're the same settings as the
 * in-game menu's core options, and apply to every console that uses the core.
 */
@Composable
fun CoreSettingsScreen(modifier: Modifier = Modifier) {
    val context = LocalContext.current
    // NeoBandit: sorted by the consoles each core runs: "Arcade (FBNeo)", "GB, GBC (Gambatte)"...
    val cores =
        remember(context) {
            GameSystem
                .all()
                .flatMap { it.systemCoreConfigs }
                .filter { it.exposedSettings.isNotEmpty() || it.exposedAdvancedSettings.isNotEmpty() }
                // Cores this device can't run (e.g. 64-bit only ones) have no settings to change.
                .filter { config ->
                    config.supportedOnlyArchitectures?.let { only ->
                        android.os.Build.SUPPORTED_ABIS
                            .any { it in only }
                    } ?: true
                }.map { it.coreID }
                .distinct()
                .map { it to coreTitle(context, it) }
                .sortedBy { it.second.lowercase() }
        }

    LemuroidSettingsPage(modifier = modifier.fillMaxSize()) {
        cores.forEach { (coreID, title) ->
            val options = remember(coreID) { CoreOptionsCache.load(context, coreID) }
            LemuroidCardSettingsGroup(title = { Text(text = title) }) {
                if (options.isEmpty()) {
                    Text(
                        modifier = Modifier.padding(16.dp),
                        text = stringResource(R.string.core_settings_play_first),
                        style = MaterialTheme.typography.bodyMedium,
                    )
                } else {
                    val lemuroidDefaults = remember(coreID) { CoreOptionsCache.lemuroidDefaults(coreID) }
                    CoreOptionsList(coreID, options, lemuroidDefaults)
                }
            }
        }
    }
}

private fun coreTitle(
    context: android.content.Context,
    coreID: CoreID,
): String {
    val systems =
        GameSystem
            .all()
            .filter { system -> system.systemCoreConfigs.any { it.coreID == coreID } }
            .map { context.getString(it.shortTitleResId) }
            .sorted()
    return "${systems.joinToString(", ")} (${coreID.coreDisplayName})"
}
