package com.swordfish.lemuroid.app.tv.folderpicker

import android.Manifest
import android.app.Activity
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.Environment
import android.os.storage.StorageManager
import android.os.storage.StorageVolume
import android.widget.Toast
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.annotation.StringRes
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Check
import androidx.compose.material.icons.filled.CreateNewFolder
import androidx.compose.material.icons.filled.Folder
import androidx.compose.material.icons.filled.Storage
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.core.content.ContextCompat
import androidx.tv.material3.MaterialTheme
import androidx.tv.material3.Text
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.main.CustomNameDialog
import com.swordfish.lemuroid.app.mobile.feature.main.tintedBackground
import com.swordfish.lemuroid.app.tv.compose.TVAppTheme
import com.swordfish.lemuroid.app.tv.compose.TVListRow
import com.swordfish.lemuroid.app.tv.shared.BaseTVActivity
import com.swordfish.lemuroid.lib.storage.FileFolders
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.io.File

/**
 * NeoBandit: picks a folder by browsing storage, on TVs without Android's own folder picker
 * (Android 10 or older, with the storage permission). First the storage volumes (the device's own
 * storage, USB drives...), then their folders; Back goes up a folder. Its result is as Android's (see [FileFolders]).
 */
class TVFolderPickerActivity : BaseTVActivity() {
    // Bumped when the storage permission is granted, so the lists are read again.
    private var permissionVersion by mutableIntStateOf(0)

    // Both are one question. Writing is for new folders, and for what the app keeps in the chosen one.
    private val storagePermissions =
        registerForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) { granted ->
            if (granted.values.all { it }) {
                permissionVersion++
            } else {
                toast(R.string.storage_permission_denied)
                finish()
            }
        }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val allowed =
            PERMISSIONS.all { ContextCompat.checkSelfPermission(this, it) == PackageManager.PERMISSION_GRANTED }
        if (!allowed && savedInstanceState == null) storagePermissions.launch(PERMISSIONS)
        setContent {
            TVAppTheme {
                FolderPicker(
                    start = intent.getStringExtra(EXTRA_START),
                    permissionVersion = permissionVersion,
                    onChoose = { folder ->
                        setResult(Activity.RESULT_OK, Intent().setData(FileFolders.treeUri(this, folder)))
                        finish()
                    },
                    onCancel = { finish() },
                )
            }
        }
    }

    companion object {
        private const val EXTRA_START = "EXTRA_START"
        private val PERMISSIONS =
            arrayOf(Manifest.permission.READ_EXTERNAL_STORAGE, Manifest.permission.WRITE_EXTERNAL_STORAGE)

        /** [start]: where to open it, as for Android's picker ("primary:RetroArch" in the device's storage). */
        fun intent(
            context: Context,
            start: Uri?,
        ): Intent {
            val place = start?.lastPathSegment?.takeIf { it.startsWith(PRIMARY) }?.removePrefix(PRIMARY)
            return Intent(context, TVFolderPickerActivity::class.java).putExtra(EXTRA_START, place)
        }

        private const val PRIMARY = "primary:"
    }
}

/** The folders from the device's storage down to [place] in it, as far as they exist. */
private fun pathTo(place: String): List<String> {
    val root = Environment.getExternalStorageDirectory()
    val folders = place.split('/').filter { it.isNotEmpty() }.runningFold(root) { folder, name -> File(folder, name) }
    return folders.takeWhile { it == root || it.isDirectory }.map { it.absolutePath }
}

private class PickerEntry(
    val name: String,
    val file: File,
)

@Composable
private fun FolderPicker(
    start: String?,
    permissionVersion: Int,
    onChoose: (File) -> Unit,
    onCancel: () -> Unit,
) {
    val context = LocalContext.current
    // The folders opened, from the storage volume down; empty while choosing the storage.
    var path by rememberSaveable { mutableStateOf(start?.let { pathTo(it) }.orEmpty()) }
    val current = path.lastOrNull()?.let { File(it) }

    BackHandler {
        if (path.isEmpty()) onCancel() else path = path.dropLast(1)
    }

    // Read from storage in the background (a USB drive's folder can hold thousands of files); null
    // while being read.
    val loaded by produceState<List<PickerEntry>?>(null, current, permissionVersion) {
        value = null
        value =
            withContext(Dispatchers.IO) {
                if (current == null) {
                    storageVolumes(context)
                } else {
                    current
                        .listFiles()
                        .orEmpty()
                        .filter { it.isDirectory && !it.isHidden }
                        .sortedBy { it.name.lowercase() }
                        .map { PickerEntry(it.name, it) }
                }
            }
    }
    val entries = loaded.orEmpty()

    var naming by remember { mutableStateOf(false) }
    val scope = rememberCoroutineScope()
    if (naming && current != null) {
        CustomNameDialog(
            initialName = NEW_FOLDER_NAME,
            title = stringResource(R.string.folder_picker_new_folder),
            onDismiss = { naming = false },
            onConfirm = { name ->
                naming = false
                scope.launch {
                    val folder = withContext(Dispatchers.IO) { createFolder(current, name) }
                    if (folder != null) {
                        path = path + folder.absolutePath
                    } else {
                        context.toast(R.string.folder_picker_new_folder_failed)
                    }
                }
            },
        )
    }

    val firstRow = remember(current) { FocusRequester() }
    LaunchedEffect(current, loaded != null) {
        delay(FOCUS_DELAY_MS)
        runCatching { firstRow.requestFocus() }
    }

    Row(modifier = Modifier.fillMaxSize().tintedBackground()) {
        Column(
            modifier = Modifier.weight(0.4f).fillMaxHeight().padding(start = 48.dp, top = 48.dp, end = 24.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp),
        ) {
            Text(
                text = current?.name ?: stringResource(R.string.tv_folder_storage_title),
                style = MaterialTheme.typography.headlineSmall,
                maxLines = 2,
                overflow = TextOverflow.Ellipsis,
            )
            if (current != null) {
                Text(
                    text = current.absolutePath,
                    style = MaterialTheme.typography.bodyMedium,
                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
            }
            Text(
                text = stringResource(R.string.main_folder_lost_action),
                style = MaterialTheme.typography.bodyLarge,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
        }
        LazyColumn(
            modifier = Modifier.weight(0.6f).fillMaxHeight(),
            contentPadding = PaddingValues(start = 24.dp, end = 48.dp, top = 40.dp, bottom = 40.dp),
            verticalArrangement = Arrangement.spacedBy(2.dp),
        ) {
            if (current != null) {
                item(key = "choose") {
                    TVListRow(
                        headline = stringResource(R.string.tv_folder_picker_action_choose),
                        icon = Icons.Default.Check,
                        onClick = { onChoose(current) },
                        modifier = Modifier.focusRequester(firstRow),
                    )
                }
                item(key = "new") {
                    TVListRow(
                        headline = stringResource(R.string.folder_picker_new_folder),
                        icon = Icons.Default.CreateNewFolder,
                        onClick = { naming = true },
                    )
                }
            }
            items(entries, key = { it.file.absolutePath }) { entry ->
                TVListRow(
                    headline = entry.name,
                    supporting = if (current == null) entry.file.absolutePath else null,
                    icon = if (current == null) Icons.Default.Storage else Icons.Default.Folder,
                    onClick = { path = path + entry.file.absolutePath },
                    modifier =
                        if (current == null &&
                            entry === entries.first()
                        ) {
                            Modifier.focusRequester(firstRow)
                        } else {
                            Modifier
                        },
                )
            }
        }
    }
}

private fun Context.toast(
    @StringRes text: Int,
) = Toast.makeText(this, text, Toast.LENGTH_LONG).show()

/** The folder, also if it was already there; null if it can't be: a name Android refuses, or a drive it only reads. */
private fun createFolder(
    parent: File,
    name: String,
): File? {
    if ('/' in name || name == "." || name == "..") return null
    return File(parent, name).takeIf { it.isDirectory || it.mkdir() }
}

/** The device's own storage first, then USB drives and cards, with the names Android gives them. */
private fun storageVolumes(context: Context): List<PickerEntry> {
    val appRoots = runCatching { appStorageRoots(context) }.getOrNull().orEmpty()
    val roots =
        (appRoots.ifEmpty { listOf(Environment.getExternalStorageDirectory()) } + removableRoots())
            .distinctBy { it.absolutePath }
    val names = runCatching { volumeNames(context) }.getOrNull().orEmpty()
    return roots.mapIndexed { index, file ->
        val name =
            if (index == 0) {
                context.getString(R.string.tv_folder_storage_primary)
            } else {
                names[file.absolutePath] ?: context.getString(R.string.tv_folder_storage_secondary, index.toString())
            }
        PickerEntry(name, file)
    }
}

private fun appStorageRoots(context: Context): List<File> =
    context
        .getExternalFilesDirs(null)
        .filterNotNull()
        .map { it.absolutePath }
        .filter { it.contains("/Android/data/") }
        .map { File(it.substring(0, it.indexOf("/Android/data/"))) }
        .filter { it.exists() }

/** USB drives, which Android doesn't count as app storage: every readable volume under /storage. */
private fun removableRoots(): List<File> =
    runCatching {
        File("/storage")
            .listFiles()
            .orEmpty()
            .filter { it.name != "emulated" && it.name != "self" && it.isDirectory && it.canRead() }
            .sortedBy { it.name }
    }.getOrDefault(emptyList())

/** The names Android gives the storage volumes (e.g. the USB drive's label), by path. */
private fun volumeNames(context: Context): Map<String, String> {
    val storageManager = context.getSystemService(StorageManager::class.java) ?: return emptyMap()
    return storageManager.storageVolumes
        .mapNotNull { volume ->
            val path = volumePath(volume) ?: return@mapNotNull null
            path to volume.getDescription(context)
        }.toMap()
}

private fun volumePath(volume: StorageVolume): String? =
    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
        volume.directory?.absolutePath
    } else {
        runCatching { (volume.javaClass.getMethod("getPathFile").invoke(volume) as File).absolutePath }.getOrNull()
    }

private const val FOCUS_DELAY_MS = 50L
private const val NEW_FOLDER_NAME = "ROMS"
