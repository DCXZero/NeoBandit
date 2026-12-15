package com.swordfish.lemuroid.app.shared.rumble

import android.content.Context
import android.os.Build
import android.os.VibrationEffect
import android.os.Vibrator
import android.view.InputDevice
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.shared.input.InputDeviceManager
import com.swordfish.lemuroid.common.coroutines.safeCollect
import com.swordfish.lemuroid.lib.library.SystemCoreConfig
import com.swordfish.libretrodroid.RumbleEvent
import kotlinx.coroutines.DelicateCoroutinesApi
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.flow.flatMapLatest
import kotlinx.coroutines.flow.flowOn
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.flow.onCompletion
import kotlinx.coroutines.flow.onEach
import kotlinx.coroutines.flow.onStart
import kotlinx.coroutines.newSingleThreadContext
import kotlin.math.roundToInt

@OptIn(ExperimentalCoroutinesApi::class, DelicateCoroutinesApi::class)
class RumbleManager(
    applicationContext: Context,
    private val settingsManager: SettingsManager,
    private val inputDeviceManager: InputDeviceManager,
) {
    private val deviceVibrator = applicationContext.getSystemService(Context.VIBRATOR_SERVICE) as Vibrator
    private val rumbleContext = newSingleThreadContext("Rumble")

    suspend fun collectAndProcessRumbleEvents(
        systemCoreConfig: SystemCoreConfig,
        rumbleEventsObservable: Flow<RumbleEvent>,
    ) {
        val enableRumble = settingsManager.enableRumble()
        val rumbleSupported = systemCoreConfig.rumbleSupported

        if (!enableRumble || !rumbleSupported) {
            return
        }

        combine(
            inputDeviceManager.getEnabledInputsObservable(),
            inputDeviceManager.getGamePadsPortMapperObservable(),
        ) { pads, ports -> getVibrators(pads, ports) }
            .flatMapLatest { vibrators ->
                rumbleEventsObservable
                    .onEach { kotlin.runCatching { vibrate(vibrators[it.port], it) } }
                    .onStart { stopAllVibrators(vibrators.values) }
                    .onCompletion { stopAllVibrators(vibrators.values) }
                    .flowOn(rumbleContext)
            }.safeCollect { }
    }

    private fun stopAllVibrators(vibrators: Collection<Vibrator?>) {
        vibrators.forEach {
            kotlin.runCatching { it?.cancel() }
        }
    }

    /**
     * Lemuroid-S: with controllers connected, each player's controller vibrates (if it can) and never the
     * phone, which isn't being held then; with none, the phone vibrates. TVs have no vibrator.
     */
    private fun getVibrators(
        gamePads: List<InputDevice>,
        ports: (InputDevice?) -> Int?,
    ): Map<Int, Vibrator?> {
        if (gamePads.isEmpty()) return mapOf(0 to deviceVibrator.takeIf { it.canVibrate() })
        // By player (port), as the core tells rumble: a TV remote plays as player 1 too, so the
        // first controller that can vibrate wins that port.
        return gamePads
            .mapNotNull { pad -> ports(pad)?.let { port -> port to pad.vibrator.takeIf { it.canVibrate() } } }
            .groupBy({ it.first }, { it.second })
            .mapValues { (_, vibrators) -> vibrators.firstOrNull { it != null } }
    }

    private fun Vibrator.canVibrate() = runCatching { hasVibrator() }.getOrDefault(false)

    private fun vibrate(
        vibrator: Vibrator?,
        rumbleEvent: RumbleEvent,
    ) {
        if (vibrator == null) return

        vibrator.cancel()

        val amplitude = computeAmplitude(rumbleEvent)

        if (amplitude == 0) return

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P && vibrator.hasAmplitudeControl()) {
            vibrator.vibrate(VibrationEffect.createOneShot(MAX_RUMBLE_DURATION_MS, amplitude))
        } else if (amplitude > LEGACY_MIN_RUMBLE_STRENGTH) {
            vibrator.vibrate(MAX_RUMBLE_DURATION_MS)
        }
    }

    private fun computeAmplitude(rumbleEvent: RumbleEvent): Int {
        val strength = rumbleEvent.strengthStrong * 0.66f + rumbleEvent.strengthWeak * 0.33f
        return (DEFAULT_RUMBLE_STRENGTH * (strength) * 255).roundToInt()
    }

    companion object {
        const val MAX_RUMBLE_DURATION_MS = 1000L
        const val DEFAULT_RUMBLE_STRENGTH = 0.5f
        const val LEGACY_MIN_RUMBLE_STRENGTH = 100
    }
}
