package com.swordfish.lemuroid.app.shared.game

import android.content.Intent
import android.os.Bundle
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.res.stringResource
import androidx.lifecycle.lifecycleScope
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.AppTheme
import com.swordfish.lemuroid.app.shared.ImmersiveActivity
import com.swordfish.lemuroid.app.shared.loading.LoadingLayer
import com.swordfish.lemuroid.app.shared.main.GameLaunchTaskHandler
import com.swordfish.lemuroid.app.tv.channel.ChannelUpdateWork
import com.swordfish.lemuroid.app.tv.shared.TVHelper
import com.swordfish.lemuroid.app.utils.android.displayErrorDialog
import com.swordfish.lemuroid.common.animationDuration
import com.swordfish.lemuroid.common.coroutines.safeLaunch
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.GlobalScope
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import javax.inject.Inject

/**
 * This activity is used as an entry point when launching games from external shortcuts. This activity
 * still runs in the main process so it can peek into background job status and wait for them to
 * complete.
 */
class ExternalGameLauncherActivity :
    ImmersiveActivity(),
    GameLaunchHost {
    @Inject
    lateinit var retrogradeDatabase: RetrogradeDatabase

    @Inject
    lateinit var gameLaunchTaskHandler: GameLaunchTaskHandler

    @Inject
    lateinit var gameLauncher: GameLauncher

    /** From when the game is asked for until it opens. */
    private var loading by mutableStateOf(true)
    private var launched = false

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        setContent { AppTheme { Waiting() } }
        // Started again if it was left before the game opened: nothing else would close this screen.
        launched = savedInstanceState?.getBoolean(STATE_LAUNCHED) == true
        if (!launched) {
            val gameId = intent.data?.lastPathSegment?.toIntOrNull()
            if (gameId == null) {
                // A broken shortcut or link.
                displayErrorMessage()
                return
            }

            lifecycleScope.launch {
                try {
                    loadGame(gameId)
                } catch (e: CancellationException) {
                    throw e
                } catch (e: Throwable) {
                    displayErrorMessage()
                }
            }
        }
    }

    /** Over the home screen or the app the game was opened from. */
    @Composable
    private fun Waiting() {
        val wait by GameLaunchWait.current.collectAsState()
        val isLong = isLong(loading)
        BackHandler { wait?.onCancel?.invoke() ?: finish() }
        val now = wait
        if (!loading || !isLong) return
        if (now != null) {
            val progress by now.progress.collectAsState(null)
            LoadingLayer(now.message, stringResource(now.action), now.onAction, progress)
        } else {
            LoadingLayer(stringResource(R.string.game_loading_preparing_game))
        }
    }

    private suspend fun loadGame(gameId: Int) {
        val game =
            retrogradeDatabase.gameDao().selectById(gameId)
                ?: throw IllegalArgumentException("Game not found: $gameId")

        delay(animationDuration().toLong())

        val gameLaunchSuccessful =
            gameLauncher.launchGameAsync(
                this,
                game,
                true,
                TVHelper.isTV(applicationContext),
                onAborted = { if (!isFinishing) finish() },
            )

        if (!gameLaunchSuccessful) {
            finish()
        }
    }

    private fun displayErrorMessage() {
        loading = false
        displayErrorDialog(R.string.game_loader_error_load_game, R.string.ok) { finish() }
    }

    // NeoBandit: the game screen's result through the activity result API (was onActivityResult).
    private val gameActivityLauncher =
        registerForActivityResult(ActivityResultContracts.StartActivityForResult()) { result ->
            onGameFinished(result.resultCode, result.data)
        }

    override fun launchGameActivity(intent: Intent) {
        launched = true
        gameActivityLauncher.launch(intent)
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        outState.putBoolean(STATE_LAUNCHED, launched)
    }

    override fun onStop() {
        super.onStop()
        // Only once the game covers it: what's behind would be seen for a moment.
        if (launched) loading = false
    }

    private fun onGameFinished(
        resultCode: Int,
        data: Intent?,
    ) {
        loading = false
        val isLeanback = data?.extras?.getBoolean(BaseGameActivity.PLAY_GAME_RESULT_LEANBACK) == true

        GlobalScope.safeLaunch {
            if (isLeanback) {
                ChannelUpdateWork.enqueue(applicationContext)
            }
            gameLaunchTaskHandler.handleGameFinish(false, this@ExternalGameLauncherActivity, resultCode, data)
            finish()
        }
    }

    private companion object {
        const val STATE_LAUNCHED = "launched"
    }
}
