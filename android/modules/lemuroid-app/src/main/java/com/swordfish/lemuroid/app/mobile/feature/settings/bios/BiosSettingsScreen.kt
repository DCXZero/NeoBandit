package com.swordfish.lemuroid.app.mobile.feature.settings.bios

import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.material3.LocalContentColor
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LocalDarkTheme
import com.swordfish.lemuroid.app.shared.loading.LoadingBar
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidCardSettingsGroup
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsPage
import com.swordfish.lemuroid.lib.bios.Bios
import com.swordfish.lemuroid.lib.bios.BiosManager
import com.swordfish.lemuroid.lib.library.GameSystem

/** The same list as in the Windows and Linux app, on phones and on TVs. */
@Composable
fun BiosScreen(
    modifier: Modifier = Modifier,
    viewModel: BiosSettingsViewModel,
) {
    val files =
        viewModel.files
            .collectAsState()
            .value
    val checking by viewModel.checking.collectAsState()
    val needed by viewModel.needed.collectAsState()
    needed?.let { NeededBiosDialog(it) { viewModel.needed.value = null } }

    LemuroidSettingsPage(modifier = modifier.fillMaxSize()) {
        LemuroidCardSettingsGroup {
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(R.string.bios_check_title)) },
                subtitle = { Text(text = stringResource(R.string.bios_needed_title)) },
                action = if (checking) ({ LoadingBar() }) else null,
                onClick = viewModel::check,
            )
        }
        if (files.isNotEmpty()) {
            val stateWidth = widestState()
            LemuroidCardSettingsGroup {
                files.forEach { BiosEntry(it, stateWidth) }
            }
        }
    }
}

@Composable
fun BiosEntry(
    file: BiosManager.Listed,
    stateWidth: Dp,
) {
    val system = stringResource(GameSystem.findById(file.bios.systemID.dbname).titleResId)
    LemuroidSettingsMenuLink(
        title = { Text(text = file.bios.displayName()) },
        subtitle = { Text(text = "$system · ${file.bios.description}") },
        action = {
            Box(modifier = Modifier.width(stateWidth), contentAlignment = Alignment.CenterStart) {
                if (file.found) FoundCheck(Modifier.align(Alignment.Center)) else NeedText(file.bios.need)
            }
        },
        onClick = { },
    )
}

private fun nameOf(need: Bios.Need) =
    when (need) {
        Bios.Need.Required -> R.string.settings_bios_required
        Bios.Need.Recommended -> R.string.settings_bios_recommended
        Bios.Need.Optional -> R.string.settings_bios_optional
    }

/** The states start one below another, and the checks are in the middle of them. */
@Composable
private fun widestState(): Dp {
    val measurer = rememberTextMeasurer()
    val style = MaterialTheme.typography.bodyMedium
    val widest = Bios.Need.entries.maxOf { measurer.measure(stringResource(nameOf(it)), style).size.width }
    // Rounding must not break the word.
    return with(LocalDensity.current) { widest.toDp() } + 1.dp
}

@Composable
private fun NeedText(need: Bios.Need) {
    Text(
        text = stringResource(nameOf(need)),
        style = MaterialTheme.typography.bodyMedium,
        maxLines = 1,
        color = if (need == Bios.Need.Required) MaterialTheme.colorScheme.error else LocalContentColor.current,
    )
}

@Composable
private fun FoundCheck(modifier: Modifier) {
    Image(
        painter = painterResource(if (LocalDarkTheme.current) R.drawable.ic_found_dark else R.drawable.ic_found_light),
        contentDescription = stringResource(R.string.settings_bios_found),
        modifier = modifier.size(22.dp),
    )
}
