package com.swordfish.lemuroid.app.shared

import android.Manifest
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import androidx.core.content.ContextCompat
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.shortcuts.ShortcutsGenerator
import com.swordfish.lemuroid.app.shared.game.GameLauncher
import com.swordfish.lemuroid.app.shared.library.LibraryIndexScheduler
import com.swordfish.lemuroid.app.shared.library.PendingOperationsMonitor
import com.swordfish.lemuroid.app.shared.main.BusyActivity
import com.swordfish.lemuroid.app.shared.notices.AppNotices
import com.swordfish.lemuroid.common.coroutines.safeLaunch
import com.swordfish.lemuroid.lib.library.GameFiles
import com.swordfish.lemuroid.lib.library.covers.CustomCoverManager
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import com.swordfish.lemuroid.lib.library.db.entity.Game
import kotlinx.coroutines.GlobalScope
import kotlinx.coroutines.flow.first

class GameInteractor(
    private val activity: BusyActivity,
    private val retrogradeDb: RetrogradeDatabase,
    private val useLeanback: Boolean,
    private val shortcutsGenerator: ShortcutsGenerator,
    private val gameLauncher: GameLauncher,
    private val customCoverManager: CustomCoverManager,
) {
    private val gameFiles by lazy { GameFiles(activity.activity().applicationContext, retrogradeDb) }

    fun onGamePlay(game: Game) {
        if (!ensureNotificationsPermissionAvailable()) {
            return
        }
        gameLauncher.launchGameAsync(activity.activity(), game, true, useLeanback)
    }

    fun onGameRestart(game: Game) {
        if (!ensureNotificationsPermissionAvailable()) {
            return
        }
        gameLauncher.launchGameAsync(activity.activity(), game, false, useLeanback)
    }

    fun onFavoriteToggle(
        game: Game,
        isFavorite: Boolean,
    ) {
        GlobalScope.safeLaunch {
            retrogradeDb.gameDao().updateFavorite(game.id, isFavorite)
        }
    }

    fun onCreateShortcut(game: Game) {
        GlobalScope.safeLaunch {
            shortcutsGenerator.pinShortcutForGame(game)
        }
    }

    fun supportShortcuts(): Boolean = shortcutsGenerator.supportShortcuts()

    fun onSetCustomName(
        game: Game,
        customName: String,
    ) {
        GlobalScope.safeLaunch {
            retrogradeDb.gameDao().updateCustomName(game.id, customName)
        }
    }

    fun onClearCustomName(game: Game) {
        GlobalScope.safeLaunch {
            retrogradeDb.gameDao().updateCustomName(game.id, null)
        }
    }

    /**
     * Copies the image at [sourceUri] into app-private storage, then stores
     * the local file URI in the database.  This ensures the cover survives
     * app restarts regardless of where the user picked the file from.
     */
    fun onSetCustomCoverUri(
        game: Game,
        sourceUri: String,
    ) {
        GlobalScope.safeLaunch {
            val localUri = customCoverManager.importCover(game.id, Uri.parse(sourceUri))
            retrogradeDb.gameDao().updateCustomCoverUri(game.id, localUri)
        }
    }

    /**
     * Removes the custom cover: deletes the file from private storage and
     * clears the database field.
     */
    fun onClearCustomCoverUri(game: Game) {
        GlobalScope.safeLaunch {
            customCoverManager.deleteCover(game.id)
            retrogradeDb.gameDao().updateCustomCoverUri(game.id, null)
        }
    }

    /** NeoBandit: the names of the files [onDeleteGame] deletes. */
    suspend fun filesOf(game: Game): List<String> = gameFiles.names(game)

    /** NeoBandit: deletes the game's files, for good; its saves and states stay. */
    fun onDeleteGame(game: Game) {
        val context = activity.activity().applicationContext
        GlobalScope.safeLaunch {
            val deleted = gameFiles.delete(game)
            if (!deleted) AppNotices.show(context, R.string.delete_game_failed, problem = true)
            // Some may be gone, or all of them were before. And a scan that runs may have seen the game already.
            if (!deleted || PendingOperationsMonitor(context).isDirectoryScanInProgress().first()) {
                LibraryIndexScheduler.scheduleLibrarySync(context)
            }
        }
    }

    private fun ensureNotificationsPermissionAvailable(): Boolean {
        if (useLeanback || Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) {
            return true
        }

        val permissionResult =
            ContextCompat.checkSelfPermission(
                activity.activity(),
                Manifest.permission.POST_NOTIFICATIONS,
            )

        if (permissionResult == PackageManager.PERMISSION_GRANTED) {
            return true
        }

        AppNotices.show(activity.activity(), R.string.game_interactor_notification_permission_required, problem = true)
        return false
    }
}
