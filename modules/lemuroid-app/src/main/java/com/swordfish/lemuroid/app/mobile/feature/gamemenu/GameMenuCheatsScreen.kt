package com.swordfish.lemuroid.app.mobile.feature.gamemenu

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.widget.Toast
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.ScrollState
import androidx.compose.foundation.background
import androidx.compose.foundation.combinedClickable
import androidx.compose.foundation.gestures.detectVerticalDragGestures
import androidx.compose.foundation.gestures.scrollBy
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.IntrinsicSize
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyListState
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.OpenInNew
import androidx.compose.material.icons.filled.Checklist
import androidx.compose.material.icons.filled.Close
import androidx.compose.material.icons.filled.Delete
import androidx.compose.material.icons.filled.Edit
import androidx.compose.material.icons.filled.SelectAll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Checkbox
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.derivedStateOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.graphics.vector.addPathNodes
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.platform.LocalResources
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.WarningBox
import com.swordfish.lemuroid.app.shared.cheats.Cheat
import com.swordfish.lemuroid.app.shared.cheats.CheatFileImport
import com.swordfish.lemuroid.app.shared.cheats.CheatSession
import com.swordfish.lemuroid.app.shared.cheats.CheatStore
import com.swordfish.lemuroid.app.shared.cheats.GameCrc
import com.swordfish.lemuroid.app.shared.settings.launchPicker
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.SystemID
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.nativelib.NativeCheats
import com.swordfish.lemuroid.lib.storage.LowStorage
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.NonCancellable
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import kotlin.math.roundToInt

/**
 * Lemuroid-S: the in-game Cheats page. A warning, then one switch per cheat (a cheat with several code
 * lines is one switch), in two sections: the user's own (added or imported) and RetroArch's database.
 * Touch and hold pins a cheat to the top of its section, edits, selects (to pin or delete several) or
 * deletes it; "Restore RetroArch cheats"
 * downloads the database's again. The game's cheats come from its file in Lemuroid-S/cheats,
 * downloaded from libretro's database the first time. Switching a cheat applies it when the menu
 * closes; it stays on until the game is closed.
 */
@Composable
fun GameMenuCheatsScreen(
    game: Game,
    onCheatsChanged: () -> Unit,
) {
    val context = LocalContext.current
    val resources = LocalResources.current
    val scope = rememberCoroutineScope()
    val store = remember { CheatStore(context.applicationContext) }

    var cheats by remember { mutableStateOf<List<Cheat>?>(null) }
    var failed by remember { mutableStateOf(false) }
    var unreadable by remember { mutableStateOf(false) }
    var noStorage by remember { mutableStateOf(false) }
    var attempt by remember { mutableIntStateOf(0) }
    var showAdd by remember { mutableStateOf(false) }
    var enabledKeys by remember { mutableStateOf(CheatSession.enabledKeys()) }
    var toDelete by remember { mutableStateOf<List<Cheat>?>(null) }
    var selection by remember { mutableStateOf<Set<Pair<String, Boolean>>?>(null) }
    var toEdit by remember { mutableStateOf<Cheat?>(null) }
    var restoring by remember { mutableStateOf(false) }
    var hasDatabase by remember { mutableStateOf(false) }

    LaunchedEffect(game.id) {
        hasDatabase = withContext(Dispatchers.IO) { runCatching { store.hasDatabaseCheats(game) }.getOrDefault(false) }
    }

    LaunchedEffect(attempt) {
        failed = false
        unreadable = false
        cheats = null
        val known = CheatSession.cheats(game.id)
        val result =
            if (known.isNotEmpty()) {
                CheatStore.Result.Found(known)
            } else {
                withContext(Dispatchers.IO) {
                    store.load(game)
                }
            }
        when (result) {
            is CheatStore.Result.Found -> {
                CheatSession.setCheats(game.id, result.cheats)
                cheats = result.cheats
            }

            CheatStore.Result.DownloadFailed -> {
                noStorage = withContext(Dispatchers.IO) { LowStorage.isLow(context) }
                failed = true
                cheats = emptyList()
            }

            // Lemuroid-S: the file may be there: adding, importing or restoring would replace it.
            CheatStore.Result.Unreadable -> {
                noStorage = false
                unreadable = true
                failed = true
                cheats = emptyList()
            }
        }
    }

    fun update(list: List<Cheat>) {
        CheatSession.setCheats(game.id, list)
        cheats = list
        enabledKeys = CheatSession.enabledKeys()
        onCheatsChanged()
    }

    // Lemuroid-S: changes to the list run one at a time, each on the list the one before left, so
    // quick changes (pin, then delete) don't undo each other.
    val storeLock = remember { Mutex() }

    suspend fun <T> withCheats(block: suspend (List<Cheat>) -> T): T =
        storeLock.withLock { block(cheats ?: emptyList()) }

    // Once written, the game's cheats list is updated even if the page closes meanwhile.
    suspend fun changeCheats(op: (List<Cheat>) -> List<Cheat>) =
        withCheats { current ->
            withContext(NonCancellable) { update(withContext(Dispatchers.IO) { op(current) }) }
        }

    val systemName =
        remember(game.systemId) { runCatching { GameSystem.findById(game.systemId).titleResId }.getOrNull() }
            ?.let { stringResource(it) }
            ?: game.systemId

    // Lemuroid-S: Import reads RetroArch (.cht), mGBA (.cheats) and GameHacking.org (.xml) files, keeping
    // only valid codes; Export writes a .cht file.
    val importLauncher =
        rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
            if (uri == null) return@rememberLauncherForActivityResult
            scope.launch {
                withCheats { current ->
                    val outcome =
                        withContext(Dispatchers.IO) {
                            runCatching {
                                // Reading stops once past the limit (readNBytes needs Android 13).
                                val bytes =
                                    context.contentResolver.openInputStream(uri)?.use { input ->
                                        val buffer = java.io.ByteArrayOutputStream()
                                        val chunk = ByteArray(64 * 1024)
                                        while (buffer.size() <= CheatFileImport.MAX_FILE_BYTES) {
                                            val read = input.read(chunk)
                                            if (read < 0) break
                                            buffer.write(chunk, 0, read)
                                        }
                                        buffer.toByteArray()
                                    } ?: ByteArray(0)
                                if (bytes.size > CheatFileImport.MAX_FILE_BYTES) {
                                    null
                                } else {
                                    val parsed = CheatFileImport.parse(bytes.toString(Charsets.UTF_8))
                                    if (parsed.cheats.isEmpty()) {
                                        null
                                    } else {
                                        store.importCheats(game, parsed.cheats, current) to parsed.skipped
                                    }
                                }
                            }.getOrNull()
                        }
                    if (outcome == null) {
                        Toast.makeText(context, R.string.cheats_import_invalid, Toast.LENGTH_LONG).show()
                        return@withCheats
                    }
                    val (result, skipped) = outcome
                    if (result.second == 0) {
                        Toast.makeText(context, R.string.cheats_import_none, Toast.LENGTH_LONG).show()
                        return@withCheats
                    }
                    update(result.first)
                    val message =
                        if (skipped > 0) {
                            resources.getString(R.string.cheats_imported_skipped, result.second, skipped)
                        } else {
                            resources.getString(R.string.cheats_imported, result.second)
                        }
                    Toast.makeText(context, message, if (skipped > 0) Toast.LENGTH_LONG else Toast.LENGTH_SHORT).show()
                }
            }
        }
    val exportLauncher =
        rememberLauncherForActivityResult(ActivityResultContracts.CreateDocument("application/octet-stream")) { uri ->
            if (uri == null) return@rememberLauncherForActivityResult
            val current = cheats ?: emptyList()
            scope.launch {
                val done =
                    withContext(Dispatchers.IO) {
                        runCatching {
                            context.contentResolver
                                .openOutputStream(
                                    uri,
                                    "wt",
                                )?.use { it.write(store.export(current)) } !=
                                null
                        }.getOrDefault(false)
                    }
                Toast
                    .makeText(
                        context,
                        if (done) R.string.cheats_exported else R.string.cheats_export_failed,
                        Toast.LENGTH_SHORT,
                    ).show()
            }
        }

    // Lemuroid-S: select mode (from a cheat's touch and hold menu): rows show checkboxes, and a bar at
    // the top acts on the selected cheats. Back leaves it.
    BackHandler(enabled = selection != null) { selection = null }
    val loadedCheats = cheats ?: emptyList()
    val selectedCheats =
        remember(cheats, selection) { selection?.let { ids -> loadedCheats.filter { it.id in ids } } ?: emptyList() }

    Column(modifier = Modifier.fillMaxSize()) {
        if (selection != null) {
            SelectionBar(
                count = selectedCheats.size,
                allPinned = selectedCheats.isNotEmpty() && selectedCheats.all { it.pinned },
                onClose = { selection = null },
                onSelectAll = { selection = loadedCheats.map { it.id }.toSet() },
                onPin = { pinned ->
                    val chosen = selectedCheats
                    selection = null
                    scope.launch { changeCheats { store.setPinned(game, chosen, pinned, it) } }
                },
                onDelete = { if (selectedCheats.isNotEmpty()) toDelete = selectedCheats },
            )
        }
        Box(modifier = Modifier.fillMaxWidth().weight(1f)) {
            // Lemuroid-S: a lazy list, so only the rows on screen are drawn: games with thousands of
            // cheats (PlayStation) scrolled choppily when every row was built.
            val listState = rememberLazyListState()
            val loaded = cheats
            val sections =
                remember(loaded) {
                    // The user's own (added or imported) cheats, then RetroArch's database ones; pinned
                    // cheats first in each.
                    listOf(
                        R.string.cheats_section_yours to loaded.orEmpty().filter { it.custom },
                        R.string.cheats_section_database to loaded.orEmpty().filter { !it.custom },
                    ).map { (title, list) ->
                        // Each row's list key, made once (index too: two cheats can share a name and code).
                        title to
                            list.sortedByDescending { it.pinned }.mapIndexed { index, cheat ->
                                "$title-$index-${cheat.key}" to
                                    cheat
                            }
                    }
                }
            LazyColumn(
                modifier = Modifier.fillMaxWidth(),
                state = listState,
            ) {
                item(key = "warning") { CheatsWarning(game.systemId) }

                when {
                    loaded == null -> {
                        item(key = "state") {
                            Box(
                                modifier = Modifier.fillMaxWidth().heightIn(min = 96.dp),
                                contentAlignment = Alignment.Center,
                            ) {
                                Row(
                                    verticalAlignment = Alignment.CenterVertically,
                                    horizontalArrangement = Arrangement.spacedBy(12.dp),
                                ) {
                                    CircularProgressIndicator(modifier = Modifier.size(24.dp), strokeWidth = 2.dp)
                                    Text(
                                        stringResource(R.string.cheats_loading),
                                        style = MaterialTheme.typography.bodyMedium,
                                    )
                                }
                            }
                        }
                    }

                    failed -> {
                        item(key = "state") {
                            Column {
                                Message(
                                    stringResource(
                                        when {
                                            unreadable -> R.string.cheats_read_failed
                                            noStorage -> R.string.storage_full_cheats
                                            else -> R.string.cheats_download_failed
                                        },
                                    ),
                                )
                                TextButton(modifier = Modifier.padding(horizontal = 8.dp), onClick = { attempt++ }) {
                                    Text(stringResource(R.string.cheats_retry))
                                }
                            }
                        }
                    }

                    loaded.isEmpty() -> {
                        item(key = "state") { Message(stringResource(R.string.cheats_none)) }
                    }

                    else -> {
                        sections.forEach { (title, list) ->
                            if (list.isEmpty()) return@forEach
                            item(key = "header$title") { SectionHeader(stringResource(title)) }
                            items(list, key = { it.first }, contentType = { "cheat" }) { (_, cheat) ->
                                val selected = selection?.let { cheat.id in it }
                                CheatRow(
                                    cheat = cheat,
                                    enabled = cheat.key in enabledKeys,
                                    selected = selected,
                                    onToggle = { on ->
                                        CheatSession.setEnabled(cheat, on)
                                        enabledKeys = CheatSession.enabledKeys()
                                        onCheatsChanged()
                                    },
                                    onSelect = { on ->
                                        val updated =
                                            (selection ?: emptySet()).let {
                                                if (on) {
                                                    it + cheat.id
                                                } else {
                                                    it -
                                                        cheat.id
                                                }
                                            }
                                        // Unselecting the last one leaves select mode.
                                        selection = updated.ifEmpty { null }
                                    },
                                    onPin = { pinned ->
                                        scope.launch {
                                            changeCheats {
                                                store.setPinned(
                                                    game,
                                                    listOf(cheat),
                                                    pinned,
                                                    it,
                                                )
                                            }
                                        }
                                    },
                                    onEdit = { toEdit = cheat },
                                    onDelete = { toDelete = listOf(cheat) },
                                    onStartSelection = { selection = setOf(cheat.id) },
                                )
                            }
                        }
                    }
                }

                item(key = "footer") {
                    Column {
                        HorizontalDivider(modifier = Modifier.padding(vertical = 4.dp))
                        // Lemuroid-S: two rows of buttons: files, then adding and restoring cheats.
                        Column(
                            modifier = Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 8.dp),
                            verticalArrangement = Arrangement.spacedBy(8.dp),
                        ) {
                            ButtonRow {
                                GridButton(
                                    text = stringResource(R.string.cheats_import),
                                    enabled = cheats != null && !unreadable,
                                    onClick = { importLauncher.launchPicker(context, arrayOf("*/*")) },
                                )
                                GridButton(
                                    text = stringResource(R.string.cheats_export),
                                    enabled = !cheats.isNullOrEmpty(),
                                    onClick = { exportLauncher.launchPicker(context, store.exportFileName(game)) },
                                )
                            }
                            ButtonRow {
                                GridButton(
                                    text = stringResource(R.string.cheats_add),
                                    enabled = cheats != null && !unreadable,
                                    onClick = { showAdd = true },
                                )
                                GridButton(
                                    text = stringResource(R.string.cheats_restore),
                                    enabled = cheats != null && !unreadable && hasDatabase && !restoring,
                                    onClick = {
                                        restoring = true
                                        scope.launch {
                                            withCheats { current ->
                                                val result =
                                                    withContext(Dispatchers.IO) { store.restoreDatabase(game, current) }
                                                restoring = false
                                                when {
                                                    result == null -> {
                                                        val full =
                                                            withContext(Dispatchers.IO) { LowStorage.isLow(context) }
                                                        Toast
                                                            .makeText(
                                                                context,
                                                                if (full) {
                                                                    R.string.storage_full_cheats
                                                                } else {
                                                                    R.string.cheats_download_failed
                                                                },
                                                                Toast.LENGTH_LONG,
                                                            ).show()
                                                    }

                                                    result.second == 0 -> {
                                                        Toast
                                                            .makeText(
                                                                context,
                                                                R.string.cheats_restore_none,
                                                                Toast.LENGTH_SHORT,
                                                            ).show()
                                                    }

                                                    else -> {
                                                        update(result.first)
                                                        Toast
                                                            .makeText(
                                                                context,
                                                                resources.getString(
                                                                    R.string.cheats_restored,
                                                                    result.second,
                                                                ),
                                                                Toast.LENGTH_SHORT,
                                                            ).show()
                                                    }
                                                }
                                            }
                                        }
                                    },
                                )
                            }
                        }
                        // Lemuroid-S: more cheats on GameHacking.org: the game's page there, found by the ROM's CRC32
                        // (or with a search for discs), where its cheats can be downloaded and imported.
                        TextButton(
                            modifier = Modifier.padding(horizontal = 8.dp),
                            onClick = {
                                scope.launch {
                                    val crc =
                                        withContext(Dispatchers.IO) { GameCrc.of(context.applicationContext, game) }
                                    openGameHacking(context, game, systemName, crc)
                                }
                            },
                        ) {
                            Icon(
                                Icons.AutoMirrored.Filled.OpenInNew,
                                contentDescription = null,
                                modifier = Modifier.size(18.dp),
                            )
                            Spacer(Modifier.size(8.dp))
                            Text(stringResource(R.string.cheats_find_online))
                        }
                        Text(
                            modifier = Modifier.padding(horizontal = 16.dp, vertical = 8.dp),
                            text = stringResource(R.string.cheats_credit),
                            style = MaterialTheme.typography.bodySmall,
                            color = MaterialTheme.colorScheme.onSurfaceVariant,
                        )
                    }
                }
            }
            VerticalScrollbar(listState)
        }
    }

    toDelete?.let { chosen ->
        val single = chosen.singleOrNull()
        AlertDialog(
            onDismissRequest = { toDelete = null },
            // Database cheats come back with "Restore RetroArch cheats"; the user's own don't.
            text = {
                Text(
                    when {
                        single == null -> stringResource(R.string.cheats_delete_confirm_many, chosen.size)
                        single.custom -> stringResource(R.string.cheats_delete_confirm, single.description)
                        else -> stringResource(R.string.cheats_delete_confirm_database, single.description)
                    },
                )
            },
            confirmButton = {
                TextButton(
                    onClick = {
                        toDelete = null
                        selection = null
                        scope.launch { changeCheats { store.remove(game, chosen, it) } }
                    },
                ) { Text(stringResource(R.string.cheats_delete)) }
            },
            dismissButton = {
                TextButton(onClick = { toDelete = null }) { Text(stringResource(R.string.cancel)) }
            },
        )
    }

    toEdit?.let { cheat ->
        CheatDialog(
            title = stringResource(R.string.cheats_edit_title),
            initial = cheat,
            onDismiss = { toEdit = null },
            onAdd = { edited ->
                toEdit = null
                scope.launch {
                    // A cheat that was on stays on with its new code.
                    val wasOn = CheatSession.isEnabled(cheat)
                    changeCheats {
                        store.edit(game, cheat, edited, it).also { if (wasOn) CheatSession.setEnabled(edited, true) }
                    }
                }
            },
        )
    }

    if (showAdd) {
        CheatDialog(
            title = stringResource(R.string.cheats_add),
            initial = null,
            onDismiss = { showAdd = false },
            onAdd = { cheat ->
                showAdd = false
                scope.launch { changeCheats { store.addCustom(game, cheat, it) } }
            },
        )
    }
}

@Composable
private fun CheatsWarning(systemId: String) {
    Column {
        WarningBox(text = stringResource(R.string.cheats_warning), modifier = Modifier.padding(16.dp))
        // Lemuroid-S: limits of the core itself (melonDS can't remove cheats; mGBA reads every cheat
        // that is on as one set, of a single code type).
        val coreLimit =
            when (systemId) {
                SystemID.NDS.dbname -> R.string.cheats_warning_nds
                SystemID.GBA.dbname -> R.string.cheats_warning_gba
                else -> null
            }
        if (coreLimit != null) {
            WarningBox(
                text = stringResource(coreLimit),
                modifier = Modifier.padding(start = 16.dp, end = 16.dp, bottom = 16.dp),
            )
        }
    }
}

@Composable
private fun Message(text: String) {
    Text(
        modifier = Modifier.padding(horizontal = 16.dp, vertical = 12.dp),
        text = text,
        style = MaterialTheme.typography.bodyMedium,
        color = MaterialTheme.colorScheme.onSurfaceVariant,
    )
}

/** What identifies a cheat in the list: the same code can be both the user's and the database's. */
private val Cheat.id: Pair<String, Boolean> get() = key to custom

@Composable
private fun SectionHeader(text: String) {
    Text(
        modifier = Modifier.padding(start = 16.dp, end = 16.dp, top = 12.dp, bottom = 4.dp),
        text = text,
        style = MaterialTheme.typography.titleSmall,
        color = MaterialTheme.colorScheme.primary,
    )
}

/**
 * Tap switches the cheat; touch and hold opens Pin, Select, Edit and Delete. In select mode ([selected]
 * not null), tap selects or unselects it.
 */
@OptIn(ExperimentalFoundationApi::class)
@Composable
private fun CheatRow(
    cheat: Cheat,
    enabled: Boolean,
    selected: Boolean?,
    onToggle: (Boolean) -> Unit,
    onSelect: (Boolean) -> Unit,
    onPin: (Boolean) -> Unit,
    onEdit: () -> Unit,
    onDelete: () -> Unit,
    onStartSelection: () -> Unit,
) {
    var menuOpen by remember { mutableStateOf(false) }
    val haptics = LocalHapticFeedback.current
    Box {
        Row(
            modifier =
                Modifier
                    .fillMaxWidth()
                    .heightIn(min = 56.dp)
                    .combinedClickable(
                        role = if (selected != null) Role.Checkbox else Role.Switch,
                        onClick = { if (selected != null) onSelect(!selected) else onToggle(!enabled) },
                        onLongClick = {
                            haptics.performHapticFeedback(HapticFeedbackType.LongPress)
                            if (selected != null) onSelect(!selected) else menuOpen = true
                        },
                    ).padding(start = 16.dp, end = 16.dp, top = 6.dp, bottom = 6.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            if (selected != null) {
                Checkbox(checked = selected, onCheckedChange = null, modifier = Modifier.padding(end = 12.dp))
            }
            if (cheat.pinned) {
                Icon(
                    imageVector = PushPinIcon,
                    contentDescription = null,
                    modifier = Modifier.padding(end = 12.dp).size(18.dp),
                    tint = MaterialTheme.colorScheme.primary,
                )
            }
            Column(modifier = Modifier.weight(1f)) {
                Text(
                    text = cheat.description,
                    style = MaterialTheme.typography.bodyLarge,
                    maxLines = 2,
                    overflow = TextOverflow.Ellipsis,
                )
                val lines = Cheat.codeLines(cheat.code).size
                if (lines > 1) {
                    Text(
                        text = stringResource(R.string.cheats_code_lines, lines),
                        style = MaterialTheme.typography.bodySmall,
                        color = MaterialTheme.colorScheme.onSurfaceVariant,
                    )
                }
            }
            Switch(checked = enabled, onCheckedChange = null, modifier = Modifier.padding(start = 8.dp))
        }
        // Only composed while open: an idle menu in each of thousands of rows slows scrolling.
        if (menuOpen) {
            DropdownMenu(expanded = true, onDismissRequest = { menuOpen = false }) {
                DropdownMenuItem(
                    text = { Text(stringResource(if (cheat.pinned) R.string.cheats_unpin else R.string.cheats_pin)) },
                    leadingIcon = { Icon(PushPinIcon, contentDescription = null) },
                    onClick = {
                        menuOpen = false
                        onPin(!cheat.pinned)
                    },
                )
                DropdownMenuItem(
                    text = { Text(stringResource(R.string.cheats_select)) },
                    leadingIcon = { Icon(Icons.Filled.Checklist, contentDescription = null) },
                    onClick = {
                        menuOpen = false
                        onStartSelection()
                    },
                )
                DropdownMenuItem(
                    text = { Text(stringResource(R.string.cheats_edit)) },
                    leadingIcon = { Icon(Icons.Filled.Edit, contentDescription = null) },
                    onClick = {
                        menuOpen = false
                        onEdit()
                    },
                )
                DropdownMenuItem(
                    text = { Text(stringResource(R.string.cheats_delete)) },
                    leadingIcon = { Icon(Icons.Filled.Delete, contentDescription = null) },
                    onClick = {
                        menuOpen = false
                        onDelete()
                    },
                )
            }
        }
    }
}

/** The bar shown in select mode: how many are selected, select all, pin or unpin, delete. */
@Composable
private fun SelectionBar(
    count: Int,
    allPinned: Boolean,
    onClose: () -> Unit,
    onSelectAll: () -> Unit,
    onPin: (Boolean) -> Unit,
    onDelete: () -> Unit,
) {
    Surface(
        modifier = Modifier.fillMaxWidth(),
        color = MaterialTheme.colorScheme.secondaryContainer,
        contentColor = MaterialTheme.colorScheme.onSecondaryContainer,
    ) {
        Row(
            modifier = Modifier.padding(horizontal = 4.dp, vertical = 4.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            IconButton(onClick = onClose) { Icon(Icons.Filled.Close, stringResource(R.string.close)) }
            Text(
                modifier = Modifier.weight(1f),
                text = stringResource(R.string.cheats_selected, count),
                style = MaterialTheme.typography.titleMedium,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
            )
            IconButton(
                onClick = onSelectAll,
            ) { Icon(Icons.Filled.SelectAll, stringResource(R.string.cheats_select_all)) }
            IconButton(onClick = { onPin(!allPinned) }, enabled = count > 0) {
                Icon(PushPinIcon, stringResource(if (allPinned) R.string.cheats_unpin else R.string.cheats_pin))
            }
            IconButton(onClick = onDelete, enabled = count > 0) {
                Icon(Icons.Filled.Delete, stringResource(R.string.cheats_delete))
            }
        }
    }
}

@Composable
private fun ButtonRow(content: @Composable RowScope.() -> Unit) {
    // Both buttons of a row get the height of the taller one.
    Row(
        modifier = Modifier.fillMaxWidth().height(IntrinsicSize.Min),
        horizontalArrangement = Arrangement.spacedBy(8.dp),
        content = content,
    )
}

@Composable
private fun RowScope.GridButton(
    text: String,
    enabled: Boolean,
    onClick: () -> Unit,
) {
    OutlinedButton(
        modifier = Modifier.weight(1f).fillMaxHeight(),
        enabled = enabled,
        onClick = onClick,
        contentPadding = PaddingValues(horizontal = 8.dp, vertical = 8.dp),
    ) {
        Text(text, textAlign = TextAlign.Center)
    }
}

/**
 * A scrollbar for [listState]: shows where the list is and can be dragged. Lemuroid-S: a lazy list only
 * knows the rows on screen; the rest are taken to be as tall as those on average. Where the thumb is
 * gets read while placing it, not while composing, so scrolling doesn't rebuild the screen each frame.
 */
@Composable
private fun BoxScope.VerticalScrollbar(listState: LazyListState) {
    val scope = rememberCoroutineScope()
    val density = LocalDensity.current
    var dragging by remember { mutableStateOf(false) }
    var track by remember { mutableIntStateOf(0) }
    val geometry by remember(listState) {
        derivedStateOf {
            val info = listState.layoutInfo
            val visible = info.visibleItemsInfo
            if (visible.isEmpty()) return@derivedStateOf null
            // Whole pixels, so rows of slightly different heights don't change it every frame.
            val average = (visible.sumOf { it.size }.toFloat() / visible.size).roundToInt().toFloat()
            val viewport = (info.viewportEndOffset - info.viewportStartOffset).toFloat().coerceAtLeast(1f)
            val maxValue = average * info.totalItemsCount - viewport
            if (maxValue <= 0f) null else ScrollbarGeometry(average, viewport, maxValue)
        }
    }
    val current = geometry ?: return
    val minThumb = with(density) { 40.dp.toPx() }
    val trackPx = track.toFloat()
    val thumb =
        (trackPx * current.viewport / (current.viewport + current.maxValue)).coerceIn(
            minThumb.coerceAtMost(trackPx),
            trackPx,
        )
    val travel = (trackPx - thumb).coerceAtLeast(1f)
    val pixelsPerTravel by rememberUpdatedState(current.maxValue / travel)
    Box(
        modifier =
            Modifier
                .align(Alignment.TopEnd)
                .fillMaxHeight()
                .width(16.dp)
                .onSizeChanged { track = it.height },
    ) {
        Box(
            modifier =
                Modifier
                    .offset {
                        val value =
                            (listState.firstVisibleItemIndex * current.average + listState.firstVisibleItemScrollOffset)
                                .coerceIn(0f, current.maxValue)
                        IntOffset(0, (travel * value / current.maxValue).roundToInt())
                    }.fillMaxWidth()
                    .height(with(density) { thumb.toDp() })
                    .pointerInput(listState) {
                        detectVerticalDragGestures(
                            onDragStart = { dragging = true },
                            onDragEnd = { dragging = false },
                            onDragCancel = { dragging = false },
                        ) { change, amount ->
                            change.consume()
                            scope.launch { listState.scrollBy(amount * pixelsPerTravel) }
                        }
                    },
            contentAlignment = Alignment.TopEnd,
        ) {
            Box(
                modifier =
                    Modifier
                        .padding(end = 4.dp, top = 2.dp, bottom = 2.dp)
                        .width(if (dragging) 8.dp else 5.dp)
                        .fillMaxHeight()
                        .background(
                            MaterialTheme.colorScheme.onSurfaceVariant.copy(alpha = if (dragging) 0.7f else 0.4f),
                            RoundedCornerShape(4.dp),
                        ),
            )
        }
    }
}

/** Row height (average of those on screen), visible height and how far the list scrolls, in pixels. */
private data class ScrollbarGeometry(
    val average: Float,
    val viewport: Float,
    val maxValue: Float,
)

/** Material's "push pin" (not in the core icons set). */
private val PushPinIcon: ImageVector by lazy {
    ImageVector
        .Builder("PushPin", 24.dp, 24.dp, 24f, 24f)
        .addPath(
            pathData =
                addPathNodes(
                    "M16,9V4l1,0c0.55,0 1,-0.45 1,-1v0c0,-0.55 -0.45,-1 -1,-1H7C6.45,2 6,2.45 6,3v0" +
                        "c0,0.55 0.45,1 1,1l1,0v5c0,1.66 -1.34,3 -3,3h0v2h5.97v7l1,1l1,-1v-7H19v-2h0" +
                        "C17.34,12 16,10.66 16,9z",
                ),
            fill = SolidColor(Color.Black),
        ).build()
}

/** Adding a cheat ([initial] null) or editing [initial]: a name and its code lines. */
@Composable
private fun CheatDialog(
    title: String,
    initial: Cheat?,
    onDismiss: () -> Unit,
    onAdd: (Cheat) -> Unit,
) {
    var name by remember { mutableStateOf(initial?.description.orEmpty()) }
    var code by remember { mutableStateOf(initial?.let { Cheat.codeLines(it.code).joinToString("\n") }.orEmpty()) }
    val joinedCode = Cheat.codeFromLines(code)
    // Lemuroid-S: only real codes (hex, Game Genie, CWCheat) can be saved, checked in shared C++.
    val validCode = remember(joinedCode) { joinedCode.isNotEmpty() && NativeCheats.isValidCode(joinedCode) }
    val showInvalid = joinedCode.isNotEmpty() && !validCode
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text(title) },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(12.dp)) {
                OutlinedTextField(
                    value = name,
                    onValueChange = { name = it.replace("\n", " ") },
                    label = { Text(stringResource(R.string.cheats_add_name)) },
                    singleLine = true,
                    modifier = Modifier.fillMaxWidth(),
                )
                OutlinedTextField(
                    value = code,
                    onValueChange = { code = it },
                    label = { Text(stringResource(R.string.cheats_add_code)) },
                    supportingText = {
                        Text(
                            stringResource(
                                if (showInvalid) R.string.cheats_add_code_invalid else R.string.cheats_add_code_hint,
                            ),
                        )
                    },
                    isError = showInvalid,
                    minLines = 3,
                    modifier = Modifier.fillMaxWidth(),
                )
            }
        },
        confirmButton = {
            TextButton(
                enabled = validCode,
                onClick = {
                    val cheat =
                        Cheat(NativeCheats.cleanDescription(name).ifEmpty { joinedCode }, joinedCode, custom = true)
                    // An edited cheat keeps its section and pin.
                    onAdd(
                        if (initial !=
                            null
                        ) {
                            initial.copy(description = cheat.description, code = cheat.code)
                        } else {
                            cheat
                        },
                    )
                },
            ) { Text(stringResource(R.string.ok)) }
        },
        dismissButton = {
            TextButton(onClick = onDismiss) { Text(stringResource(R.string.cancel)) }
        },
    )
}

/**
 * Lemuroid-S: opens [game]'s page on GameHacking.org. Cartridge games are found by their ROM's CRC32
 * ([crc]), as Pizza Boy does. Without one (discs, unreadable files), this asks DuckDuckGo for its first
 * GameHacking.org result ("!ducky" goes straight to it), searching for the game's name without tags
 * ("(USA, Europe)"...) and its console.
 */
private fun openGameHacking(
    context: Context,
    game: Game,
    systemName: String,
    crc: String?,
) {
    val uri =
        if (crc != null) {
            Uri.parse("https://gamehacking.org/?page=game&crc32=$crc")
        } else {
            val name = game.title.replace(Regex("""\s*[(\[][^)\]]*[)\]]"""), "").trim()
            Uri.parse("https://duckduckgo.com/?q=" + Uri.encode("!ducky site:gamehacking.org $name $systemName"))
        }
    runCatching { context.startActivity(Intent(Intent.ACTION_VIEW, uri).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)) }
        .onFailure { Toast.makeText(context, R.string.cheats_no_browser, Toast.LENGTH_SHORT).show() }
}
