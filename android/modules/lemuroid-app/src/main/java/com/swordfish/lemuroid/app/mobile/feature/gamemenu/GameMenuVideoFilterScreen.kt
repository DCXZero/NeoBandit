package com.swordfish.lemuroid.app.mobile.feature.gamemenu

import android.content.Context
import android.content.SharedPreferences
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.selection.selectableGroup
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.RadioButton
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.core.content.edit
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.CautionBox
import com.swordfish.lemuroid.app.utils.android.settings.SlimSlider
import com.swordfish.lemuroid.app.utils.android.stringListResource
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import kotlin.math.roundToInt

/**
 * NeoBandit: the in-game Video filter. "Only for <console>" on top chooses whether the filters below
 * set this console's own filter (Settings > Video filter per system) or the general Video filter.
 * A picked filter shows as selected at once and applies to the game when the menu closes, like
 * turning the switch on or off.
 */
@Composable
fun GameMenuVideoFilterScreen(
    systemId: String,
    onFilterSelected: () -> Unit,
) {
    val context = LocalContext.current
    val preferences = remember { SharedPreferencesHelper.getSharedPreferences(context) }
    val systemKey = remember(systemId) { SettingsManager.screenFilterSystemKey(context, systemId) }
    val lastKey = systemKey + LAST_SUFFIX
    val globalKey = stringResource(R.string.pref_key_shader_filter)
    val values = stringListResource(R.array.pref_key_shader_filter_values)
    val names = stringListResource(R.array.pref_key_shader_filter_display_names)
    val systemTitle = remember(systemId) { runCatching { GameSystem.findById(systemId).titleResId }.getOrNull() }
    val systemName = systemTitle?.let { stringResource(it) } ?: systemId

    fun global() =
        preferences
            .getString(globalKey, SettingsManager.DEFAULT_SHADER_FILTER)
            ?.takeIf { it in values }
            ?: SettingsManager.DEFAULT_SHADER_FILTER

    // A filter that no longer exists (e.g. one removed in an update) counts as not set.
    fun own() =
        preferences
            .getString(systemKey, SettingsManager.SYSTEM_DEFAULT)
            ?.takeIf { it in values }
            ?: SettingsManager.SYSTEM_DEFAULT

    var perSystem by remember { mutableStateOf(own() != SettingsManager.SYSTEM_DEFAULT) }
    // Read again whenever a filter is picked, so the new one shows as selected right away (the
    // game itself shows it once the menu closes).
    var picks by remember { mutableStateOf(0) }
    val current = remember(perSystem, picks) { if (perSystem) own() else global() }

    Column(
        modifier =
            Modifier
                .fillMaxWidth()
                .verticalScroll(rememberScrollState()),
    ) {
        // NeoBandit: filters cost speed on every frame; heavy ones slow weak TVs and phones down.
        CautionBox(
            text = stringResource(R.string.video_filter_warning),
            modifier = Modifier.padding(16.dp),
        )
        Row(
            modifier =
                Modifier
                    .fillMaxWidth()
                    .height(56.dp)
                    .toggleable(value = perSystem, role = Role.Switch) { on ->
                        // On: this console's own filter comes back (the one it had before the switch
                        // was turned off), or else it starts from the general one. Off: it follows the
                        // general filter, and its own is kept for when the switch is turned on again.
                        preferences.edit {
                            if (on) {
                                putString(
                                    systemKey,
                                    preferences.getString(lastKey, null)?.takeIf { it in values } ?: global(),
                                )
                            } else {
                                putString(lastKey, own())
                                putString(systemKey, SettingsManager.SYSTEM_DEFAULT)
                            }
                        }
                        perSystem = on
                    }.padding(horizontal = 16.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Text(
                text = stringResource(R.string.video_filter_only_for_system, systemName),
                style = MaterialTheme.typography.bodyLarge,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
                modifier = Modifier.weight(1f),
            )
            Switch(checked = perSystem, onCheckedChange = null)
        }
        HorizontalDivider()
        Column(modifier = Modifier.selectableGroup()) {
            names.forEachIndexed { index, name ->
                val value = values[index]
                Row(
                    modifier =
                        Modifier
                            .fillMaxWidth()
                            .height(56.dp)
                            .selectable(
                                role = Role.RadioButton,
                                selected = value == current,
                                onClick = {
                                    preferences.edit { putString(if (perSystem) systemKey else globalKey, value) }
                                    picks++
                                    onFilterSelected()
                                },
                            ).padding(horizontal = 16.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    RadioButton(selected = value == current, onClick = null)
                    Text(
                        text = name,
                        style = MaterialTheme.typography.bodyLarge,
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis,
                        modifier = Modifier.padding(start = 16.dp),
                    )
                }
                // NeoBandit: HD mode's quality (the same setting as in Settings), always under HD mode;
                // greyed out while another filter is chosen.
                if (value == SettingsManager.HD_FILTER) {
                    HdQualityRow(preferences, enabled = value == current, onChanged = onFilterSelected)
                }
            }
        }
    }
}

@Composable
private fun HdQualityRow(
    preferences: SharedPreferences,
    enabled: Boolean,
    onChanged: () -> Unit,
) {
    val key = stringResource(R.string.pref_key_hd_mode_quality)
    var quality by remember {
        mutableIntStateOf(preferences.getInt(key, SettingsManager.DEFAULT_HD_MODE_QUALITY).coerceIn(0, 2))
    }
    val names =
        listOf(
            stringResource(R.string.settings_hd_quality_low),
            stringResource(R.string.settings_hd_quality_mid),
            stringResource(R.string.settings_hd_quality_high),
        )
    // A slim slider like the one in Settings > Video filter, with the chosen quality next to the title.
    Column(modifier = Modifier.padding(start = 56.dp, end = 16.dp, bottom = 8.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(
                text = stringResource(R.string.settings_title_hd_quality),
                style = MaterialTheme.typography.bodyMedium,
                color = MaterialTheme.colorScheme.onSurfaceVariant.copy(alpha = if (enabled) 1f else DISABLED_ALPHA),
                modifier = Modifier.weight(1f),
            )
            Text(
                text = names[quality],
                style = MaterialTheme.typography.bodyMedium,
                color = MaterialTheme.colorScheme.primary.copy(alpha = if (enabled) 1f else DISABLED_ALPHA),
            )
        }
        SlimSlider(
            modifier = Modifier.fillMaxWidth(),
            value = quality.toFloat(),
            onValueChange = {
                val index = it.roundToInt().coerceIn(0, names.lastIndex)
                if (index != quality) {
                    quality = index
                    preferences.edit { putInt(key, index) }
                    onChanged()
                }
            },
            valueRange = 0f..names.lastIndex.toFloat(),
            steps = names.size - 2,
            enabled = enabled,
        )
    }
}

private const val DISABLED_ALPHA = 0.38f

private const val LAST_SUFFIX = "_last"

/** NeoBandit: the filter the game shows for [systemId] (its own, or the general one) and HD quality. */
fun videoFilterSignature(
    context: Context,
    systemId: String,
): String {
    val preferences = SharedPreferencesHelper.getSharedPreferences(context)
    val own =
        preferences.getString(
            SettingsManager.screenFilterSystemKey(context, systemId),
            SettingsManager.SYSTEM_DEFAULT,
        )
    val filter =
        if (own == null || own == SettingsManager.SYSTEM_DEFAULT) {
            preferences.getString(
                context.getString(R.string.pref_key_shader_filter),
                SettingsManager.DEFAULT_SHADER_FILTER,
            )
        } else {
            own
        }
    val quality =
        preferences.getInt(
            context.getString(R.string.pref_key_hd_mode_quality),
            SettingsManager.DEFAULT_HD_MODE_QUALITY,
        )
    return "$filter|$quality"
}

/** NeoBandit: the filter games of [systemId] have now, by its name. */
@Composable
fun currentVideoFilterName(systemId: String): String {
    val context = LocalContext.current
    val preferences = SharedPreferencesHelper.getSharedPreferences(context)
    val values = stringListResource(R.array.pref_key_shader_filter_values)
    val own = preferences.getString(SettingsManager.screenFilterSystemKey(context, systemId), null)
    val general = preferences.getString(stringResource(R.string.pref_key_shader_filter), null)
    val current = listOf(own, general).firstOrNull { it in values } ?: SettingsManager.DEFAULT_SHADER_FILTER
    return stringListResource(R.array.pref_key_shader_filter_display_names)[values.indexOf(current).coerceAtLeast(0)]
}
