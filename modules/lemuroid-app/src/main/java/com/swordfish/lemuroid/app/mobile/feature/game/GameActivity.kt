package com.swordfish.lemuroid.app.mobile.feature.game

import android.os.Bundle
import android.view.MotionEvent
import androidx.compose.runtime.Composable
import com.swordfish.lemuroid.app.mobile.feature.gamemenu.GameMenuActivity
import com.swordfish.lemuroid.app.shared.game.BaseGameActivity
import com.swordfish.lemuroid.app.shared.game.BaseGameScreenViewModel
import com.swordfish.lemuroid.app.shared.settings.OrientationSettings
import com.swordfish.touchinput.radial.TouchControlsView

class GameActivity : BaseGameActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        applyOrientationSetting()
    }

    private var touchControls: TouchControlsView? = null

    @Composable
    override fun GameScreen(viewModel: BaseGameScreenViewModel) {
        MobileGameScreen(viewModel, onTouchControls = { touchControls = it })
    }

    /**
     * Lemuroid-S: touches go to the touch controls before anything else on screen, so they reach the
     * game sooner. Nothing else in this window takes touches (menus and dialogs have their own).
     */
    override fun dispatchTouchEvent(event: MotionEvent): Boolean =
        touchControls?.handleTouch(event) == true || super.dispatchTouchEvent(event)

    override fun onPause() {
        // The fingers' releases go to what comes on top: nothing may stay pressed.
        touchControls?.release()
        super.onPause()
    }

    override fun getDialogClass() = GameMenuActivity::class.java

    /** Lemuroid-S: in-game "Screen orientation"; works even when Android's auto-rotate is locked. */
    override fun applyOrientationSetting() {
        requestedOrientation = OrientationSettings.gameOrientation(this)
    }
}
