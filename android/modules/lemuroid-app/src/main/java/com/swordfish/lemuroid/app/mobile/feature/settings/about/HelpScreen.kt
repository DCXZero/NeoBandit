package com.swordfish.lemuroid.app.mobile.feature.settings.about

import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.os.Build
import androidx.annotation.StringRes
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.BugReport
import androidx.compose.material.icons.filled.ContentCopy
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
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
        R.string.about_report_problem,
        R.string.about_report_problem_description,
        Icons.Filled.BugReport,
        { it.openUrl("https://github.com/DCXZero/NeoBandit/issues") },
    ),
    COPY_VERSION(
        R.string.about_copy_version,
        R.string.about_copy_version_description,
        Icons.Filled.ContentCopy,
        { context ->
            val report = VersionReport.create(context)
            context
                .getSystemService(ClipboardManager::class.java)
                .setPrimaryClip(ClipData.newPlainText("NeoBandit", report))
            // From Android 13 on, phones say it themselves.
            if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU || TVHelper.isTV(context)) {
                AppNotices.show(context, R.string.about_copied)
            }
        },
    ),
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
            listOf(
                MainRoute.SETTINGS_LOG to R.string.about_log_description,
                MainRoute.SETTINGS_SYSTEMS to R.string.about_systems_description,
            ).forEach { (route, description) ->
                LemuroidSettingsMenuLink(
                    title = { Text(text = stringResource(route.titleId)) },
                    subtitle = { Text(text = stringResource(description)) },
                    onClick = { onOpen(route) },
                )
            }
        }
    }
}
