package com.swordfish.lemuroid.app.mobile.feature.settings.bios

import androidx.lifecycle.ViewModel
import androidx.lifecycle.ViewModelProvider
import androidx.lifecycle.viewModelScope
import com.swordfish.lemuroid.lib.bios.BiosCheck
import com.swordfish.lemuroid.lib.bios.BiosManager
import com.swordfish.lemuroid.lib.bios.NeededBios
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.SharingStarted
import kotlinx.coroutines.flow.flow
import kotlinx.coroutines.flow.stateIn
import kotlinx.coroutines.launch
import javax.inject.Inject

class BiosSettingsViewModel(
    private val biosManager: BiosManager,
    private val biosCheck: BiosCheck,
) : ViewModel() {
    class Factory
        @Inject
        constructor(
            private val biosManager: BiosManager,
            private val biosCheck: BiosCheck,
        ) : ViewModelProvider.Factory {
            override fun <T : ViewModel> create(modelClass: Class<T>): T =
                BiosSettingsViewModel(biosManager, biosCheck) as T
        }

    val files =
        flow { emit(biosManager.listed()) }
            .stateIn(
                viewModelScope,
                SharingStarted.Lazily,
                emptyList<BiosManager.Listed>(),
            )

    /** What the last check found; null when there's nothing to show. */
    val needed = MutableStateFlow<List<NeededBios>?>(null)
    val checking = MutableStateFlow(false)

    fun check() {
        if (checking.value) return
        checking.value = true
        viewModelScope.launch {
            try {
                needed.value = biosCheck.neededFiles()
            } finally {
                checking.value = false
            }
        }
    }
}
