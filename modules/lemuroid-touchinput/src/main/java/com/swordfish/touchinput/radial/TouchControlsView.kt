package com.swordfish.touchinput.radial

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View
import com.swordfish.touchinput.nativelib.NativeTouch
import com.swordfish.touchinput.nativelib.NativeTouch.Controls
import com.swordfish.touchinput.radial.sensors.TiltState
import com.swordfish.touchinput.radial.settings.TouchControllerID
import com.swordfish.touchinput.radial.settings.TouchControllerSettingsManager

/** What the touch controls look like and where they go. [TouchControlsView.config] takes it. */
data class TouchControlsConfig(
    val controller: TouchControllerID,
    val settings: TouchControllerSettingsManager.Settings,
    val landscape: Boolean,
    /** false: a gamepad plays; the game takes the whole screen. */
    val visible: Boolean,
    /** In landscape: over the game, else beside it (DS, 3DS). */
    val overGame: Boolean,
    /** In landscape beside the game: the most of the width each side takes. */
    val sideMaxFraction: Float?,
    /** The game picture's width / height, 0: not known yet. */
    val aspectRatio: Float,
    /** The camera cutout above the game, in pixels. */
    val topInset: Int,
    val fastForwardButton: Boolean,
    val turboButton: Boolean,
    val keypadButton: Boolean,
    /** The number keypad's labels while it's shown. */
    val keypad: List<String>?,
    /** What each of the game's 16 buttons sends (-1: nothing). */
    val remaps: List<Int>,
)

/** Where the touch controls' input goes. Called on the UI thread. */
interface TouchControlsListener {
    /** The game's buttons (a bit each) the app handles itself right now, for turbo. */
    val appButtons: Int

    /** Everything held for the game. Sticks: -1..1, y down. */
    fun onPad(
        buttons: Int,
        leftX: Float,
        leftY: Float,
        rightX: Float,
        rightY: Float,
    )

    /** One of the app's own buttons, or of [appButtons] (see TouchButtons). */
    fun onAppButton(
        button: Int,
        pressed: Boolean,
    )

    /** A finger on the game itself, in this view's pixels. */
    fun onScreenTouch(
        x: Float,
        y: Float,
    )

    fun onScreenRelease()
}

/**
 * Lemuroid-S: the on-screen controls. The rules, sizes and look are shared C++ (native/shared/src/touch);
 * this view passes touches on and draws the shapes it gets back.
 *
 * Touches come through [handleTouch], called by the activity before anything else sees them, and the
 * buttons reach the emulator before that call returns. The controls have their own layer over the
 * game: they're only drawn again when something on them changes, and screenshots of the game don't
 * have them.
 */
@SuppressLint("ViewConstructor")
class TouchControlsView(
    context: Context,
    private val listener: TouchControlsListener,
    /** Where the game picture goes, in this view's pixels, whenever it changes. */
    private val onViewport: (RectF) -> Unit,
) : View(context) {
    enum class Vibration { NONE, PRESS, PRESS_AND_RELEASE }

    private val controls = Controls()
    private val vibrator = TouchVibrator(context)
    private val painter = TouchShapePainter(context)
    private val windowPosition = IntArray(2)
    private var labels = emptyArray<String>()
    private var shapeFloats = FloatArray(INITIAL_SHAPES * TouchShapePainter.FLOATS)
    private var shapeInts = IntArray(INITIAL_SHAPES * TouchShapePainter.INTS)
    private var viewport = RectF()
    private var laidOut = false
    private var closed = false
    private var appButtons = 0
    private var screenTouched = false

    /** The fingers on screen came down here (else the gesture is someone else's until it ends). */
    private var inGesture = false

    var vibration = Vibration.NONE

    /** null: not known yet, nothing is shown. */
    var config: TouchControlsConfig? = null
        set(value) {
            if (field == value) return
            field = value
            layOut()
        }

    var tilt = TiltState()
        set(value) {
            if (field == value) return
            field = value
            updateAppButtons()
            controls.setTilt(value.buttons, value.dpad, value.stick, value.x, value.y)
            applyChanges()
        }

    /** Buttons with turbo on, a bit each: they get a halo. */
    var turboButtons = 0
        set(value) {
            if (field == value) return
            field = value
            invalidate()
        }

    /** Switches that are on (fast-forward, the keypad), a bit each. */
    var activeButtons = 0
        set(value) {
            if (field == value) return
            field = value
            invalidate()
        }

    override fun onSizeChanged(
        width: Int,
        height: Int,
        oldWidth: Int,
        oldHeight: Int,
    ) {
        super.onSizeChanged(width, height, oldWidth, oldHeight)
        layOut()
    }

    private fun layOut() {
        val config = config ?: return
        if (width == 0 || height == 0 || closed) return
        val settings = config.settings
        val values =
            floatArrayOf(
                width.toFloat(),
                height.toFloat(),
                resources.displayMetrics.density,
                config.topInset.toFloat(),
                config.sideMaxFraction ?: 0f,
                config.aspectRatio,
                settings.scale,
                settings.rotation,
                settings.marginX,
                settings.marginY,
                settings.opacity,
            )
        val flags =
            listOf(
                config.landscape,
                config.visible,
                config.overGame,
                config.fastForwardButton,
                config.turboButton,
                config.keypadButton,
            ).foldIndexed(0) { bit, all, on -> if (on) all or (1 shl bit) else all }
        val place =
            controls.layOut(
                config.controller.name,
                values,
                flags,
                config.remaps.toIntArray(),
                config.keypad?.toTypedArray(),
            )
        // Before anything else: it's only there until the next call.
        applyChanges()
        labels = controls.labels()
        painter.clear()
        laidOut = place != null
        if (place == null) return
        val newViewport = RectF(place[0], place[1], place[2], place[3])
        if (newViewport != viewport) {
            viewport = newViewport
            onViewport(RectF(newViewport))
        }
    }

    /**
     * A touch of the window, before the views get it. true: it's the controls' or the game's (all of
     * them, once the game is on screen).
     */
    fun handleTouch(event: MotionEvent): Boolean {
        val action = event.actionMasked
        val index = event.actionIndex
        if (action == MotionEvent.ACTION_DOWN) inGesture = laidOut && !closed && isShown
        if (!inGesture || closed) return false
        if (action == MotionEvent.ACTION_DOWN) {
            // Every sample as it comes, instead of once per frame.
            requestUnbufferedDispatch(event)
            getLocationInWindow(windowPosition)
            // A new gesture starts clean, whatever happened to the last one.
            release()
        }
        updateAppButtons()
        when (action) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                touch(Controls.DOWN, event, index)
            }

            MotionEvent.ACTION_MOVE -> {
                for (i in 0 until event.pointerCount) touch(Controls.MOVE, event, i)
            }

            MotionEvent.ACTION_POINTER_UP -> {
                touch(Controls.UP, event, index)
            }

            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                release()
            }

            else -> {
                return false
            }
        }
        return true
    }

    private fun updateAppButtons() {
        val buttons = listener.appButtons
        if (buttons == appButtons) return
        appButtons = buttons
        controls.setAppButtons(buttons)
    }

    private fun touch(
        action: Int,
        event: MotionEvent,
        index: Int,
    ) {
        val x = event.getX(index) - windowPosition[0]
        val y = event.getY(index) - windowPosition[1]
        controls.touch(action, event.getPointerId(index), x, y, event.eventTime)
        applyChanges()
    }

    /** Lets go of everything (the game is paused: the fingers' releases won't come here). */
    fun release() {
        controls.touch(Controls.CANCEL)
        applyChanges()
    }

    /** Passes on what the last call to [controls] changed. The game's input goes first. */
    private fun applyChanges() {
        if (closed) return
        with(controls) {
            if (padChanged) listener.onPad(padButtons, leftX, leftY, rightX, rightY)
            if (screenTouched) {
                listener.onScreenTouch(screenX, screenY)
            } else if (this@TouchControlsView.screenTouched) {
                listener.onScreenRelease()
            }
            this@TouchControlsView.screenTouched = screenTouched
            if (lookChanged) invalidate()
            if (pressFeedback && vibration != Vibration.NONE) vibrator.press()
            if (releaseFeedback && vibration == Vibration.PRESS_AND_RELEASE) vibrator.release()
        }
        // Copied: what the app does with them can come back here.
        val pressed = controls.appPressed
        val released = controls.appReleased
        forEachButton(released) { listener.onAppButton(it, false) }
        forEachButton(pressed) { listener.onAppButton(it, true) }
    }

    private inline fun forEachButton(
        buttons: Int,
        action: (Int) -> Unit,
    ) {
        var left = buttons
        while (left != 0) {
            val button = left.countTrailingZeroBits()
            left = left and (left - 1)
            action(button)
        }
    }

    override fun onDraw(canvas: Canvas) {
        if (!laidOut || closed) return
        var count = controls.draw(turboButtons, activeButtons, shapeFloats, shapeInts)
        if (count * TouchShapePainter.INTS > shapeInts.size) {
            shapeFloats = FloatArray(count * TouchShapePainter.FLOATS)
            shapeInts = IntArray(count * TouchShapePainter.INTS)
            count = controls.draw(turboButtons, activeButtons, shapeFloats, shapeInts)
        }
        painter.draw(canvas, count, shapeFloats, shapeInts, labels)
    }

    // Everything drawn here is see-through but never overlaps itself in a way that needs a layer.
    override fun hasOverlappingRendering() = false

    /** The game screen is gone: nothing can be used any more. */
    fun close() {
        if (closed) return
        release()
        closed = true
        controls.close()
        vibrator.close()
    }

    private companion object {
        const val INITIAL_SHAPES = 128
    }
}
