package com.swordfish.lemuroid.app.mobile.feature.settings.about

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.widget.Toast
import androidx.annotation.StringRes
import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.requiredSize
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.BuildConfig
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidCardSettingsGroup
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsPage

/** NeoBandit: what the app is, links, and credits (in a dialog). The Windows and Linux app has the same. */
@Composable
fun AboutScreen(modifier: Modifier = Modifier) {
    val context = LocalContext.current
    var showCredits by remember { mutableStateOf(false) }
    LemuroidSettingsPage(modifier = modifier.fillMaxSize()) {
        AboutHeader()
        LemuroidCardSettingsGroup {
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(R.string.about_website)) },
                subtitle = { Text(text = WEBSITE_URL.removePrefix("https://")) },
                onClick = { context.openUrl(WEBSITE_URL) },
            )
            LemuroidSettingsMenuLink(
                title = { Text(text = "Wiki") },
                subtitle = { Text(text = stringResource(R.string.about_wiki_description)) },
                onClick = { context.openUrl("$WEBSITE_URL/wiki/") },
            )
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(R.string.about_source_code)) },
                subtitle = { Text(text = stringResource(R.string.about_source_code_description)) },
                onClick = { context.openUrl(REPO_URL) },
            )
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(R.string.about_report_problem)) },
                subtitle = { Text(text = stringResource(R.string.about_report_problem_description)) },
                onClick = { context.openUrl("$REPO_URL/issues") },
            )
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(R.string.about_credits)) },
                subtitle = { Text(text = stringResource(R.string.about_credits_description)) },
                onClick = { showCredits = true },
            )
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(R.string.about_licenses)) },
                subtitle = { Text(text = "GPL, LGPL, MPL, Apache, MIT, BSD, zlib") },
                onClick = { context.openUrl(LICENSES_URL) },
            )
        }
        AboutParagraph(R.string.about_disclaimer, MaterialTheme.typography.bodySmall)
    }
    if (showCredits) CreditsDialog(onDismiss = { showCredits = false })
}

@Composable
private fun AboutHeader() {
    Column(
        modifier = Modifier.fillMaxWidth().padding(top = 24.dp, bottom = 12.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        // The adaptive launcher icon's layers: only the middle two thirds of each layer show.
        Box(
            modifier = Modifier.size(ICON_SIZE).clip(RoundedCornerShape(ICON_SIZE * 0.28f)),
            contentAlignment = Alignment.Center,
        ) {
            Image(
                painter = painterResource(R.mipmap.lemuroid_launcher_background),
                contentDescription = null,
                contentScale = ContentScale.Crop,
                modifier = Modifier.requiredSize(ICON_SIZE * 1.5f),
            )
            Image(
                painter = painterResource(R.drawable.lemuroid_launcher_foreground),
                contentDescription = null,
                modifier = Modifier.requiredSize(ICON_SIZE * 1.5f),
            )
        }
        Spacer(modifier = Modifier.height(16.dp))
        Text(text = APP_NAME, style = MaterialTheme.typography.headlineSmall)
        Spacer(modifier = Modifier.height(4.dp))
        Text(
            text = stringResource(R.string.about_version, BuildConfig.VERSION_NAME),
            style = MaterialTheme.typography.bodyMedium,
            color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
        Text(
            text = stringResource(R.string.about_developer, DEVELOPER),
            style = MaterialTheme.typography.bodyMedium,
            color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
        Spacer(modifier = Modifier.height(8.dp))
        AboutParagraph(R.string.about_description, MaterialTheme.typography.bodyMedium)
        AboutParagraph(R.string.about_free, MaterialTheme.typography.bodyMedium)
    }
}

@Composable
private fun AboutParagraph(
    @StringRes text: Int,
    style: TextStyle,
) {
    Text(
        text = stringResource(text),
        style = style,
        textAlign = TextAlign.Center,
        color = MaterialTheme.colorScheme.onSurfaceVariant,
        modifier = Modifier.fillMaxWidth().padding(horizontal = 24.dp, vertical = 4.dp),
    )
}

@Composable
private fun CreditsDialog(onDismiss: () -> Unit) {
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text(text = stringResource(R.string.about_credits)) },
        text = {
            Column(modifier = Modifier.verticalScroll(rememberScrollState())) {
                CreditsParagraph(stringResource(R.string.about_credits_lemuroid))
                CreditsParagraph(stringResource(R.string.about_credits_libretro))
                CreditsParagraph(stringResource(R.string.about_credits_icons))
                CreditsParagraph(stringResource(R.string.about_credits_cheats))
                Text(
                    text = stringResource(R.string.about_cores),
                    style = MaterialTheme.typography.titleSmall,
                    modifier = Modifier.padding(top = 8.dp, bottom = 4.dp),
                )
                val nonCommercial = stringResource(R.string.about_license_noncommercial)
                CORES.forEach { (name, license) ->
                    Row(modifier = Modifier.fillMaxWidth().padding(vertical = 2.dp)) {
                        Text(text = name, style = MaterialTheme.typography.bodyMedium, modifier = Modifier.weight(1f))
                        Text(
                            text = license ?: nonCommercial,
                            style = MaterialTheme.typography.bodySmall,
                            color = MaterialTheme.colorScheme.onSurfaceVariant,
                        )
                    }
                }
            }
        },
        confirmButton = {
            TextButton(onClick = onDismiss) { Text(text = stringResource(R.string.ok)) }
        },
    )
}

@Composable
private fun CreditsParagraph(text: String) {
    Text(text = text, style = MaterialTheme.typography.bodyMedium, modifier = Modifier.padding(bottom = 8.dp))
}

private fun Context.openUrl(url: String) {
    runCatching {
        startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(url)).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
    }.onFailure {
        // No browser (some TVs): show the address instead.
        Toast.makeText(this, url, Toast.LENGTH_LONG).show()
    }
}

private const val APP_NAME = "NeoBandit"
private const val DEVELOPER = "DCXZero"
private const val REPO_URL = "https://github.com/DCXZero/NeoBandit"
private const val WEBSITE_URL = "https://dcxzero.github.io/NeoBandit"
private const val LICENSES_URL =
    "https://raw.githubusercontent.com/DCXZero/NeoBandit/master/desktop/THIRD-PARTY-LICENSES.txt"
private val ICON_SIZE = 88.dp

/** Name and license (null: free for non-commercial use only) of each core. */
private val CORES =
    listOf(
        "a5200" to "GPL-2.0",
        "Azahar" to "GPL-2.0",
        "Beetle Cygne" to "GPL-2.0",
        "Beetle NeoPop" to "GPL-2.0",
        "Beetle PCE Fast" to "GPL-2.0",
        "Beetle VB" to "GPL-2.0",
        "DOSBox Pure" to "GPL-2.0",
        "FBNeo" to null,
        "FCEUmm" to "GPL-2.0",
        "Flycast" to "GPL-2.0",
        "FreeIntv" to "GPL-3.0",
        "Gambatte" to "GPL-2.0",
        "Gearcoleco" to "GPL-3.0",
        "Genesis Plus GX" to null,
        "Handy" to "Zlib",
        "MAME 2003-Plus" to null,
        "melonDS DS" to "GPL-3.0",
        "mGBA" to "MPL-2.0",
        "Mupen64Plus-Next" to "GPL-2.0",
        "NeoCD" to "LGPL-3.0",
        "PCSX ReARMed" to "GPL-2.0",
        "PicoDrive" to null,
        "PokeMini" to "GPL-3.0",
        "PPSSPP" to "GPL-2.0",
        "ProSystem" to "GPL-2.0",
        "Snes9x" to null,
        "Stella" to "GPL-2.0",
        "vecx" to "GPL-3.0",
    )
