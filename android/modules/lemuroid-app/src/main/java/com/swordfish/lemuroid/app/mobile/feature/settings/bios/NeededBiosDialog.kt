package com.swordfish.lemuroid.app.mobile.feature.settings.bios

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.res.pluralStringResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.lib.bios.NeededBios

/** NeoBandit: the BIOS files that games in the library need and aren't there, as on the desktop. */
@Composable
fun NeededBiosDialog(
    needed: List<NeededBios>,
    onDismiss: () -> Unit,
) {
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text(text = stringResource(R.string.bios_check_title)) },
        text = {
            Column(
                modifier = Modifier.verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(16.dp),
            ) {
                if (needed.isEmpty()) Text(text = stringResource(R.string.bios_check_fine))
                val (required, recommended) = needed.partition { it.required }
                Files(R.string.settings_bios_required, required, MaterialTheme.colorScheme.error)
                Files(R.string.settings_bios_recommended, recommended, MaterialTheme.colorScheme.onSurface)
                Places(needed)
            }
        },
        confirmButton = {
            TextButton(onClick = onDismiss) { Text(text = stringResource(R.string.close)) }
        },
    )
}

@Composable
private fun Files(
    title: Int,
    files: List<NeededBios>,
    color: Color,
) {
    if (files.isEmpty()) return
    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
        Text(text = stringResource(title), style = MaterialTheme.typography.titleSmall, color = color)
        for (file in files) {
            val system = stringResource(file.system.titleResId)
            val games = pluralStringResource(R.plurals.tv_games_count, file.games, file.games)
            Column {
                Text(
                    text = file.file,
                    style = MaterialTheme.typography.bodyMedium,
                    color = MaterialTheme.colorScheme.onSurface,
                )
                Text(text = "$system · $games", style = MaterialTheme.typography.bodySmall)
            }
        }
    }
}

@Composable
private fun Places(needed: List<NeededBios>) {
    val places =
        listOfNotNull(
            R.string.bios_check_place.takeIf { needed.any { !it.besideGames } },
            R.string.bios_check_mame.takeIf { needed.any { it.besideGames } },
        )
    if (places.isEmpty()) return
    Text(text = places.map { stringResource(it) }.joinToString(" "), style = MaterialTheme.typography.bodySmall)
}
