package com.swordfish.lemuroid.common.graphics

import android.graphics.Bitmap
import android.opengl.GLSurfaceView
import android.view.PixelCopy
import com.swordfish.lemuroid.common.kotlin.runCatchingWithRetry
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import kotlin.coroutines.resume
import kotlin.coroutines.resumeWithException
import kotlin.coroutines.suspendCoroutine
import kotlin.math.roundToInt

suspend fun GLSurfaceView.takeScreenshot(
    maxResolution: Int,
    retries: Int = 1,
): Bitmap? =
    withContext(Dispatchers.Main) {
        runCatchingWithRetry(retries) {
            takeScreenshot(maxResolution)
        }.getOrNull()
    }

/** NeoBandit: what's on the view, as large as it is. */
suspend fun GLSurfaceView.takeFullScreenshot(retries: Int = 1): Bitmap? =
    withContext(Dispatchers.Main) {
        runCatchingWithRetry(retries) { copyPixels(width, height) }.getOrNull()
    }

private suspend fun GLSurfaceView.takeScreenshot(maxResolution: Int): Bitmap {
    val outputScaling = maxResolution / maxOf(width, height).toFloat()
    val inputScaling = outputScaling * 2
    val input = copyPixels((width * inputScaling).roundToInt(), (height * inputScaling).roundToInt())
    // This rescaling limits the artifacts introduced by shaders.
    return Bitmap.createScaledBitmap(
        input,
        (width * outputScaling).roundToInt(),
        (height * outputScaling).roundToInt(),
        true,
    )
}

private suspend fun GLSurfaceView.copyPixels(
    toWidth: Int,
    toHeight: Int,
): Bitmap =
    suspendCoroutine { cont ->
        queueEvent {
            try {
                val bitmap = Bitmap.createBitmap(toWidth, toHeight, Bitmap.Config.ARGB_8888)
                val onCompleted = { result: Int ->
                    if (result == PixelCopy.SUCCESS) {
                        cont.resume(bitmap)
                    } else {
                        cont.resumeWithException(RuntimeException("Cannot take screenshot. Error code: $result"))
                    }
                }
                PixelCopy.request(this, bitmap, onCompleted, handler)
            } catch (e: Exception) {
                cont.resumeWithException(e)
            }
        }
    }
