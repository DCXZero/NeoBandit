package com.swordfish.lemuroid.app.mobile.feature.shortcuts

import android.app.ActivityManager
import android.content.Context
import android.content.pm.ShortcutInfo
import android.content.pm.ShortcutManager
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.drawable.Icon
import android.net.Uri
import android.os.Build
import com.swordfish.lemuroid.app.shared.covers.CoverStore
import com.swordfish.lemuroid.app.shared.covers.CoverUrls
import com.swordfish.lemuroid.app.shared.covers.CoverUtils
import com.swordfish.lemuroid.app.shared.deeplink.DeepLink
import com.swordfish.lemuroid.common.bitmap.cropToSquare
import com.swordfish.lemuroid.common.bitmap.toBitmap
import com.swordfish.lemuroid.lib.library.db.entity.Game
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.io.InputStream

class ShortcutsGenerator(
    private val appContext: Context,
) {
    suspend fun pinShortcutForGame(game: Game) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.O) {
            return
        }

        val shortcutManager = appContext.getSystemService(ShortcutManager::class.java)!!
        val bitmap = retrieveBitmap(game)

        val shortcutInfo =
            ShortcutInfo
                .Builder(appContext, "game_${game.id}")
                .setShortLabel(game.displayName())
                .setLongLabel(game.displayName())
                .setIntent(DeepLink.launchIntentForGame(appContext, game))
                .setIcon(Icon.createWithBitmap(bitmap))
                .build()

        // Lemuroid-S: one already on the home screen (e.g. with the placeholder icon) gets the new icon.
        if (shortcutManager.pinnedShortcuts.any { it.id == shortcutInfo.id }) {
            runCatching { shortcutManager.updateShortcuts(listOf(shortcutInfo)) }
        }
        shortcutManager.requestPinShortcut(shortcutInfo, null)
    }

    private suspend fun retrieveBitmap(game: Game): Bitmap =
        withContext(Dispatchers.IO) {
            val result =
                runCatching {
                    // Prefer custom cover URI (local file) if set
                    val bitmap =
                        if (game.customCoverUri != null) {
                            val uri = Uri.parse(game.customCoverUri)
                            decodeSampled { appContext.contentResolver.openInputStream(uri) }
                        } else {
                            downloadArtwork(game)
                        }
                    bitmap ?: throw IllegalStateException("No artwork for ${game.title}")
                    bitmap.cropToSquare()
                }
            result.getOrElse { retrieveFallbackBitmap(game) }
        }

    /** Same artwork as the library screens: stored on the phone, or downloaded once and stored. */
    private suspend fun downloadArtwork(game: Game): Bitmap? {
        val target = CoverUrls.target(appContext, game) ?: return null
        return when (val resolved = CoverStore.get(appContext).resolve(target)?.data) {
            is java.io.File -> decodeSampled { resolved.inputStream() }
            is Uri -> decodeSampled { appContext.contentResolver.openInputStream(resolved) }
            else -> null
        }
    }

    /**
     * Decodes an image no bigger than needed for a launcher icon: a photo picked as custom artwork
     * can be many megapixels, too big to decode whole (or to send to the launcher).
     */
    private fun decodeSampled(open: () -> InputStream?): Bitmap? {
        val bounds = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        // A bounds-only decode always returns null: success is told by the size it found.
        (open() ?: return null).use { BitmapFactory.decodeStream(it, null, bounds) }
        if (bounds.outWidth <= 0 || bounds.outHeight <= 0) return null
        val target = getDesiredIconSize() * 2
        var sample = 1
        while (minOf(bounds.outWidth, bounds.outHeight) / (sample * 2) >= target) sample *= 2
        val options = BitmapFactory.Options().apply { inSampleSize = sample }
        return open()?.use { BitmapFactory.decodeStream(it, null, options) }
    }

    private fun retrieveFallbackBitmap(game: Game): Bitmap {
        val desiredIconSize = getDesiredIconSize()
        return CoverUtils.getFallbackDrawable(game).toBitmap(desiredIconSize, desiredIconSize)
    }

    private fun getDesiredIconSize(): Int {
        val am = appContext.getSystemService(Context.ACTIVITY_SERVICE) as ActivityManager?
        return am?.launcherLargeIconSize ?: 256
    }

    fun supportShortcuts(): Boolean {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.O) {
            return false
        }

        val shortcutManager = appContext.getSystemService(ShortcutManager::class.java)!!
        return shortcutManager.isRequestPinShortcutSupported
    }
}
