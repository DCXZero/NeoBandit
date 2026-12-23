package com.swordfish.lemuroid.app.mobile.feature.settings.cores

import android.content.Context
import android.content.res.Resources
import android.text.format.Formatter
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.runtime.snapshotFlow
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalResources
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.core.content.edit
import com.alorma.compose.settings.storage.base.SettingValueState
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.WarningBox
import com.swordfish.lemuroid.app.shared.coreoptions.CoreOptionsPreferenceHelper
import com.swordfish.lemuroid.app.shared.coreoptions.DSUsername
import com.swordfish.lemuroid.app.shared.coreoptions.LemuroidCoreOption
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsList
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsSwitch
import com.swordfish.lemuroid.app.utils.android.settings.booleanPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.indexPreferenceState
import com.swordfish.lemuroid.lib.core.CoreVariablesManager
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.nativelib.NativeCoreOptions
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.lemuroid.lib.saves.ShaderCaches
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.drop
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/**
 * NeoBandit: a core's settings, in sections (a line between them), then "Reset to defaults".
 * Holding a setting offers to reset it. The defaults are NeoBandit's ([lemuroidDefaults]), else
 * the core's own. Used by the in-game menu and by Settings > Core settings.
 */
@Composable
fun CoreOptionsList(
    coreID: CoreID,
    options: List<LemuroidCoreOption>,
    lemuroidDefaults: Map<String, String>,
    inGame: Boolean = false,
) {
    val context = LocalContext.current
    // Bumped by "Reset to defaults": every setting then goes back to its default.
    var resetAll by remember { mutableIntStateOf(0) }
    var confirmResetAll by rememberSaveable { mutableStateOf(false) }

    val sections =
        remember(options) {
            options
                .groupBy { it.getSection() }
                .toSortedMap()
                .values
                .toList()
        }
    sections.forEachIndexed { index, section ->
        if (index > 0) SectionDivider()
        section.forEach { CoreOptionRow(coreID, it, lemuroidDefaults, resetAll) }
    }
    if (coreID == CoreID.MELONDS) {
        if (sections.isNotEmpty()) SectionDivider()
        DSUsernameRow(resetAll)
    }
    // A running game is using it.
    if (!inGame && ShaderCaches.option(coreID) != null) ShaderCacheRow(coreID, resetAll)

    SectionDivider()
    LemuroidSettingsMenuLink(
        title = { Text(text = stringResource(R.string.core_settings_reset_all)) },
        onClick = { confirmResetAll = true },
    )

    if (confirmResetAll) {
        ResetDialog(
            message = stringResource(R.string.core_settings_reset_all_message, coreID.coreDisplayName),
            onDismiss = { confirmResetAll = false },
            onConfirm = {
                confirmResetAll = false
                resetAll++
            },
        )
    }
}

@Composable
private fun SectionDivider() {
    HorizontalDivider(modifier = Modifier.padding(vertical = 4.dp))
}

@Composable
private fun CoreOptionRow(
    coreID: CoreID,
    option: LemuroidCoreOption,
    lemuroidDefaults: Map<String, String>,
    resetAll: Int,
) {
    val context = LocalContext.current
    val key = CoreVariablesManager.computeSharedPreferenceKey(option.getKey(), coreID.coreName)
    val default = remember(option, lemuroidDefaults) { option.getDefaultValue(lemuroidDefaults) }
    var confirmReset by rememberSaveable { mutableStateOf(false) }
    // Systems whose video filter is made for the native resolution, once it's raised.
    var filterSystems by remember { mutableStateOf<List<Pair<GameSystem, String>>>(emptyList()) }

    val description = remember(option) { option.getDescription(context) }
    // A setting with a description (a warning) is a list, so it's read before choosing.
    val values = option.getEntriesValues()
    // Two choices, one of them "disabled" (Genesis "low-pass"): a switch, stored as the core's value.
    val onIndex = values.indexOfFirst { it != "disabled" }
    val onOff = option.getKey() in ON_OFF_OPTIONS && values.size == 2 && "disabled" in values
    if (description == null && NativeCoreOptions.isSwitch(values)) {
        val booleanState = booleanPreferenceState(key, default == "enabled")
        DeleteShaderCacheWhenOff(coreID, option, booleanState)
        LemuroidSettingsSwitch(
            state = booleanState,
            title = { OptionTitle(option) },
            onLongClick = { confirmReset = true },
        )
    } else if (description == null && onOff) {
        val indexState = indexPreferenceState(key, default, values)
        LemuroidSettingsSwitch(
            state = remember(indexState, onIndex) { OnOffState(indexState, onIndex) },
            title = { OptionTitle(option) },
            onLongClick = { confirmReset = true },
        )
    } else {
        val indexState = indexPreferenceState(key, default, values)
        val shownIndex = indexState.value
        LemuroidSettingsList(
            title = { OptionTitle(option) },
            items = option.getEntries(context),
            state = indexState,
            subtitle = description?.let { { WarningBox(text = it) } },
            onLongClick = { confirmReset = true },
            onItemSelected = { index, _ ->
                // Only when the resolution changes (the chosen one can be picked again).
                if (option.raisesResolution() && index > 0 && index != shownIndex) {
                    filterSystems = ResolutionFilter.systemsToAsk(context, coreID)
                }
            },
        )
    }

    if (filterSystems.isNotEmpty()) {
        ResolutionFilterDialog(filterSystems) { filterSystems = emptyList() }
    }

    // Without a stored choice each console's own default applies again (and a per-game option
    // follows each game). The shown value follows the removal.
    val reset = {
        SharedPreferencesHelper.getSharedPreferences(context).edit { remove(key) }
    }

    LaunchedEffect(resetAll) {
        if (resetAll > 0) reset()
    }

    if (confirmReset) {
        ResetDialog(
            message = stringResource(R.string.core_settings_reset_one_message),
            onDismiss = { confirmReset = false },
            onConfirm = {
                confirmReset = false
                reset()
            },
        )
    }
}

/** NeoBandit: turning a core's shader cache off deletes it (see [ShaderCaches]). */
@Composable
private fun DeleteShaderCacheWhenOff(
    coreID: CoreID,
    option: LemuroidCoreOption,
    state: SettingValueState<Boolean>,
) {
    if (option.getKey() != ShaderCaches.option(coreID)) return
    val context = LocalContext.current
    LaunchedEffect(state) {
        snapshotFlow { state.value }
            .drop(1) // only a change, not the value shown when the page opens
            .collect { on ->
                if (!on) {
                    withContext(
                        Dispatchers.IO,
                    ) { ShaderCaches.delete(DirectoriesManager(context.applicationContext), coreID) }
                }
            }
    }
}

/** NeoBandit: frees the space the core's shader cache takes, without turning it off. */
@Composable
private fun ShaderCacheRow(
    coreID: CoreID,
    resetAll: Int,
) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val directories = remember { DirectoriesManager(context.applicationContext) }
    var size by remember { mutableLongStateOf(0L) }
    LaunchedEffect(resetAll) {
        size = withContext(Dispatchers.IO) { ShaderCaches.size(directories, coreID) }
    }
    LemuroidSettingsMenuLink(
        enabled = size > 0,
        title = { Text(text = stringResource(R.string.core_settings_delete_shader_cache)) },
        subtitle = {
            val shown =
                if (size > 0) {
                    Formatter.formatShortFileSize(context, size)
                } else {
                    stringResource(R.string.core_settings_shader_cache_empty)
                }
            Text(text = shown)
        },
        onClick = {
            scope.launch {
                size =
                    withContext(Dispatchers.IO) {
                        ShaderCaches.delete(directories, coreID)
                        ShaderCaches.size(directories, coreID)
                    }
            }
        },
    )
}

/** The setting's name, with a note under it when a change shows only after a restart. */
@Composable
private fun OptionTitle(option: LemuroidCoreOption) {
    val context = LocalContext.current
    Column {
        Text(text = option.getDisplayName(context))
        if (option.needsRestart()) {
            Text(
                text = stringResource(R.string.core_settings_needs_restart),
                style = MaterialTheme.typography.labelMedium,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
        }
    }
}

/** Options with two values, "disabled" and another that plainly means on, shown as a switch. */
private val ON_OFF_OPTIONS = setOf("genesis_plus_gx_audio_filter")

/** A two-choice setting as on/off: on is [onIndex], off the other one. */
private class OnOffState(
    private val index: SettingValueState<Int>,
    private val onIndex: Int,
) : SettingValueState<Boolean> {
    override var value: Boolean
        get() = index.value == onIndex
        set(on) {
            index.value = if (on) onIndex else 1 - onIndex
        }

    override fun reset() = index.reset()
}

/**
 * NeoBandit: only Smooth and Sharp look right at any resolution; the other video filters (CRT,
 * LCD, pixel-art upscalers) are made for the native one. When it's raised, the user is asked:
 * Smooth or Sharp, or keep the filter if they chose it themselves (not Auto or HD, the automatic
 * ones).
 */
private object ResolutionFilter {
    private val ANY_RESOLUTION = setOf("smooth", "sharp")
    private val AUTOMATIC = setOf("auto", SettingsManager.HD_FILTER)

    /** The systems of [coreID] whose filter isn't made for any resolution, with that filter. */
    fun systemsToAsk(
        context: Context,
        coreID: CoreID,
    ): List<Pair<GameSystem, String>> {
        val preferences = SharedPreferencesHelper.getSharedPreferences(context)
        val general =
            preferences.getString(
                context.getString(R.string.pref_key_shader_filter),
                SettingsManager.DEFAULT_SHADER_FILTER,
            )
                ?: SettingsManager.DEFAULT_SHADER_FILTER
        return GameSystem
            .all()
            .filter { system -> system.systemCoreConfigs.any { it.coreID == coreID } }
            .map { system ->
                val own =
                    preferences.getString(
                        SettingsManager.screenFilterSystemKey(context, system.id.dbname),
                        SettingsManager.SYSTEM_DEFAULT,
                    )
                val filter = if (own == SettingsManager.SYSTEM_DEFAULT || own == null) general else own
                system to filter
            }.filter { (_, filter) -> filter !in ANY_RESOLUTION }
    }

    fun isAutomatic(filter: String) = filter in AUTOMATIC

    fun displayName(
        resources: Resources,
        filter: String,
    ): String {
        val values = resources.getStringArray(R.array.pref_key_shader_filter_values)
        val names = resources.getStringArray(R.array.pref_key_shader_filter_display_names)
        return names.getOrNull(values.indexOf(filter)) ?: filter
    }

    fun set(
        context: Context,
        systems: List<GameSystem>,
        filter: String,
    ) {
        SharedPreferencesHelper.getSharedPreferences(context).edit {
            systems.forEach { putString(SettingsManager.screenFilterSystemKey(context, it.id.dbname), filter) }
        }
    }
}

@Composable
private fun ResolutionFilterDialog(
    systemFilters: List<Pair<GameSystem, String>>,
    onDone: () -> Unit,
) {
    val context = LocalContext.current
    val resources = LocalResources.current
    val systems = systemFilters.map { it.first }
    val names = systems.joinToString(", ") { resources.getString(it.shortTitleResId) }
    // A filter the user chose (CRT, LCD...) can be kept; the automatic ones are replaced.
    val chosen = systemFilters.map { it.second }.firstOrNull { !ResolutionFilter.isAutomatic(it) }
    val choose = { filter: String ->
        ResolutionFilter.set(context, systems, filter)
        onDone()
    }
    AlertDialog(
        onDismissRequest = onDone,
        title = { Text(text = stringResource(R.string.display_filter)) },
        text = {
            Text(
                text =
                    if (chosen == null) {
                        stringResource(R.string.video_filter_resolution_message, names)
                    } else {
                        stringResource(
                            R.string.video_filter_resolution_message_chosen,
                            ResolutionFilter.displayName(resources, chosen),
                            names,
                        )
                    },
            )
        },
        // Stacked, full width: two or three choices don't fit in a row of text buttons.
        confirmButton = {
            Column(modifier = Modifier.fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                FilledTonalButton(modifier = Modifier.fillMaxWidth(), onClick = { choose("smooth") }) {
                    Text(text = stringResource(R.string.shader_filter_names_smooth))
                }
                FilledTonalButton(modifier = Modifier.fillMaxWidth(), onClick = { choose("sharp") }) {
                    Text(text = stringResource(R.string.shader_filter_names_sharp))
                }
                if (chosen != null) {
                    TextButton(modifier = Modifier.fillMaxWidth(), onClick = onDone) {
                        Text(text = stringResource(R.string.video_filter_keep))
                    }
                }
            }
        },
    )
}

@Composable
private fun DSUsernameRow(resetAll: Int) {
    val context = LocalContext.current
    var username by remember { mutableStateOf(DSUsername.get(context)) }
    var editing by rememberSaveable { mutableStateOf(false) }
    var confirmReset by rememberSaveable { mutableStateOf(false) }

    LaunchedEffect(resetAll) {
        if (resetAll > 0) {
            DSUsername.set(context, "")
            username = ""
        }
    }

    LemuroidSettingsMenuLink(
        title = { Text(text = stringResource(R.string.core_settings_ds_username)) },
        subtitle = { Text(text = username.ifEmpty { stringResource(R.string.core_settings_ds_username_none) }) },
        onLongClick = { confirmReset = true },
        onClick = { editing = true },
    )

    if (editing) {
        var text by rememberSaveable { mutableStateOf(username) }
        AlertDialog(
            onDismissRequest = { editing = false },
            title = { Text(text = stringResource(R.string.core_settings_ds_username)) },
            text = {
                OutlinedTextField(
                    value = text,
                    onValueChange = { text = it.take(DSUsername.MAX_LENGTH) },
                    singleLine = true,
                    supportingText = { Text(text = stringResource(R.string.core_settings_ds_username_description)) },
                )
            },
            confirmButton = {
                TextButton(onClick = {
                    DSUsername.set(context, text)
                    username = DSUsername.get(context)
                    editing = false
                }) { Text(text = stringResource(android.R.string.ok)) }
            },
            dismissButton = {
                TextButton(onClick = { editing = false }) { Text(text = stringResource(R.string.cancel)) }
            },
        )
    }

    if (confirmReset) {
        ResetDialog(
            message = stringResource(R.string.core_settings_reset_one_message),
            onDismiss = { confirmReset = false },
            onConfirm = {
                confirmReset = false
                DSUsername.set(context, "")
                username = ""
            },
        )
    }
}

@Composable
internal fun ResetDialog(
    message: String,
    onDismiss: () -> Unit,
    onConfirm: () -> Unit,
) {
    AlertDialog(
        onDismissRequest = onDismiss,
        text = { Text(text = message) },
        confirmButton = {
            TextButton(onClick = onConfirm) { Text(text = stringResource(R.string.core_settings_reset)) }
        },
        dismissButton = {
            TextButton(onClick = onDismiss) { Text(text = stringResource(R.string.cancel)) }
        },
    )
}
