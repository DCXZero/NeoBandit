package com.swordfish.lemuroid.app.mobile.feature.main

import android.Manifest
import android.app.Activity
import android.content.Context
import android.content.pm.PackageManager
import android.os.Build
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.AnimatedContentTransitionScope
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.ContentTransform
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.animateDpAsState
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInHorizontally
import androidx.compose.animation.slideOutHorizontally
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.composed
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.Shape
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalLayoutDirection
import androidx.compose.ui.res.imageResource
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.pluralStringResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.LayoutDirection
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.min
import androidx.core.app.ActivityCompat
import androidx.core.content.ContextCompat
import androidx.core.content.edit
import androidx.lifecycle.Lifecycle
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.mobile.feature.settings.bios.NeededBiosDialog
import com.swordfish.lemuroid.app.mobile.feature.settings.general.ImportSavesDialog
import com.swordfish.lemuroid.app.mobile.feature.settings.general.ImportSource
import com.swordfish.lemuroid.app.mobile.feature.settings.general.rememberMainFolderPicker
import com.swordfish.lemuroid.app.mobile.feature.settings.general.useMainRomsFolder
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_PRESETS
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_WALLPAPER
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_WALLPAPER_VIVID
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LocalDarkTheme
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LocalPureBlack
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.THEME_BLACK
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.THEME_DARK
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.THEME_LIGHT
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.THEME_SYSTEM
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.appColorSample
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.defaultAppColor
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.panel
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.rememberStringPreference
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.wallpaperColorsSupported
import com.swordfish.lemuroid.app.shared.library.DownloadSettings
import com.swordfish.lemuroid.app.shared.library.LibraryIndexScheduler
import com.swordfish.lemuroid.app.shared.library.PendingOperationsMonitor
import com.swordfish.lemuroid.app.shared.loading.LoadingAnimation
import com.swordfish.lemuroid.app.shared.settings.RomsFolder
import com.swordfish.lemuroid.app.shared.settings.StorageFrameworkPickerLauncher
import com.swordfish.lemuroid.app.tv.shared.TVHelper
import com.swordfish.lemuroid.app.utils.android.ComposableLifecycle
import com.swordfish.lemuroid.app.utils.android.settings.booleanPreferenceState
import com.swordfish.lemuroid.app.utils.android.stringListResource
import com.swordfish.lemuroid.common.displayDetailsSettingsScreen
import com.swordfish.lemuroid.lib.bios.BiosCheck
import com.swordfish.lemuroid.lib.bios.NeededBios
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.db.dao.GameDao
import com.swordfish.lemuroid.lib.library.db.dao.SystemCount
import com.swordfish.lemuroid.lib.library.metaSystemID
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.lemuroid.lib.storage.MainFolder
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.io.File

/**
 * NeoBandit: first-launch setup, one page after another as on the desktop (SetupDialog in setup.cpp), on a layer
 * above the app until its last page. Settings opens it again.
 */
object FirstLaunchSetup {
    private val visibleState = MutableStateFlow<Boolean?>(null)

    /** Whether the setup layer is shown; read from the preferences the first time. */
    fun visible(context: Context): StateFlow<Boolean?> {
        if (visibleState.value == null) visibleState.value = !isDone(context)
        return visibleState
    }

    private val reviewingState = MutableStateFlow(false)

    /** NeoBandit: opened again from Settings: Back on its first page closes it. */
    val reviewing: StateFlow<Boolean> = reviewingState

    /** Opens the setup again (from Settings). */
    fun show() {
        reviewingState.value = true
        visibleState.value = true
    }

    fun finish(context: Context) {
        preferences(context).edit { putBoolean(context.getString(R.string.pref_key_first_launch_setup_done), true) }
        visibleState.value = false
        reviewingState.value = false
    }

    private val goToStartState = MutableStateFlow(false)

    /** Its last page was left: the app shows its start screen, not the settings it was opened from. */
    val goToStart: StateFlow<Boolean> = goToStartState

    fun goToStart(go: Boolean) {
        goToStartState.value = go
    }

    fun isDone(context: Context) =
        preferences(context).getBoolean(context.getString(R.string.pref_key_first_launch_setup_done), false)

    private fun preferences(context: Context) = SharedPreferencesHelper.getSharedPreferences(context)
}

/** Shows [content] with the first-launch setup layer on top of it while that's open. */
@Composable
fun FirstLaunchSetupLayer(
    library: SetupLibrary,
    content: @Composable () -> Unit,
) {
    val context = LocalContext.current
    val visible by remember { FirstLaunchSetup.visible(context.applicationContext) }.collectAsState()

    Box(modifier = Modifier.fillMaxSize()) {
        content()
        AnimatedVisibility(
            visible = visible == true,
            enter = fadeIn(tween(SCREEN_FADE_MS)),
            exit = fadeOut(tween(SCREEN_FADE_MS)),
        ) {
            FirstLaunchSetupScreen(library, onDone = { FirstLaunchSetup.finish(context.applicationContext) })
        }
    }
}

private enum class SetupStep { FOLDER, THEME, GAMES, FILTER, SAVES, PERMISSIONS, READY }

/** What the last page says of the library: how many games it has, and the BIOS files they need. */
class SetupLibrary(
    val systems: Flow<List<SystemCount>>,
    val neededBios: suspend () -> List<NeededBios>,
) {
    constructor(gameDao: GameDao, biosCheck: BiosCheck) : this(gameDao.selectSystemsWithCount(), biosCheck::neededFiles)
}

@Composable
internal fun FirstLaunchSetupScreen(
    library: SetupLibrary,
    onDone: () -> Unit,
    // NeoBandit: the host's own Back (TV setup: finish with the default answers).
    onBack: (() -> Unit)? = null,
) {
    val context = LocalContext.current
    val isTV = remember { TVHelper.isTV(context) }
    val canPickFolders = remember { TVHelper.canPickFolders(context) }
    val steps =
        remember {
            SetupStep.entries.filter {
                when (it) {
                    // A TV has no permission to ask for, and is rarely on mobile data.
                    SetupStep.PERMISSIONS -> !isTV

                    SetupStep.FOLDER, SetupStep.SAVES -> canPickFolders

                    else -> true
                }
            }
        }
    var index by rememberSaveable { mutableIntStateOf(0) }
    val step = steps[index]
    val reviewing by FirstLaunchSetup.reviewing.collectAsState()
    var hasFolder by remember { mutableStateOf(MainFolder(context).isSet()) }
    var dataSaver by rememberSaveable { mutableStateOf(DownloadSettings.wifiOnly(context)) }

    // NeoBandit: no downloading until Data saver is answered.
    LaunchedEffect(Unit) { DownloadSettings.holdUntilChosen(context.applicationContext) }

    val chooseDataSaver = {
        if (DownloadSettings.isChoicePending(context) || dataSaver != DownloadSettings.wifiOnly(context)) {
            DownloadSettings.choose(context, dataSaver)
        }
    }
    val forward: () -> Unit = {
        val step = steps[index]
        if (step == SetupStep.PERMISSIONS || step == SetupStep.READY) chooseDataSaver()
        if (index < steps.lastIndex) {
            index++
        } else {
            // Games may have been copied meanwhile.
            LibraryIndexScheduler.scheduleLibrarySync(context.applicationContext)
            FirstLaunchSetup.goToStart(true)
            onDone()
        }
    }

    // The setup covers the app: Back closes the app instead of acting on the screen below (or only the setup, when it
    // was opened again from Settings).
    val back = {
        when {
            index > 0 -> index--
            onBack != null -> onBack()
            reviewing -> onDone()
            else -> (context as? Activity)?.finishAffinity()
        }
        Unit
    }
    BackHandler(onBack = back)

    // With a remote or a controller, the focus goes to what there is to do, or to what's chosen.
    val contentFocus = remember(step) { FocusRequester() }
    val nextFocus = remember { FocusRequester() }
    LaunchedEffect(step) {
        if (!isTV) return@LaunchedEffect
        delay(STEP_OUT_MS + STEP_IN_MS + 50L)
        val goesOn = step == SetupStep.READY || (step == SetupStep.FOLDER && hasFolder)
        runCatching { (if (goesOn) nextFocus else contentFocus).requestFocus() }
    }

    // What there is to do in a step goes on to the next one, unless it was left meanwhile.
    val forwardFrom = { from: SetupStep -> if (steps[index] == from) forward() }
    // On a TV Next is far from the cards: the one that's already chosen goes on too.
    val onSame = { from: SetupStep -> { if (isTV) forwardFrom(from) } }

    Surface(
        modifier = Modifier.fillMaxSize().tintedBackground(),
        color = Color.Transparent,
        contentColor = MaterialTheme.colorScheme.onBackground,
    ) {
        Column(modifier = Modifier.fillMaxSize().safeDrawingPadding()) {
            SetupHeader()
            AnimatedContent(
                targetState = step,
                modifier = Modifier.weight(1f).fillMaxWidth(),
                transitionSpec = stepTransition(),
                contentAlignment = Alignment.Center,
                label = "setup",
            ) { shown ->
                Page {
                    when (shown) {
                        SetupStep.FOLDER -> {
                            FolderStep(contentFocus, hasFolder) {
                                hasFolder = true
                                forwardFrom(SetupStep.FOLDER)
                            }
                        }

                        SetupStep.THEME -> {
                            ThemeStep(contentFocus, onSame(SetupStep.THEME))
                        }

                        SetupStep.GAMES -> {
                            val onChosen = { forwardFrom(SetupStep.GAMES) }
                            if (canPickFolders) {
                                GamesStep(contentFocus, onChosen)
                            } else {
                                AppFolderStep(contentFocus, onChosen)
                            }
                        }

                        SetupStep.FILTER -> {
                            FilterStep(contentFocus, onSame(SetupStep.FILTER))
                        }

                        SetupStep.SAVES -> {
                            SavesStep(contentFocus) { forwardFrom(SetupStep.SAVES) }
                        }

                        SetupStep.PERMISSIONS -> {
                            PermissionsStep(dataSaver) { dataSaver = it }
                        }

                        SetupStep.READY -> {
                            ReadyStep(library)
                        }
                    }
                }
            }
            SetupFooter(
                index = index,
                count = steps.size,
                onBack = back.takeIf { index > 0 || reviewing },
                // Without the folder there's nowhere to keep saves: the only step that isn't optional.
                onNext = forward.takeIf { step != SetupStep.FOLDER || hasFolder },
                next =
                    when (step) {
                        SetupStep.GAMES, SetupStep.SAVES -> R.string.skip
                        SetupStep.READY -> R.string.setup_start
                        else -> R.string.setup_next
                    },
                nextFocus = nextFocus,
            )
        }
    }
}

/** Only what's in the page moves, over a background that stays: out to one side, then in from the other. */
@Composable
private fun stepTransition(): AnimatedContentTransitionScope<SetupStep>.() -> ContentTransform {
    val mirrored = LocalLayoutDirection.current == LayoutDirection.Rtl
    return {
        val way = if ((targetState > initialState) != mirrored) 1 else -1
        val enter =
            slideInHorizontally(tween(STEP_IN_MS, STEP_OUT_MS)) { way * it / STEP_SLIDE_PART } +
                fadeIn(tween(STEP_IN_MS, STEP_OUT_MS))
        val exit =
            slideOutHorizontally(tween(STEP_OUT_MS)) { -way * it / STEP_SLIDE_PART } + fadeOut(tween(STEP_OUT_MS))
        (enter togetherWith exit).using(null)
    }
}

@Composable
private fun SetupHeader() {
    Row(
        modifier = Modifier.padding(horizontal = 16.dp, vertical = 12.dp),
        horizontalArrangement = Arrangement.spacedBy(12.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Image(
            painter = painterResource(R.drawable.app_head),
            contentDescription = null,
            modifier = Modifier.size(40.dp),
        )
        Text(text = "NeoBandit", style = MaterialTheme.typography.titleMedium)
    }
}

@Composable
private fun SetupFooter(
    index: Int,
    count: Int,
    onBack: (() -> Unit)?,
    onNext: (() -> Unit)?,
    next: Int,
    nextFocus: FocusRequester,
) {
    Row(
        modifier = Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 12.dp).heightIn(min = 48.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Box(modifier = Modifier.widthIn(min = FOOTER_SIDE)) {
            if (onBack != null) SetupButton(R.string.back, onBack)
        }
        // In the middle, unless a long word needs the room.
        Row(
            modifier = Modifier.weight(1f),
            horizontalArrangement = Arrangement.spacedBy(6.dp, Alignment.CenterHorizontally),
        ) {
            repeat(count) { Dot(it == index) }
        }
        Box(modifier = Modifier.widthIn(min = FOOTER_SIDE), contentAlignment = Alignment.CenterEnd) {
            if (onNext != null) {
                SetupButton(next, onNext, Modifier.focusRequester(nextFocus), primary = next != R.string.skip)
            }
        }
    }
}

@Composable
private fun Dot(current: Boolean) {
    val width by animateDpAsState(if (current) 20.dp else 6.dp, tween(STEP_IN_MS), label = "dot")
    val colors = MaterialTheme.colorScheme
    val color by
        animateColorAsState(
            if (current) colors.primary else colors.onSurface.copy(alpha = 0.22f),
            tween(STEP_IN_MS),
            label = "dot",
        )
    Box(modifier = Modifier.size(width, 6.dp).background(color, CircleShape))
}

/** In the middle, or from the top when it doesn't fit. */
@Composable
private fun Page(content: @Composable ColumnScope.() -> Unit) {
    BoxWithConstraints(modifier = Modifier.fillMaxSize()) {
        Column(
            modifier =
                Modifier
                    .fillMaxSize()
                    .verticalScroll(rememberScrollState())
                    .heightIn(min = maxHeight)
                    .padding(horizontal = 24.dp, vertical = 8.dp),
            verticalArrangement = Arrangement.Center,
            horizontalAlignment = Alignment.CenterHorizontally,
            content = content,
        )
    }
}

@Composable
private fun Texts(
    title: Int,
    message: String?,
) {
    Text(
        text = stringResource(title),
        style = MaterialTheme.typography.headlineSmall,
        fontWeight = FontWeight.SemiBold,
        textAlign = TextAlign.Center,
    )
    if (message == null) return
    Text(
        text = message,
        modifier = Modifier.padding(top = 8.dp).widthIn(max = 480.dp),
        style = MaterialTheme.typography.bodyMedium,
        color = MaterialTheme.colorScheme.onSurfaceVariant,
        textAlign = TextAlign.Center,
    )
}

@Composable
private fun SetupButton(
    text: Int,
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
    primary: Boolean = false,
) {
    val colors = MaterialTheme.colorScheme
    Button(
        modifier = modifier.setupFocusOutline(CORNERS),
        onClick = onClick,
        shape = CORNERS,
        colors =
            if (primary) {
                ButtonDefaults.buttonColors()
            } else {
                ButtonDefaults.buttonColors(containerColor = colors.panel, contentColor = colors.onSurface)
            },
        border = if (primary) null else BorderStroke(1.dp, colors.outlineVariant),
        contentPadding = PaddingValues(horizontal = 16.dp, vertical = 8.dp),
    ) {
        Text(text = stringResource(text), textAlign = TextAlign.Center)
    }
}

/** Side by side, or one under the other when they don't fit. */
@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun SetupButtons(content: @Composable () -> Unit) {
    FlowRow(
        modifier = Modifier.padding(top = 20.dp),
        horizontalArrangement = Arrangement.spacedBy(12.dp, Alignment.CenterHorizontally),
        verticalArrangement = Arrangement.spacedBy(4.dp),
    ) { content() }
}

private fun Modifier.setupFocusOutline(shape: Shape): Modifier =
    composed {
        var focused by remember { mutableStateOf(false) }
        val color = if (focused) MaterialTheme.colorScheme.onSurface else Color.Transparent
        onFocusChanged { focused = it.hasFocus }.border(2.dp, color, shape)
    }

@Composable
private fun FolderStep(
    focus: FocusRequester,
    isSet: Boolean,
    onChosen: () -> Unit,
) {
    val picker = rememberMainFolderPicker(onChosen = onChosen)
    Texts(R.string.folder_option_main, stringResource(R.string.main_folder_card_message))
    SetupButtons {
        SetupButton(
            text = if (isSet) R.string.main_folder_lost_action else R.string.main_folder_card_action,
            onClick = picker,
            // With one chosen, there's nothing to do here but go on.
            modifier = if (isSet) Modifier else Modifier.focusRequester(focus),
            primary = !isSet,
        )
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun ThemeStep(
    focus: FocusRequester,
    onSame: () -> Unit,
) {
    val context = LocalContext.current
    val preferences = remember { SharedPreferencesHelper.getSharedPreferences(context.applicationContext) }
    val themeKey = stringResource(R.string.pref_key_theme)
    val colorKey = stringResource(R.string.pref_key_app_color)
    val theme by rememberStringPreference(themeKey, THEME_SYSTEM)
    val color by rememberStringPreference(colorKey, defaultAppColor())

    Texts(R.string.setup_theme_title, stringResource(R.string.setup_theme_message))
    val first = THEMES.firstOrNull { it.first == theme } ?: THEMES.first()
    Cards(columns = 4) { size ->
        for ((id, name) in THEMES) {
            Card(
                name = stringResource(name),
                selected = theme == id,
                onClick = { if (theme == id) onSame() else preferences.edit { putString(themeKey, id) } },
                modifier = if (id == first.first) size.focusRequester(focus) else size,
            ) { ThemePicture(id) }
        }
    }

    val dark = LocalDarkTheme.current
    val presetNames = stringListResource(R.array.app_color_preset_names)
    val choose = { id: String -> preferences.edit { putString(colorKey, id) } }
    FlowRow(
        modifier = Modifier.padding(top = 12.dp).widthIn(max = 480.dp),
        horizontalArrangement = Arrangement.Center,
        maxItemsInEachRow = PRESETS_IN_ROW,
    ) {
        APP_COLOR_PRESETS.forEachIndexed { i, (id, preset) ->
            Swatch(Color(preset.base), presetNames[i], color == id) { choose(id) }
        }
    }
    // They have no color of their own, so these say what they are.
    FlowRow(horizontalArrangement = Arrangement.Center, itemVerticalAlignment = Alignment.CenterVertically) {
        if (wallpaperColorsSupported()) {
            for ((id, name) in WALLPAPER_COLORS) {
                val sample = remember(dark) { appColorSample(context, id, dark) }
                Swatch(sample, stringResource(name), color == id, labelled = true) { choose(id) }
            }
        }
        TintSwitch()
    }
}

@Composable
private fun TintSwitch() {
    val tint = booleanPreferenceState(R.string.pref_key_background_tint, true)
    // The black theme's background is always plain.
    val enabled = !LocalPureBlack.current
    Row(
        modifier =
            Modifier
                .padding(horizontal = 8.dp)
                .setupFocusOutline(CORNERS)
                .clip(CORNERS)
                .toggleable(value = tint.value, enabled = enabled, role = Role.Switch) { tint.value = it }
                .padding(horizontal = 8.dp),
        horizontalArrangement = Arrangement.spacedBy(12.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(
            text = stringResource(R.string.settings_title_background_tint),
            modifier = Modifier.alpha(if (enabled) 1f else 0.4f),
            style = MaterialTheme.typography.labelLarge,
        )
        Switch(checked = tint.value, onCheckedChange = null, enabled = enabled)
    }
}

/** All [columns] next to each other, or in twos on a phone. [content] gets what makes a card as large as the others. */
@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun Cards(
    columns: Int,
    content: @Composable (Modifier) -> Unit,
) {
    BoxWithConstraints(modifier = Modifier.padding(top = 20.dp), contentAlignment = Alignment.Center) {
        val width = min(CARD_WIDTH, (maxWidth - 10.dp) / 2)
        FlowRow(
            horizontalArrangement = Arrangement.spacedBy(10.dp, Alignment.CenterHorizontally),
            verticalArrangement = Arrangement.spacedBy(10.dp),
            maxItemsInEachRow = if (maxWidth >= (CARD_WIDTH + 10.dp) * columns) columns else 2,
        ) { content(Modifier.width(width).fillMaxRowHeight()) }
    }
}

@Composable
private fun Card(
    name: String,
    selected: Boolean,
    onClick: () -> Unit,
    modifier: Modifier,
    about: String? = null,
    picture: @Composable () -> Unit,
) {
    val colors = MaterialTheme.colorScheme
    Column(
        modifier =
            modifier
                .setupFocusOutline(RoundedCornerShape(10.dp))
                .padding(3.dp)
                .clip(CORNERS)
                .background(colors.panel)
                .border(if (selected) 2.dp else 1.dp, if (selected) colors.primary else colors.outlineVariant, CORNERS)
                .selectable(selected = selected, role = Role.RadioButton, onClick = onClick)
                .padding(8.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Box(modifier = Modifier.fillMaxWidth().aspectRatio(14f / 9).clip(RoundedCornerShape(4.dp))) { picture() }
        Text(
            text = name,
            modifier = Modifier.padding(top = 6.dp),
            style = MaterialTheme.typography.labelLarge,
            textAlign = TextAlign.Center,
        )
        if (about != null) {
            Text(
                text = about,
                style = MaterialTheme.typography.bodySmall,
                color = colors.onSurfaceVariant,
                textAlign = TextAlign.Center,
            )
        }
    }
}

/** A page with a title and tiles, in the theme's colors. */
@Composable
private fun ThemePicture(id: String) {
    val (page, panel, text) =
        when (id) {
            THEME_LIGHT -> Triple(Color(0xFFF5F5F5), Color.White, Color(0xFF171717))
            THEME_DARK -> Triple(Color(0xFF171717), Color(0xFF404040), Color(0xFFE5E5E5))
            THEME_BLACK -> Triple(Color.Black, Color(0xFF262626), Color.White)
            else -> Triple(Color(0xFF737373), Color(0xFFA3A3A3), Color.White)
        }
    Canvas(modifier = Modifier.fillMaxSize()) {
        val unit = size.width / 28
        val corners = CornerRadius(unit)
        drawRect(page)
        drawRoundRect(text, Offset(2 * unit, 2 * unit), Size(12 * unit, 2 * unit), corners)
        repeat(3) {
            drawRoundRect(panel, Offset((2 + 8.25f * it) * unit, 6.5f * unit), Size(7.5f * unit, 9 * unit), corners)
        }
    }
}

@Composable
private fun Swatch(
    color: Color,
    name: String,
    selected: Boolean,
    labelled: Boolean = false,
    onClick: () -> Unit,
) {
    val ring = if (selected) MaterialTheme.colorScheme.onSurface else Color.Transparent
    Column(
        modifier =
            Modifier
                .setupFocusOutline(CORNERS)
                .clip(CORNERS)
                .selectable(selected = selected, role = Role.RadioButton, onClick = onClick)
                .semantics { if (!labelled) contentDescription = name }
                .padding(4.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Box(
            modifier =
                Modifier
                    .size(32.dp)
                    .border(2.dp, ring, CircleShape)
                    .padding(4.dp)
                    .background(color, CircleShape),
        )
        if (labelled) {
            Text(
                text = name,
                modifier = Modifier.padding(horizontal = 8.dp, vertical = 2.dp),
                style = MaterialTheme.typography.labelMedium,
            )
        }
    }
}

@Composable
private fun GamesStep(
    focus: FocusRequester,
    onChosen: () -> Unit,
) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    // The same folder as before counts too.
    val picker =
        rememberLauncherForActivityResult(ActivityResultContracts.StartActivityForResult()) {
            if (it.resultCode == Activity.RESULT_OK) onChosen()
        }
    Texts(R.string.setup_games_title, stringResource(R.string.setup_games_message))
    SetupButtons {
        SetupButton(
            text = R.string.main_folder_lost_action,
            onClick = { picker.launch(StorageFrameworkPickerLauncher.intent(context)) },
            modifier = Modifier.focusRequester(focus),
            primary = true,
        )
        SetupButton(
            text = R.string.home_roms_main_action,
            onClick = {
                scope.launch {
                    useMainRomsFolder(context)
                    onChosen()
                }
            },
        )
    }
}

/** For TVs where no folder can be chosen: where to copy the games. */
@Composable
internal fun AppFolderStep(
    focus: FocusRequester,
    onScan: () -> Unit,
) {
    val context = LocalContext.current
    // Folders are made off the main thread; the path shows once they exist.
    val romsFolder by produceState<File?>(null) {
        value = withContext(Dispatchers.IO) { runCatching { RomsFolder.prepareAppFolder(context) }.getOrNull() }
    }
    Texts(R.string.tv_setup_title, stringResource(R.string.tv_setup_app_folder_message))
    Text(
        text = (romsFolder?.absolutePath ?: "…") + "/<" + stringResource(R.string.tv_setup_console_folder) + ">",
        modifier = Modifier.padding(top = 12.dp),
        fontFamily = FontFamily.Monospace,
        style = MaterialTheme.typography.bodyMedium,
        textAlign = TextAlign.Center,
    )
    Text(
        text = stringResource(R.string.tv_setup_app_folder_how),
        modifier = Modifier.padding(top = 12.dp).widthIn(max = 480.dp),
        style = MaterialTheme.typography.bodyMedium,
        color = MaterialTheme.colorScheme.onSurfaceVariant,
        textAlign = TextAlign.Center,
    )
    SetupButtons {
        SetupButton(
            text = R.string.tv_setup_scan,
            onClick = {
                LibraryIndexScheduler.scheduleLibrarySync(context.applicationContext)
                onScan()
            },
            modifier = Modifier.focusRequester(focus),
            primary = true,
        )
    }
}

/** [AppFolderStep] by itself, from Settings. */
@Composable
internal fun AppFolderScreen(onDone: () -> Unit) {
    val focus = remember { FocusRequester() }
    LaunchedEffect(Unit) { runCatching { focus.requestFocus() } }
    Surface(
        modifier = Modifier.fillMaxSize().tintedBackground(),
        color = Color.Transparent,
        contentColor = MaterialTheme.colorScheme.onBackground,
    ) {
        Column(modifier = Modifier.fillMaxSize().safeDrawingPadding()) {
            SetupHeader()
            Page { AppFolderStep(focus, onDone) }
        }
    }
}

@Composable
private fun FilterStep(
    focus: FocusRequester,
    onSame: () -> Unit,
) {
    val context = LocalContext.current
    val preferences = remember { SharedPreferencesHelper.getSharedPreferences(context.applicationContext) }
    val key = stringResource(R.string.pref_key_shader_filter)
    val filter by rememberStringPreference(key, SettingsManager.DEFAULT_SHADER_FILTER)
    val values = stringListResource(R.array.pref_key_shader_filter_values)
    val names = stringListResource(R.array.pref_key_shader_filter_display_names)

    Texts(R.string.setup_filter_title, stringResource(R.string.setup_filter_message))
    val first = FILTERS.firstOrNull { it.id == filter } ?: FILTERS.first()
    Cards(columns = 3) { size ->
        for (choice in FILTERS) {
            Card(
                // Its text says what's in the brackets.
                name = names[values.indexOf(choice.id)].split('(', '（').first().trim(),
                about = stringResource(choice.about),
                selected = filter == choice.id,
                onClick = { if (filter == choice.id) onSame() else preferences.edit { putString(key, choice.id) } },
                modifier = if (choice == first) size.focusRequester(focus) else size,
            ) {
                Image(
                    bitmap = ImageBitmap.imageResource(choice.picture),
                    contentDescription = null,
                    modifier = Modifier.fillMaxSize(),
                    // Smaller than it is, its lines would flicker.
                    filterQuality = FilterQuality.Medium,
                )
            }
        }
    }
}

@Composable
private fun SavesStep(
    focus: FocusRequester,
    onImport: () -> Unit,
) {
    var source by rememberSaveable { mutableStateOf<ImportSource?>(null) }
    ImportSavesDialog(source != null, onDismiss = { source = null }, onImportStarted = onImport, only = source)
    Texts(R.string.setup_saves_title, stringResource(R.string.setup_saves_message))
    SetupButtons {
        SetupButton(
            text = R.string.setup_saves_retroarch,
            onClick = { source = ImportSource.RETROARCH },
            modifier = Modifier.focusRequester(focus),
            primary = true,
        )
        SetupButton(R.string.main_folder_lost_action, onClick = { source = ImportSource.FOLDER })
    }
}

@Composable
private fun PermissionsStep(
    dataSaver: Boolean,
    onDataSaverChange: (Boolean) -> Unit,
) {
    Texts(R.string.setup_permissions_title, null)
    Column(
        modifier = Modifier.padding(top = 20.dp).widthIn(max = 480.dp),
        verticalArrangement = Arrangement.spacedBy(8.dp),
    ) {
        SwitchCard(
            R.string.settings_title_downloads_wifi_only,
            R.string.settings_description_downloads_wifi_only,
            dataSaver,
            onDataSaverChange,
        )
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            PermissionCard(
                Manifest.permission.POST_NOTIFICATIONS,
                R.string.setup_notifications,
                R.string.home_notification_message,
            )
        }
        PermissionCard(
            Manifest.permission.RECORD_AUDIO,
            R.string.setup_microphone,
            R.string.setup_microphone_message,
        )
    }
}

@Composable
private fun PermissionCard(
    permission: String,
    title: Int,
    message: Int,
) {
    val context = LocalContext.current
    val isGranted = {
        ContextCompat.checkSelfPermission(context, permission) == PackageManager.PERMISSION_GRANTED
    }
    val refusedOnce = {
        (context as? Activity)?.let { ActivityCompat.shouldShowRequestPermissionRationale(it, permission) } == true
    }
    var granted by remember { mutableStateOf(isGranted()) }
    ComposableLifecycle { _, event -> if (event == Lifecycle.Event.ON_RESUME) granted = isGranted() }

    var refusedBefore by rememberSaveable { mutableStateOf(false) }
    val launcher =
        rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) {
            granted = it
            // Android no longer asks: only its settings can change it.
            if (!it && !refusedBefore && !refusedOnce()) context.displayDetailsSettingsScreen()
        }
    SwitchCard(title, message, granted) { on ->
        if (on) {
            refusedBefore = refusedOnce()
            launcher.launch(permission)
        } else {
            // An app can't give it back.
            context.displayDetailsSettingsScreen()
        }
    }
}

@Composable
private fun SwitchCard(
    title: Int,
    message: Int,
    checked: Boolean,
    onCheckedChange: (Boolean) -> Unit,
) {
    PanelRow(
        title = stringResource(title),
        message = stringResource(message),
        modifier =
            Modifier
                .setupFocusOutline(CORNERS)
                .clip(CORNERS)
                .toggleable(value = checked, role = Role.Switch, onValueChange = onCheckedChange),
    ) {
        Switch(checked = checked, onCheckedChange = null)
    }
}

@Composable
private fun PanelRow(
    title: String,
    message: String,
    modifier: Modifier = Modifier,
    action: @Composable () -> Unit,
) {
    val colors = MaterialTheme.colorScheme
    Row(
        modifier =
            modifier
                .fillMaxWidth()
                .background(colors.panel, CORNERS)
                .border(1.dp, colors.outlineVariant, CORNERS)
                .padding(horizontal = 16.dp, vertical = 12.dp),
        horizontalArrangement = Arrangement.spacedBy(16.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(modifier = Modifier.weight(1f)) {
            Text(text = title, style = MaterialTheme.typography.titleSmall)
            Text(text = message, style = MaterialTheme.typography.bodySmall, color = colors.onSurfaceVariant)
        }
        action()
    }
}

@Composable
private fun ReadyStep(library: SetupLibrary) {
    val context = LocalContext.current
    val scanning by
        remember { PendingOperationsMonitor(context.applicationContext).isDirectoryScanInProgress() }
            .collectAsState(true)
    val systems by library.systems.collectAsState(null)
    var needed by remember { mutableStateOf(emptyList<NeededBios>()) }
    LaunchedEffect(scanning, systems) {
        if (!scanning && !systems.isNullOrEmpty()) needed = library.neededBios()
    }
    var showNeeded by rememberSaveable { mutableStateOf(false) }

    val counts = systems.orEmpty()
    val games = counts.sumOf { it.count }
    val message =
        when {
            scanning -> stringResource(R.string.tv_scanning)
            games == 0 -> stringResource(R.string.setup_ready_none)
            systemCount(counts) == 1 -> pluralStringResource(R.plurals.tv_games_count, games, games)
            else -> stringResource(R.string.setup_ready_games, games, systemCount(counts))
        }
    Texts(R.string.setup_ready_title, message)
    if (scanning) {
        Box(modifier = Modifier.padding(top = 24.dp)) { LoadingAnimation() }
        return
    }

    val missing = needed.filter { it.required }.map { it.system }.distinct()
    if (missing.isEmpty()) return
    PanelRow(
        title = stringResource(R.string.bios_needed_title),
        message = stringResource(R.string.bios_needed_message, namesOf(missing)),
        modifier = Modifier.padding(top = 20.dp).widthIn(max = 480.dp),
    ) {
        SetupButton(R.string.bios_needed_which, onClick = { showNeeded = true })
    }
    if (showNeeded) NeededBiosDialog(needed) { showNeeded = false }
}

/** As in the app's list of systems, where some go together. */
private fun systemCount(counts: List<SystemCount>) =
    counts.map { GameSystem.findById(it.systemId).metaSystemID() }.distinct().size

@Composable
private fun namesOf(systems: List<GameSystem>): String {
    val names = systems.take(MOST_SYSTEMS).map { stringResource(it.titleResId) }
    return (if (systems.size > MOST_SYSTEMS) names + "…" else names).joinToString()
}

private class FilterChoice(
    val id: String,
    val about: Int,
    val picture: Int,
)

/** All but Smooth: next to HD mode there's little to see in a small picture, and six fill their rows. */
private val FILTERS =
    listOf(
        FilterChoice(SettingsManager.HD_FILTER, R.string.setup_filter_hd, R.drawable.setup_filter_hd),
        FilterChoice("sharp", R.string.setup_filter_sharp, R.drawable.setup_filter_sharp),
        FilterChoice("auto", R.string.setup_filter_auto, R.drawable.setup_filter_auto),
        FilterChoice("scale2x", R.string.setup_filter_scale2x, R.drawable.setup_filter_scale2x),
        FilterChoice("crt", R.string.setup_filter_crt, R.drawable.setup_filter_crt),
        FilterChoice("lcd", R.string.setup_filter_lcd, R.drawable.setup_filter_lcd),
    )

private val THEMES =
    listOf(
        THEME_SYSTEM to R.string.theme_system,
        THEME_LIGHT to R.string.theme_light,
        THEME_DARK to R.string.theme_dark,
        THEME_BLACK to R.string.theme_black,
    )

private val WALLPAPER_COLORS =
    listOf(
        APP_COLOR_WALLPAPER to R.string.app_color_wallpaper,
        APP_COLOR_WALLPAPER_VIVID to R.string.app_color_wallpaper_vivid,
    )

private val CORNERS = RoundedCornerShape(8.dp)
private val CARD_WIDTH = 138.dp
private val FOOTER_SIDE = 96.dp
private const val PRESETS_IN_ROW = 10
private const val MOST_SYSTEMS = 4

private const val STEP_OUT_MS = 110
private const val STEP_IN_MS = 180

/** A step moves by one of so many parts of the width. */
private const val STEP_SLIDE_PART = 10
