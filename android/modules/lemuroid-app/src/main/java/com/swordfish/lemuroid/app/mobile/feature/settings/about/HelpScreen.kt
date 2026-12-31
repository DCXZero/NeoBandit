package com.swordfish.lemuroid.app.mobile.feature.settings.about

import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.os.Build
import androidx.annotation.StringRes
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.MenuBook
import androidx.compose.material.icons.filled.BugReport
import androidx.compose.material.icons.filled.Code
import androidx.compose.material.icons.filled.ContentCopy
import androidx.compose.material.icons.filled.Description
import androidx.compose.material.icons.filled.Gavel
import androidx.compose.material.icons.filled.Info
import androidx.compose.material.icons.filled.VideogameAsset
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import com.swordfish.lemuroid.BuildConfig
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.main.MainRoute
import com.swordfish.lemuroid.app.shared.notices.AppNotices
import com.swordfish.lemuroid.app.tv.shared.TVHelper
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidCardSettingsGroup
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsPage
import kotlinx.coroutines.launch

/** NeoBandit: what the Help rows do by themselves, on phones and on TVs. */
enum class HelpAction(
    @param:StringRes val title: Int,
    @param:StringRes val description: Int,
    val icon: ImageVector,
    val does: suspend (Context) -> Unit,
) {
    REPORT(
        R.string.about_report_bug,
        R.string.about_report_bug_description,
        Icons.Filled.BugReport,
        { it.openUrl("https://github.com/DCXZero/NeoBandit/issues") },
    ),
    WIKI(
        R.string.about_wiki,
        R.string.about_wiki_description,
        Icons.AutoMirrored.Filled.MenuBook,
        { it.openUrl("https://dcxzero.github.io/NeoBandit/wiki/") },
    ),
    GITHUB(
        R.string.about_github,
        R.string.about_github_description,
        Icons.Filled.Code,
        { it.openUrl("https://github.com/DCXZero/NeoBandit") },
    ),
    COPY_VERSION(
        R.string.about_copy_version,
        R.string.about_copy_version_description,
        Icons.Filled.ContentCopy,
        { context ->
            context.copy(VersionReport.create(context))
        },
    ),
}

/** NeoBandit: and its rows that open a page. */
enum class HelpPage(
    val route: MainRoute,
    val icon: ImageVector,
    val description: @Composable () -> String,
) {
    LOG(MainRoute.SETTINGS_LOG, Icons.Filled.Description, { stringResource(R.string.about_log_description) }),
    SYSTEMS(
        MainRoute.SETTINGS_SYSTEMS,
        Icons.Filled.VideogameAsset,
        { stringResource(R.string.about_systems_description) },
    ),
    LICENSES(MainRoute.SETTINGS_LICENSES, Icons.Filled.Gavel, { "GPL, LGPL, MPL, Apache, MIT, BSD, zlib" }),
    ABOUT(
        MainRoute.SETTINGS_ABOUT,
        Icons.Filled.Info,
        { stringResource(R.string.about_version, BuildConfig.VERSION_NAME) },
    ),
}

internal fun Context.copy(text: String) {
    getSystemService(ClipboardManager::class.java).setPrimaryClip(ClipData.newPlainText("NeoBandit", text))
    // From Android 13 on, phones say it themselves.
    if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU || TVHelper.isTV(this)) {
        AppNotices.show(this, R.string.about_copied)
    }
}

@Composable
fun HelpScreen(
    modifier: Modifier = Modifier,
    onOpen: (MainRoute) -> Unit,
) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    LemuroidSettingsPage(modifier = modifier) {
        LemuroidCardSettingsGroup {
            HelpAction.entries.forEach { action ->
                LemuroidSettingsMenuLink(
                    title = { Text(text = stringResource(action.title)) },
                    subtitle = { Text(text = stringResource(action.description)) },
                    onClick = { scope.launch { action.does(context) } },
                )
            }
            HelpPage.entries.forEach { page ->
                LemuroidSettingsMenuLink(
                    title = { Text(text = stringResource(page.route.titleId)) },
                    subtitle = { Text(text = page.description()) },
                    onClick = { onOpen(page.route) },
                )
            }
        }
    }
}
