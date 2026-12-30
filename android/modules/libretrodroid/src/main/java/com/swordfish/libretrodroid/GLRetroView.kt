/*
 *     Copyright (C) 2022  Filippo Scognamiglio
 *
 *     This program is free software: you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation, either version 3 of the License, or
 *     (at your option) any later version.
 *
 *     This program is distributed in the hope that it will be useful,
 *     but WITHOUT ANY WARRANTY; without even the implied warranty of
 *     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *     GNU General Public License for more details.
 *
 *     You should have received a copy of the GNU General Public License
 *     along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

package com.swordfish.libretrodroid

import android.app.ActivityManager
import android.content.Context
import android.graphics.PointF
import android.graphics.RectF
import android.hardware.display.DisplayManager
import android.os.Handler
import android.os.Looper
import android.opengl.GLSurfaceView
import android.util.Log
import android.view.Display
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.SurfaceHolder
import android.view.WindowManager
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleObserver
import androidx.lifecycle.LifecycleOwner
import androidx.lifecycle.OnLifecycleEvent
import androidx.lifecycle.coroutineScope
import com.swordfish.libretrodroid.gamepad.GamepadsManager
import kotlinx.coroutines.GlobalScope
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.launch
import java.util.Locale
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import javax.microedition.khronos.egl.EGL10
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.egl.EGLDisplay
import javax.microedition.khronos.egl.EGLSurface
import javax.microedition.khronos.opengles.GL10
import kotlin.properties.Delegates

class GLRetroView(
    context: Context,
    private val data: GLRetroViewData,
) : GLSurfaceView(context), LifecycleObserver {

    var audioEnabled: Boolean by Delegates.observable(true) { _, _, value ->
        LibretroDroid.setAudioEnabled(value)
    }

    /** Output volume, from 0.0 (silent) to 1.0 (full). */
    var audioVolume: Float by Delegates.observable(1.0f) { _, _, value ->
        LibretroDroid.setAudioVolume(value)
    }

    /**
     * NeoBandit framerate counter: [total frames run by the core, total new pictures shown,
     * the core's normal framerate in thousandths of a frame per second].
     */
    fun getFrameCounters(): LongArray = LibretroDroid.getFrameCounters()

    var frameSpeed: Int by Delegates.observable(1) { _, _, value ->
        LibretroDroid.setFrameSpeed(value)
    }

    /** NeoBandit: 30 fps mode (see [GLRetroViewData.halfFrameRate]). */
    var halfFrameRate: Boolean by Delegates.observable(data.halfFrameRate) { _, _, value ->
        LibretroDroid.setHalfFrameRate(value)
    }

    private val displayManager by lazy {
        context.getSystemService(Context.DISPLAY_SERVICE) as DisplayManager
    }

    /**
     * NeoBandit: the display can switch refresh rate while playing (the app asks for 60 or 30 Hz
     * on phones with faster screens): the game's frame pacing follows the rate actually in use.
     */
    private val displayListener =
        object : DisplayManager.DisplayListener {
            override fun onDisplayAdded(displayId: Int) {}

            override fun onDisplayRemoved(displayId: Int) {}

            override fun onDisplayChanged(displayId: Int) {
                if (displayId != Display.DEFAULT_DISPLAY) return
                catchExceptions { LibretroDroid.setScreenRefreshRate(getDefaultRefreshRate()) }
            }
        }

    var shader: ShaderConfig by Delegates.observable(data.shader) { _, _, value ->
        // On the GL thread: the renderer reads the shader config while drawing.
        queueEvent { catchExceptions { LibretroDroid.setShaderConfig(buildShader(value)) } }
    }

    var viewport: RectF by Delegates.observable(RectF(0f, 0f, 1f, 1f)) { _, _, value ->
        runOnEmulationThread(true) {
            LibretroDroid.setViewport(value.left, value.top, value.width(), value.height())
        }
    }

    var viewportAlignment: ViewportAlignment by Delegates.observable(ViewportAlignment.CENTER) { _, _, value ->
        queueEvent { catchExceptions { LibretroDroid.setViewportAlignment(value.value) } }
    }

    private val openGLESVersion: Int

    /** NeoBandit: the screen is Vulkan's. Until a core that only has OpenGL asks for it (see [useOpenGl]). */
    @Volatile
    private var isVulkanScreen = data.vulkan

    private var isGameLoaded = false

    // Set on the main thread or the drawing one, and read by the other.
    @Volatile
    private var isEmulationReady = false

    @Volatile
    private var isAborted = false

    private val retroGLEventsSubject = MutableSharedFlow<GLRetroEvents>(1)
    private val retroGLIssuesErrors = MutableSharedFlow<Int>(1)

    private val rumbleEventsSubject = MutableSharedFlow<RumbleEvent>()

    private var lifecycle: Lifecycle? = null

    init {
        openGLESVersion = getGLESVersion(context)
        preserveEGLContextOnPause = true
        setEGLContextClientVersion(openGLESVersion)
        if (isVulkanScreen) {
            setEGLConfigChooser(VulkanConfigChooser())
            setEGLWindowSurfaceFactory(VulkanSurfaceFactory())
        }
        setRenderer(Renderer())
        keepScreenOn = true
    }

    @OnLifecycleEvent(Lifecycle.Event.ON_CREATE)
    fun onCreate(lifecycleOwner: LifecycleOwner) = catchExceptions {
        lifecycle = lifecycleOwner.lifecycle
        LibretroDroid.initSaf(context.applicationContext)
        LibretroDroid.useVulkan(data.vulkan)
        LibretroDroid.create(
            openGLESVersion,
            data.coreFilePath,
            data.systemDirectory,
            data.savesDirectory,
            data.variables,
            buildShader(data.shader),
            getDefaultRefreshRate(),
            data.preferLowLatencyAudio,
            // NeoBandit: also for saves in a saf:// folder, which only the VFS can open.
            (data.gameVirtualFiles.isNotEmpty() && data.gameSupportsVirtualFileSystem) ||
                data.savesDirectory.startsWith("saf://"),
            data.enableMicrophone,
            data.skipDuplicateFrames,
            data.immersiveMode,
            getDeviceLanguage()
        )
        LibretroDroid.setRumbleEnabled(data.rumbleEventsEnabled)
        LibretroDroid.setViewportAlignment(data.viewportAlignment.value)
        LibretroDroid.setHalfFrameRate(data.halfFrameRate)
        displayManager.registerDisplayListener(displayListener, Handler(Looper.getMainLooper()))
    }

    @OnLifecycleEvent(Lifecycle.Event.ON_DESTROY)
    fun onDestroy() {
        // Also after an error (isAborted): the native side must still free the core and its memory.
        displayManager.unregisterDisplayListener(displayListener)
        lifecycle = null
        try {
            LibretroDroid.destroy()
        } catch (e: Exception) {
            Log.e(TAG_LOG, "Error destroying GLRetroView", e)
        }
    }

    private fun getDeviceLanguage() = Locale.getDefault().toLanguageTag()

    private fun getDefaultRefreshRate(): Float {
        return (context.getSystemService(Context.WINDOW_SERVICE) as WindowManager).defaultDisplay.refreshRate
    }

    /**
     * NeoBandit: button remaps for this game, like RetroArch's remap files: for each port, the button
     * (Android key code) to send instead of each remapped one, or null to send nothing. Buttons not
     * listed are sent as they are. Applied to every input (controllers, touch controls, turbo).
     */
    var buttonRemaps: Map<Int, Map<Int, Int?>> = emptyMap()
        set(value) {
            field = value
            // Buttons held through the old remaps are let go, or they'd stay pressed.
            val held = synchronized(remappedHeld) { remappedHeld.keys.toList().also { remappedHeld.clear() } }
            held.forEach { (port, target) -> queueEvent { LibretroDroid.onKeyEvent(port, KeyEvent.ACTION_UP, target) } }
        }

    /** Remapped buttons held, per (port, target key): which pressed buttons hold each target down. */
    private val remappedHeld = HashMap<Pair<Int, Int>, MutableSet<Int>>()

    fun sendKeyEvent(action: Int, keyCode: Int, port: Int = 0) {
        val remap = buttonRemaps[port]
        if (remap == null) {
            queueEvent { LibretroDroid.onKeyEvent(port, action, keyCode) }
            return
        }
        // A button that isn't remapped presses itself (and is counted, since a remapped one can
        // press it too).
        val target = if (remap.containsKey(keyCode)) remap[keyCode] ?: return else keyCode
        // Two buttons can press the same one: it's pressed while either is held, and only released
        // when both are (key repeats don't count twice).
        synchronized(remappedHeld) {
            val holders = remappedHeld.getOrPut(port to target) { HashSet() }
            if (action == KeyEvent.ACTION_DOWN) {
                if (!holders.add(keyCode) || holders.size > 1) return
            } else {
                // A release nobody tracked (pressed before the remaps changed) still lets go.
                holders.remove(keyCode)
                if (holders.isNotEmpty()) return
            }
        }
        queueEvent { LibretroDroid.onKeyEvent(port, action, target) }
    }

    /** Sends a key as is, ignoring [buttonRemaps]: for fixed functions such as an on-screen keypad. */
    fun sendRawKeyEvent(action: Int, keyCode: Int, port: Int = 0) {
        queueEvent { LibretroDroid.onKeyEvent(port, action, keyCode) }
    }

    /** Sends a key to the core's keyboard callback ([keycode] and [character] are libretro values). */
    fun sendKeyboardEvent(down: Boolean, keycode: Int, character: Int = keycode) {
        queueEvent { LibretroDroid.onKeyboardEvent(down, keycode, character) }
    }

    fun sendMotionEvent(source: Int, xAxis: Float, yAxis: Float, port: Int = 0) {
        queueEvent { LibretroDroid.onMotionEvent(port, source, xAxis, yAxis) }
    }

    /**
     * NeoBandit: everything the on-screen controls hold right now: a bit per libretro button
     * (RETRO_DEVICE_ID_JOYPAD_*, remaps already applied) and both sticks (-1..1, y down). It goes
     * straight to the emulator without waiting for its thread, so the next frame has it.
     */
    fun setTouchPad(buttons: Int, leftX: Float, leftY: Float, rightX: Float, rightY: Float) {
        LibretroDroid.setTouchPad(buttons, leftX, leftY, rightX, rightY)
    }

    /** NeoBandit: a touch on the game's own touchscreen, in this view's pixels. */
    fun touchScreen(x: Float, y: Float) {
        val position = normalizeTouchCoordinates(x, y)
        LibretroDroid.onTouchEvent(position.x, position.y)
    }

    /** NeoBandit: the finger is off the game's touchscreen. */
    fun releaseScreen() {
        LibretroDroid.onTouchEvent(TOUCH_EVENT_OUTSIDE.x, TOUCH_EVENT_OUTSIDE.y)
    }

    override fun onTouchEvent(event: MotionEvent?): Boolean {
        val position = when (event?.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_MOVE -> {
                normalizeTouchCoordinates(event.x, event.y)
            }

            // A cancelled touch (taken by a system gesture) lets go of the screen too.
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                TOUCH_EVENT_OUTSIDE
            }

            else -> null
        }

        if (position != null) {
            LibretroDroid.onTouchEvent(position.x, position.y)
        }

        return true
    }

    private fun clamp(x: Float, min: Float, max: Float) = minOf(maxOf(x, min), max)

    private fun normalizeTouchCoordinates(x: Float, y: Float): PointF {
        val x = clamp(2f * x / width - 1f, -1f, +1f)
        val y = clamp(2f * y / height - 1f, -1f, +1f)
        return PointF(x, y)
    }

    /** NeoBandit: where the game's picture is in this view, from 0 to 1. */
    fun pictureBounds(): RectF = LibretroDroid.getPictureBounds().let { RectF(it[0], it[1], it[2], it[3]) }

    fun serializeState(useEmulationThread: Boolean = true): ByteArray {
        return runOnEmulationThread(useEmulationThread) {
            LibretroDroid.serializeState()
        }
    }

    fun setCheat(index: Int, enable: Boolean, code: String, useEmulationThread: Boolean = true) {
        runOnEmulationThread(useEmulationThread) {
            LibretroDroid.setCheat(index, enable, code)
        }
    }

    /**
     * NeoBandit: replaces the core's cheats with [codes], the cheats that are on, in one go on the
     * emulation thread (see LibretroDroid::setCheats: cheats that are off are never sent).
     */
    fun setCheats(codes: List<String>, useEmulationThread: Boolean = true) {
        runOnEmulationThread(useEmulationThread) {
            LibretroDroid.setCheats(codes.toTypedArray())
        }
    }

    /** NeoBandit: removes every cheat set with [setCheat] (in cores that support it). */
    fun resetCheat(useEmulationThread: Boolean = true) {
        runOnEmulationThread(useEmulationThread) {
            LibretroDroid.resetCheat()
        }
    }

    fun unserializeState(data: ByteArray, useEmulationThread: Boolean = true): Boolean {
        return runOnEmulationThread(useEmulationThread) {
            LibretroDroid.unserializeState(data)
        }
    }

    fun serializeSRAM(useEmulationThread: Boolean = true): ByteArray {
        return runOnEmulationThread(useEmulationThread) {
            LibretroDroid.serializeSRAM()
        }
    }

    fun unserializeSRAM(data: ByteArray, useEmulationThread: Boolean = true): Boolean {
        return runOnEmulationThread(useEmulationThread) {
            LibretroDroid.unserializeSRAM(data)
        }
    }

    fun reset(useEmulationThread: Boolean = true) = runOnEmulationThread(useEmulationThread) {
        LibretroDroid.reset()
    }

    fun getGLRetroEvents(): Flow<GLRetroEvents> {
        return retroGLEventsSubject
    }

    fun getGLRetroErrors(): Flow<Int> {
        return retroGLIssuesErrors
    }

    fun getRumbleEvents(): Flow<RumbleEvent> {
        return rumbleEventsSubject
    }

    fun getControllers(): Array<Array<Controller>> {
        return LibretroDroid.getControllers()
    }

    fun setControllerType(port: Int, type: Int) {
        // On the emulation thread, like every other call into the running core.
        queueEvent { LibretroDroid.setControllerType(port, type) }
    }

    /**
     * NeoBandit: the joypad buttons (libretro RETRO_DEVICE_ID_JOYPAD_* ids) the core says the loaded
     * game uses on the first port; empty when the core doesn't say.
     */
    fun getJoypadButtons(): IntArray = LibretroDroid.getJoypadButtons()

    private val displayAspectRatioState = MutableStateFlow(0f)

    /**
     * NeoBandit: the shape of the game picture (width / height), or 0 before the first frame. It
     * follows the game live (a core's widescreen option, for one).
     */
    val displayAspectRatio: StateFlow<Float> = displayAspectRatioState

    fun getVariables(): Array<Variable> {
        return LibretroDroid.getVariables()
    }

    fun updateVariables(vararg variables: Variable) {
        variables.forEach {
            LibretroDroid.updateVariable(it)
        }
    }

    fun getAvailableDisks(useEmulationThread: Boolean = true): Int {
        return runOnEmulationThread(useEmulationThread) { LibretroDroid.availableDisks() }
    }

    fun getCurrentDisk(useEmulationThread: Boolean = true): Int {
        return runOnEmulationThread(useEmulationThread) { LibretroDroid.currentDisk() }
    }

    fun changeDisk(index: Int, useEmulationThread: Boolean = true) {
        runOnEmulationThread(useEmulationThread) { LibretroDroid.changeDisk(index) }
    }

    private fun getGLESVersion(context: Context): Int {
        val activityManager = context.getSystemService(Context.ACTIVITY_SERVICE) as ActivityManager
        return if (activityManager.deviceConfigurationInfo.reqGlEsVersion >= 0x30000) {
            3
        } else {
            2
        }
    }

    override fun onKeyDown(keyCode: Int, event: KeyEvent?): Boolean {
        val mappedKey = GamepadsManager.getGamepadKeyEvent(keyCode)
        val port = (event?.device?.controllerNumber ?: 0) - 1

        if (event != null && port >= 0 && keyCode in GamepadsManager.GAMEPAD_KEYS) {
            sendKeyEvent(KeyEvent.ACTION_DOWN, mappedKey, port)
            return true
        }
        return super.onKeyDown(keyCode, event)
    }

    override fun onKeyUp(keyCode: Int, event: KeyEvent?): Boolean {
        val mappedKey = GamepadsManager.getGamepadKeyEvent(keyCode)
        val port = (event?.device?.controllerNumber ?: 0) - 1

        if (event != null && port >= 0 && keyCode in GamepadsManager.GAMEPAD_KEYS) {
            sendKeyEvent(KeyEvent.ACTION_UP, mappedKey, port)
            return true
        }
        return super.onKeyUp(keyCode, event)
    }

    override fun onGenericMotionEvent(event: MotionEvent?): Boolean {
        val port = (event?.device?.controllerNumber ?: 0) - 1
        if (port >= 0) {
            when (event?.source) {
                InputDevice.SOURCE_JOYSTICK -> {
                    sendMotionEvent(
                        MOTION_SOURCE_DPAD,
                        event.getAxisValue(MotionEvent.AXIS_HAT_X),
                        event.getAxisValue(MotionEvent.AXIS_HAT_Y),
                        port
                    )
                    sendMotionEvent(
                        MOTION_SOURCE_ANALOG_LEFT,
                        event.getAxisValue(MotionEvent.AXIS_X),
                        event.getAxisValue(MotionEvent.AXIS_Y),
                        port
                    )
                    sendMotionEvent(
                        MOTION_SOURCE_ANALOG_RIGHT,
                        event.getAxisValue(MotionEvent.AXIS_Z),
                        event.getAxisValue(MotionEvent.AXIS_RZ),
                        port
                    )
                }
            }
        }
        return super.onGenericMotionEvent(event)
    }

    // These functions are called only after the GLSurfaceView has been created.
    private inner class RenderLifecycleObserver : LifecycleObserver {
        @OnLifecycleEvent(Lifecycle.Event.ON_RESUME)
        private fun resume() = catchExceptions {
            LibretroDroid.resume()
            onResume()
            isEmulationReady = true
        }

        @OnLifecycleEvent(Lifecycle.Event.ON_PAUSE)
        private fun pause() = catchExceptions {
            isEmulationReady = false
            onPause()
            LibretroDroid.pause()
        }
    }

    inner class Renderer : GLSurfaceView.Renderer {
        override fun onDrawFrame(gl: GL10) = catchExceptions {
            if (isEmulationReady) {
                LibretroDroid.step(this@GLRetroView)
                displayAspectRatioState.value = LibretroDroid.getDisplayAspectRatio()
                lifecycle?.coroutineScope?.launch {
                    retroGLEventsSubject.emit(GLRetroEvents.FrameRendered)
                }
            }
        }

        override fun onSurfaceChanged(gl: GL10, width: Int, height: Int) = catchExceptions {
            Thread.currentThread().priority = Thread.MAX_PRIORITY
            LibretroDroid.onSurfaceChanged(width, height)
        }


        override fun onSurfaceCreated(gl: GL10, config: EGLConfig) = catchExceptions {
            Thread.currentThread().priority = Thread.MAX_PRIORITY
            initializeCore()
            lifecycle?.coroutineScope?.launch {
                retroGLEventsSubject.emit(GLRetroEvents.SurfaceCreated)
            }
        }
    }

    /**
     * NeoBandit: with Vulkan everything of GLSurfaceView stays the same (its thread, the order of its events),
     * but its OpenGL draws on a tiny picture that nobody sees, and Vulkan has the screen.
     */
    private inner class VulkanSurfaceFactory : EGLWindowSurfaceFactory {
        override fun createWindowSurface(
            egl: EGL10,
            display: EGLDisplay,
            config: EGLConfig,
            nativeWindow: Any,
        ): EGLSurface? {
            if (isVulkanScreen) {
                LibretroDroid.setVulkanSurface((nativeWindow as SurfaceHolder).surface)
                val size = intArrayOf(EGL10.EGL_WIDTH, 1, EGL10.EGL_HEIGHT, 1, EGL10.EGL_NONE)
                return egl.eglCreatePbufferSurface(display, config, size)
            }
            // As GLSurfaceView's own: the surface may have just gone, and it tries again.
            return runCatching { egl.eglCreateWindowSurface(display, config, nativeWindow, null) }
                .onFailure { Log.e(TAG_LOG, "eglCreateWindowSurface", it) }
                .getOrNull()
        }

        override fun destroySurface(egl: EGL10, display: EGLDisplay, surface: EGLSurface) {
            LibretroDroid.setVulkanSurface(null)
            egl.eglDestroySurface(display, surface)
        }
    }

    /** NeoBandit: as GLSurfaceView's own, for both kinds of surface. */
    private inner class VulkanConfigChooser : EGLConfigChooser {
        override fun chooseConfig(egl: EGL10, display: EGLDisplay): EGLConfig {
            val wanted = intArrayOf(
                EGL10.EGL_SURFACE_TYPE, EGL10.EGL_WINDOW_BIT or EGL10.EGL_PBUFFER_BIT,
                EGL10.EGL_RENDERABLE_TYPE, if (openGLESVersion >= 3) EGL_OPENGL_ES3_BIT else EGL_OPENGL_ES2_BIT,
                EGL10.EGL_RED_SIZE, 8,
                EGL10.EGL_GREEN_SIZE, 8,
                EGL10.EGL_BLUE_SIZE, 8,
                EGL10.EGL_DEPTH_SIZE, 16,
                EGL10.EGL_NONE,
            )
            fun EGLConfig.has(what: Int, size: Int): Boolean {
                val value = IntArray(1)
                egl.eglGetConfigAttrib(display, this, what, value)
                return value[0] == size
            }
            val count = IntArray(1)
            egl.eglChooseConfig(display, wanted, null, 0, count)
            val configs = arrayOfNulls<EGLConfig>(count[0])
            egl.eglChooseConfig(display, wanted, configs, configs.size, count)
            // The first ones are those with the most colors: too many for a screen of 8 bits each.
            val all = configs.filterNotNull()
            return all.firstOrNull { it.has(EGL10.EGL_RED_SIZE, 8) && it.has(EGL10.EGL_ALPHA_SIZE, 0) }
                ?: all.firstOrNull { it.has(EGL10.EGL_RED_SIZE, 8) }
                ?: all.first()
        }
    }

    /** NeoBandit: only used on the main thread. */
    private var hasSurface = false

    override fun surfaceCreated(holder: SurfaceHolder) {
        hasSurface = true
        super.surfaceCreated(holder)
    }

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        hasSurface = false
        super.surfaceDestroyed(holder)
    }

    /** NeoBandit: the core can't draw with Vulkan: OpenGL gets the screen, as if it had just appeared. */
    private fun useOpenGl() {
        KtUtils.runOnUIThread {
            isVulkanScreen = false
            // In the background, it's made when the app is back.
            if (!hasSurface) return@runOnUIThread
            surfaceDestroyed(holder)
            surfaceCreated(holder)
            surfaceChanged(holder, 0, width, height)
        }
    }

    // These functions are called from the GL thread.
    private fun initializeCore() = catchExceptions {
        // Vulkan loses nothing with OpenGL's context.
        if (isGameLoaded && LibretroDroid.drawsWithVulkan()) return@catchExceptions
        if (isGameLoaded) {
            // NeoBandit: Android took the graphics context away while the game was in the background:
            // everything drawn with is made again (the screen stayed black).
            LibretroDroid.onSurfaceCreated()
            return@catchExceptions
        }
        when {
            data.gameFilePath != null -> loadGameFromPath(data.gameFilePath!!)
            data.gameFileBytes != null -> loadGameFromBytes(data.gameFileBytes!!)
            data.gameVirtualFiles.isNotEmpty() -> loadGameFromVirtualFiles(data.gameVirtualFiles)
        }
        data.saveRAMState?.let {
            LibretroDroid.unserializeSRAM(data.saveRAMState)
            data.saveRAMState = null
        }
        if (data.vulkan && !LibretroDroid.drawsWithVulkan()) useOpenGl()
        LibretroDroid.onSurfaceCreated()
        isGameLoaded = true

        KtUtils.runOnUIThread {
            lifecycle?.addObserver(RenderLifecycleObserver())
        }
    }

    private fun loadGameFromVirtualFiles(virtualFiles: List<VirtualFile>) {
        val detachedVirtualFiles = virtualFiles
            .map { DetachedVirtualFile(it.virtualPath, it.fileDescriptor.detachFd()) }
        LibretroDroid.loadGameFromVirtualFiles(
            detachedVirtualFiles,
            data.gameLinkDirectory,
            data.gameArchiveEntry,
            data.gameContentUri,
            data.gameSupportsVirtualFileSystem,
        )
    }

    private fun loadGameFromBytes(gameFileBytes: ByteArray) {
        LibretroDroid.loadGameFromBytes(gameFileBytes)
    }

    private fun loadGameFromPath(gameFilePath: String) {
        LibretroDroid.loadGameFromPath(gameFilePath)
    }

    private fun catchExceptions(block: () -> Unit) {
        try {
            if (isAborted) return
            block()
        } catch (e: RetroException) {
            GlobalScope.launch {
                retroGLIssuesErrors.emit(e.errorCode)
            }
            isAborted = true
        } catch (e: Exception) {
            Log.e(TAG_LOG, "Error in GLRetroView", e)
            GlobalScope.launch {
                retroGLIssuesErrors.emit(LibretroDroid.ERROR_GENERIC)
            }
        }
    }

    private fun <T> runOnEmulationThread(useEmulationThread: Boolean, block: () -> T): T {
        if (!useEmulationThread || Thread.currentThread().name.startsWith("GLThread")) {
            return block()
        }

        val latch = CountDownLatch(1)
        var result: Result<T>? = null
        queueEvent {
            // Always let the caller go, also when the block fails (it gets the error).
            try {
                result = runCatching(block)
            } finally {
                latch.countDown()
            }
        }

        // A GL thread that is paused or stuck would otherwise block the caller (often the UI) forever.
        if (!latch.await(EMULATION_THREAD_TIMEOUT_SECONDS, TimeUnit.SECONDS)) {
            throw IllegalStateException("The emulation thread didn't answer in time")
        }
        return result!!.getOrThrow()
    }

    private fun buildShader(config: ShaderConfig): GLRetroShader {
        return when (config) {
            is ShaderConfig.Default -> GLRetroShader(LibretroDroid.SHADER_DEFAULT)
            is ShaderConfig.CRT -> GLRetroShader(LibretroDroid.SHADER_CRT, buildParams("CONSOLE_SIZES" to config.consoleSizes))
            is ShaderConfig.LCD -> GLRetroShader(LibretroDroid.SHADER_LCD, buildParams("CONSOLE_SIZES" to config.consoleSizes))
            is ShaderConfig.Sharp -> GLRetroShader(LibretroDroid.SHADER_SHARP)
            is ShaderConfig.Scale2x -> GLRetroShader(LibretroDroid.SHADER_SCALE2X)
            is ShaderConfig.CUT -> GLRetroShader(
                LibretroDroid.SHADER_UPSCALE_CUT,
                buildParams(
                    LibretroDroid.SHADER_UPSCALE_CUT_PARAM_USE_DYNAMIC_BLEND to toParam(config.useDynamicBlend),
                    LibretroDroid.SHADER_UPSCALE_CUT_PARAM_BLEND_MIN_CONTRAST_EDGE to toParam(config.blendMinContrastEdge),
                    LibretroDroid.SHADER_UPSCALE_CUT_PARAM_BLEND_MAX_CONTRAST_EDGE to toParam(config.blendMaxContrastEdge),
                    LibretroDroid.SHADER_UPSCALE_CUT_PARAM_BLEND_MIN_SHARPNESS to toParam(config.blendMinSharpness),
                    LibretroDroid.SHADER_UPSCALE_CUT_PARAM_BLEND_MAX_SHARPNESS to toParam(config.blendMaxSharpness),
                    LibretroDroid.SHADER_UPSCALE_CUT_PARAM_STATIC_BLEND_SHARPNESS to toParam(config.staticSharpness),
                    LibretroDroid.SHADER_UPSCALE_CUT_PARAM_EDGE_USE_FAST_LUMA to toParam(config.edgeUseFastLuma),
                    LibretroDroid.SHADER_UPSCALE_CUT_PARAM_EDGE_MIN_VALUE to toParam(config.edgeMinValue),
                    LibretroDroid.SHADER_UPSCALE_CUT_PARAM_EDGE_MIN_CONTRAST to toParam(config.edgeMinContrast),
                )
            )

            is ShaderConfig.CUT2 -> GLRetroShader(
                LibretroDroid.SHADER_UPSCALE_CUT2,
                buildParams(
                    LibretroDroid.SHADER_UPSCALE_CUT2_PARAM_USE_DYNAMIC_BLEND to toParam(config.useDynamicBlend),
                    LibretroDroid.SHADER_UPSCALE_CUT2_PARAM_BLEND_MIN_CONTRAST_EDGE to toParam(config.blendMinContrastEdge),
                    LibretroDroid.SHADER_UPSCALE_CUT2_PARAM_BLEND_MAX_CONTRAST_EDGE to toParam(config.blendMaxContrastEdge),
                    LibretroDroid.SHADER_UPSCALE_CUT2_PARAM_BLEND_MIN_SHARPNESS to toParam(config.blendMinSharpness),
                    LibretroDroid.SHADER_UPSCALE_CUT2_PARAM_BLEND_MAX_SHARPNESS to toParam(config.blendMaxSharpness),
                    LibretroDroid.SHADER_UPSCALE_CUT2_PARAM_STATIC_BLEND_SHARPNESS to toParam(config.staticSharpness),
                    LibretroDroid.SHADER_UPSCALE_CUT2_PARAM_EDGE_USE_FAST_LUMA to toParam(config.edgeUseFastLuma),
                    LibretroDroid.SHADER_UPSCALE_CUT2_PARAM_SOFT_EDGES_SHARPENING to toParam(config.softEdgesSharpening),
                    LibretroDroid.SHADER_UPSCALE_CUT2_PARAM_SOFT_EDGES_SHARPENING_AMOUNT to toParam(config.softEdgesSharpeningAmount),
                    LibretroDroid.SHADER_UPSCALE_CUT2_PARAM_HARD_EDGES_SEARCH_MAX_ERROR to toParam(config.hardEdgesSearchMaxError),
                )
            )

            is ShaderConfig.CUT3 -> GLRetroShader(
                LibretroDroid.SHADER_UPSCALE_CUT3,
                buildParams(
                    LibretroDroid.SHADER_UPSCALE_CUT3_PARAM_USE_DYNAMIC_BLEND to toParam(config.useDynamicBlend),
                    LibretroDroid.SHADER_UPSCALE_CUT3_PARAM_BLEND_MIN_CONTRAST_EDGE to toParam(config.blendMinContrastEdge),
                    LibretroDroid.SHADER_UPSCALE_CUT3_PARAM_BLEND_MAX_CONTRAST_EDGE to toParam(config.blendMaxContrastEdge),
                    LibretroDroid.SHADER_UPSCALE_CUT3_PARAM_BLEND_MIN_SHARPNESS to toParam(config.blendMinSharpness),
                    LibretroDroid.SHADER_UPSCALE_CUT3_PARAM_BLEND_MAX_SHARPNESS to toParam(config.blendMaxSharpness),
                    LibretroDroid.SHADER_UPSCALE_CUT3_PARAM_STATIC_BLEND_SHARPNESS to toParam(config.staticSharpness),
                    LibretroDroid.SHADER_UPSCALE_CUT3_PARAM_EDGE_USE_FAST_LUMA to toParam(config.edgeUseFastLuma),
                    LibretroDroid.SHADER_UPSCALE_CUT3_PARAM_SOFT_EDGES_SHARPENING to toParam(config.softEdgesSharpening),
                    LibretroDroid.SHADER_UPSCALE_CUT3_PARAM_SOFT_EDGES_SHARPENING_AMOUNT to toParam(config.softEdgesSharpeningAmount),
                    LibretroDroid.SHADER_UPSCALE_CUT3_PARAM_HARD_EDGES_SEARCH_MAX_ERROR to toParam(config.hardEdgesSearchMaxError),
                    LibretroDroid.SHADER_UPSCALE_CUT3_PARAM_HARD_EDGES_SEARCH_MAX_DISTANCE to toParam(config.hardEdgesSearchMaxDistance),
                )
            )
        }
    }

    private fun toParam(param: Float): String {
        return param.toString()
    }

    private fun toParam(param: Boolean): String {
        return if (param) {
            "1"
        } else {
            "0"
        }
    }

    private fun toParam(param: Int): String {
        return param.toString()
    }

    private fun buildParams(vararg pairs: Pair<String, String?>): Map<String, String> {
        return pairs
            .filter { (key, value) -> value != null }
            .associate { (key, value) -> key to value!! }
    }

    /** This function gets called from the jni side.*/
    private fun sendRumbleEvent(port: Int, strengthWeak: Float, strengthStrong: Float) {
        lifecycle?.coroutineScope?.launch {
            rumbleEventsSubject.emit(RumbleEvent(port, strengthWeak, strengthStrong))
        }
    }

    private fun refreshAspectRatio() {
        runOnEmulationThread(true) {
            LibretroDroid.refreshAspectRatio()
        }
    }

    sealed class GLRetroEvents {
        object FrameRendered : GLRetroEvents()
        object SurfaceCreated : GLRetroEvents()
    }

    companion object {
        private val TAG_LOG = GLRetroView::class.java.simpleName
        private const val EMULATION_THREAD_TIMEOUT_SECONDS = 10L
        private const val EGL_OPENGL_ES2_BIT = 4
        private const val EGL_OPENGL_ES3_BIT = 0x40

        const val MOTION_SOURCE_DPAD = LibretroDroid.MOTION_SOURCE_DPAD
        const val MOTION_SOURCE_ANALOG_LEFT = LibretroDroid.MOTION_SOURCE_ANALOG_LEFT
        const val MOTION_SOURCE_ANALOG_RIGHT = LibretroDroid.MOTION_SOURCE_ANALOG_RIGHT
        const val MOTION_SOURCE_POINTER = LibretroDroid.MOTION_SOURCE_POINTER

        const val ERROR_LOAD_LIBRARY = LibretroDroid.ERROR_LOAD_LIBRARY
        const val ERROR_LOAD_GAME = LibretroDroid.ERROR_LOAD_GAME
        const val ERROR_GL_NOT_COMPATIBLE = LibretroDroid.ERROR_GL_NOT_COMPATIBLE
        const val ERROR_SERIALIZATION = LibretroDroid.ERROR_SERIALIZATION
        const val ERROR_CHEAT = LibretroDroid.ERROR_CHEAT
        const val ERROR_GENERIC = LibretroDroid.ERROR_GENERIC

        private val TOUCH_EVENT_OUTSIDE = PointF(-10f, 10f)
    }
}
