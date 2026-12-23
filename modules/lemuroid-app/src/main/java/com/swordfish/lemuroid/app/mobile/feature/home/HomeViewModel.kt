package com.swordfish.lemuroid.app.mobile.feature.home

import android.Manifest
import android.content.Context
import android.content.pm.PackageManager
import android.os.Build
import androidx.core.content.ContextCompat
import androidx.lifecycle.ViewModel
import androidx.lifecycle.ViewModelProvider
import androidx.lifecycle.viewModelScope
import com.swordfish.lemuroid.app.shared.library.PendingOperationsMonitor
import com.swordfish.lemuroid.app.shared.settings.StorageFrameworkPickerLauncher
import com.swordfish.lemuroid.common.coroutines.combine
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import com.swordfish.lemuroid.lib.library.db.dao.GameIdScore
import com.swordfish.lemuroid.lib.library.db.entity.Game
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.FlowPreview
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.flow.debounce
import kotlinx.coroutines.flow.flowOn
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.launch
import java.util.TimeZone
import kotlin.math.ln
import kotlin.math.pow
import kotlin.random.Random

@OptIn(FlowPreview::class)
class HomeViewModel(
    private val appContext: Context,
    retrogradeDb: RetrogradeDatabase,
) : ViewModel() {
    companion object {
        const val CAROUSEL_MAX_ITEMS = 10
        private const val DAY_MILLIS = 24 * 60 * 60 * 1000L

        /** Games without a score count as fairly obscure. */
        private const val UNKNOWN_SCORE = 30

        /** Every this many points of score doubles a game's chance (90 vs 50: 9 times as likely). */
        private const val SCORE_DOUBLING = 12.5
        const val DEBOUNCE_TIME = 100L
    }

    class Factory(
        val appContext: Context,
        val retrogradeDb: RetrogradeDatabase,
    ) : ViewModelProvider.Factory {
        override fun <T : ViewModel> create(modelClass: Class<T>): T = HomeViewModel(appContext, retrogradeDb) as T
    }

    data class UIState(
        val favoritesGames: List<Game> = emptyList(),
        val recentGames: List<Game> = emptyList(),
        val frequentGames: List<Game> = emptyList(),
        val discoveryGames: List<Game> = emptyList(),
        val indexInProgress: Boolean = true,
        val showNoNotificationPermissionCard: Boolean = false,
        val showNoGamesCard: Boolean = false,
    )

    private val notificationsPermissionEnabledState = MutableStateFlow(true)
    private val uiStates = MutableStateFlow(UIState())

    // NeoBandit: a StateFlow, so the screen starts from the rows already loaded (no empty frame).
    fun getViewStates(): StateFlow<UIState> = uiStates

    fun changeLocalStorageFolder(context: Context) {
        StorageFrameworkPickerLauncher.pickFolder(context)
    }

    fun updatePermissions(context: Context) {
        notificationsPermissionEnabledState.value = isNotificationsPermissionGranted(context)
    }

    private fun isNotificationsPermissionGranted(context: Context): Boolean {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) {
            return true
        }

        val permissionResult =
            ContextCompat.checkSelfPermission(
                context,
                Manifest.permission.POST_NOTIFICATIONS,
            )

        return permissionResult == PackageManager.PERMISSION_GRANTED
    }

    private fun buildViewState(
        favoritesGames: List<Game>,
        recentGames: List<Game>,
        frequentGames: List<Game>,
        discoveryGames: List<Game>,
        indexInProgress: Boolean,
        notificationsPermissionEnabled: Boolean,
    ): UIState {
        val noGames = recentGames.isEmpty() && favoritesGames.isEmpty() && discoveryGames.isEmpty()

        return UIState(
            favoritesGames = favoritesGames,
            recentGames = recentGames,
            frequentGames = frequentGames,
            discoveryGames = discoveryGames,
            indexInProgress = indexInProgress,
            showNoNotificationPermissionCard = !notificationsPermissionEnabled,
            showNoGamesCard = noGames,
        )
    }

    init {
        viewModelScope.launch {
            val uiStatesFlow =
                combine(
                    favoritesGames(retrogradeDb),
                    recentGames(retrogradeDb),
                    retrogradeDb.gameDao().selectFirstMostPlayed(CAROUSEL_MAX_ITEMS),
                    discoveryGames(retrogradeDb),
                    indexingInProgress(appContext),
                    notificationsPermissionEnabledState,
                    ::buildViewState,
                )

            uiStatesFlow
                .debounce(DEBOUNCE_TIME)
                .flowOn(Dispatchers.IO)
                .collect { uiStates.value = it }
        }
    }

    private fun indexingInProgress(appContext: Context) =
        PendingOperationsMonitor(appContext).anyLibraryOperationInProgress()

    /**
     * NeoBandit: games never played, in a weighted order shuffled once a day: acclaimed games
     * (by their score) come first more often, and the order stays put during the day while the
     * library changes (a game played or a cover downloaded).
     */
    private fun discoveryGames(retrogradeDb: RetrogradeDatabase): Flow<List<Game>> =
        retrogradeDb.gameDao().selectNotPlayedScores().map { games ->
            val day = localDay()
            val picked =
                games
                    .sortedByDescending { discoveryKey(it, day) }
                    .take(CAROUSEL_MAX_ITEMS)
                    .map { it.id }
            val byId = retrogradeDb.gameDao().selectByIds(picked).associateBy { it.id }
            picked.mapNotNull { byId[it] }
        }

    /**
     * A weighted random key (Efraimidis-Spirakis): the highest keys win, and a game with twice the
     * weight is about twice as likely to be picked. Each game's random number depends only on the
     * day and its id, so adding or playing other games doesn't reshuffle it.
     */
    private fun discoveryKey(
        game: GameIdScore,
        day: Long,
    ): Double {
        val score = game.score ?: UNKNOWN_SCORE
        val weight = 2.0.pow((score - 50) / SCORE_DOUBLING)
        val random = Random(day * 1_000_003L + game.id).nextDouble().coerceAtLeast(Double.MIN_VALUE)
        return ln(random) / weight
    }

    /** Today's number in the phone's time zone, so the order changes at local midnight. */
    private fun localDay(): Long {
        val now = System.currentTimeMillis()
        return (now + TimeZone.getDefault().getOffset(now)) / DAY_MILLIS
    }

    private fun recentGames(retrogradeDb: RetrogradeDatabase) =
        retrogradeDb.gameDao().selectFirstRecents(CAROUSEL_MAX_ITEMS)

    private fun favoritesGames(retrogradeDb: RetrogradeDatabase) =
        retrogradeDb.gameDao().selectFirstFavorites(CAROUSEL_MAX_ITEMS)
}
