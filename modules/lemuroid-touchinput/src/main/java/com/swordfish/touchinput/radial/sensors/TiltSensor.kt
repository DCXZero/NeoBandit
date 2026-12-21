package com.swordfish.touchinput.radial.sensors

import android.content.Context
import android.hardware.Sensor
import android.hardware.SensorEvent
import android.hardware.SensorEventListener
import android.hardware.SensorManager
import android.view.Surface
import android.view.WindowManager
import com.swordfish.lemuroid.common.kotlin.CustomDelegates
import com.swordfish.touchinput.nativelib.NativeTouch
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.filterNotNull

class TiltSensor(
    context: Context,
) : SensorEventListener {
    private val sensorManager = context.getSystemService(Context.SENSOR_SERVICE) as SensorManager
    private val primaryDisplay = (context.getSystemService(Context.WINDOW_SERVICE) as WindowManager).defaultDisplay

    /** The shared C++ rules: resting position, dead zone and sensitivity. */
    private val filter = NativeTouch.TiltFilter()

    private val tiltEvents = MutableStateFlow<FloatArray?>(null)

    private val rotationMatrix = FloatArray(9)
    private val remappedRotationMatrix = FloatArray(9)
    private val orientationAngles = FloatArray(3)

    var shouldRun: Boolean by CustomDelegates.onChangeObservable(false) { onRunStateChanged() }

    var isAllowedToRun: Boolean by CustomDelegates.onChangeObservable(false) { onRunStateChanged() }

    init {
        setSensitivity(0.5f)
    }

    fun getTiltEvents(): Flow<FloatArray> = tiltEvents.filterNotNull()

    private fun onRunStateChanged() {
        if (shouldRun && isAllowedToRun) {
            start()
        } else if (shouldRun && !isAllowedToRun) {
            pause()
        } else {
            stop()
        }
    }

    private fun start() {
        sensorManager.getDefaultSensor(Sensor.TYPE_GAME_ROTATION_VECTOR)?.also { magneticField ->
            sensorManager.registerListener(this, magneticField, SensorManager.SENSOR_DELAY_GAME)
        }
    }

    private fun pause() {
        sensorManager.unregisterListener(this)
        sendRestPosition()
    }

    private fun stop() {
        pause()
        filter.reset()
        sendRestPosition()
    }

    fun setSensitivity(sensitivity: Float) = filter.setSensitivity(sensitivity)

    /** Lemuroid-S: the resting position is measured again from the next readings. */
    fun recenter() {
        filter.reset()
        sendRestPosition()
    }

    /** Releases the shared C++ state: the sensor isn't used any more. */
    fun close() {
        shouldRun = false
        filter.close()
    }

    fun isAvailable(): Boolean = sensorManager.getDefaultSensor(Sensor.TYPE_GAME_ROTATION_VECTOR) != null

    override fun onAccuracyChanged(
        sensor: Sensor?,
        accuracy: Int,
    ) {
        // Do nothing here
    }

    override fun onSensorChanged(event: SensorEvent) {
        if (event.sensor.type == Sensor.TYPE_GAME_ROTATION_VECTOR) {
            onNewRotationVector(event.values)
        }
    }

    private fun sendRestPosition() {
        tiltEvents.value = floatArrayOf(0f, 0f)
    }

    private fun onNewRotationVector(rotationVector: FloatArray) {
        SensorManager.getRotationMatrixFromVector(rotationMatrix, rotationVector)

        val (xAxis, yAxis) = getAxisRemapForDisplayRotation()

        SensorManager.remapCoordinateSystem(rotationMatrix, xAxis, yAxis, remappedRotationMatrix)
        SensorManager.getOrientation(remappedRotationMatrix, orientationAngles)

        filter.onOrientation(orientationAngles[1], orientationAngles[2])?.let { (x, y) ->
            tiltEvents.value = floatArrayOf(x, y)
        }
    }

    private fun getAxisRemapForDisplayRotation(): Pair<Int, Int> =
        when (primaryDisplay.rotation) {
            Surface.ROTATION_0 -> SensorManager.AXIS_X to SensorManager.AXIS_Y
            Surface.ROTATION_90 -> SensorManager.AXIS_Y to SensorManager.AXIS_MINUS_X
            Surface.ROTATION_270 -> SensorManager.AXIS_MINUS_Y to SensorManager.AXIS_X
            Surface.ROTATION_180 -> SensorManager.AXIS_MINUS_X to SensorManager.AXIS_MINUS_Y
            else -> SensorManager.AXIS_X to SensorManager.AXIS_Y
        }
}
