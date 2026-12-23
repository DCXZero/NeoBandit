package com.swordfish.lemuroid.app.mobile.feature.settings.savesync

import android.app.Activity
import android.app.Application
import android.content.Context
import androidx.lifecycle.ViewModel
import androidx.lifecycle.ViewModelProvider
import androidx.lifecycle.viewModelScope
import com.swordfish.lemuroid.app.shared.library.PendingOperationsMonitor
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.savesync.SaveSyncManager
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.launch

class SaveSyncSettingsViewModel(
    private val application: Application,
    private val saveSyncManager: SaveSyncManager,
) : ViewModel() {
    class Factory(
        private val application: Application,
        private val saveSyncManager: SaveSyncManager,
    ) : ViewModelProvider.Factory {
        override fun <T : ViewModel> create(modelClass: Class<T>): T =
            SaveSyncSettingsViewModel(application, saveSyncManager) as T
    }

    val saveSyncInProgress = PendingOperationsMonitor(getContext()).anySaveOperationInProgress()

    data class State(
        val isConfigured: Boolean = false,
        val configInfo: String = "",
        val savesSpace: String = "",
        val lastSyncInfo: String = "",
        /** Each core whose states can be synced: its name, and the one shown. */
        val lightStates: List<Pair<String, String>> = emptyList(),
        val heavyStates: List<Pair<String, String>> = emptyList(),
        val provider: String = "",
        val settingsActivity: Class<out Activity>? = null,
    )

    private val state = MutableStateFlow(State())
    val uiState: StateFlow<State> = state

    init {
        refresh()
    }

    /** NeoBandit: re-reads everything, e.g. when coming back from the Google sign-in screen. */
    fun refresh() {
        viewModelScope.launch(Dispatchers.IO) { state.value = buildState() }
    }

    private fun buildState(): State =
        State(
            saveSyncManager.isConfigured(),
            saveSyncManager.getConfigInfo(),
            saveSyncManager.computeSavesSpace(),
            saveSyncManager.getLastSyncInfo(),
            computeStates(heavy = false),
            computeStates(heavy = true),
            saveSyncManager.getProvider(),
            saveSyncManager.getSettingsActivity(),
        )

    private fun computeStates(heavy: Boolean): List<Pair<String, String>> {
        val context = getContext()
        return GameSystem
            .coresWithStates(heavy)
            .map { it.coreName to saveSyncManager.getDisplayNameForCore(context, it) }
    }

    private fun getContext(): Context = application.applicationContext
}
