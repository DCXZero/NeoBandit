package com.swordfish.lemuroid.app.shared.game

import com.swordfish.lemuroid.lib.nativelib.NativeInput
import com.swordfish.lemuroid.lib.storage.RomFiles
import timber.log.Timber
import java.io.FileInputStream
import java.io.InputStream
import java.nio.ByteBuffer
import java.nio.channels.FileChannel
import java.util.zip.ZipInputStream

/**
 * Lemuroid-S: works out which controller layout a game wants, for the "Automatic" controller type.
 *
 * - Mega Drive / Genesis and Mega-CD: the cartridge or disc header lists the controllers the game
 *   supports ('6' for the 6-button pad, 'J' for the 3-button one), like OpenEmu does, plus OpenEmu's
 *   list of 6-button games whose header doesn't say so. When the header gives no controller, or
 *   can't be read (CHD discs), the game gets 6 buttons.
 * - Arcade (FinalBurn Neo, MAME 2003-Plus): the core tells which buttons the game uses.
 * - WonderSwan: the cartridge footer says whether the game is played held vertically.
 */
object AutomaticControllerDetector {
    /** Read from the start of the game: enough for a .smd's header and first block. */
    private const val READ_BYTES = NativeInput.SEGA_HEAD_BYTES

    fun segaSixButtons(
        gameFiles: RomFiles,
        title: String,
    ): Boolean {
        val io = runCatching { readIoSupport(gameFiles) }.onFailure { Timber.w(it) }.getOrNull()
        return NativeInput.segaSixButtons(title, io)
    }

    /** null when the core said nothing about the game's buttons. */
    fun arcadeSixButtons(joypadButtons: IntArray): Boolean? = NativeInput.arcadeSixButtons(joypadButtons)

    /**
     * WonderSwan: the last 10 bytes of the ROM are its footer; bit 0 of its 7th byte is set for games
     * played vertically (the core reads the same footer, but ignores that bit). null: unreadable.
     */
    fun wonderSwanVertical(gameFiles: RomFiles): Boolean? =
        runCatching {
            val virtual = gameFiles as? RomFiles.Virtual ?: return null
            val entry = virtual.files.firstOrNull() ?: return null
            val channel = FileInputStream(entry.fd.fileDescriptor).channel
            val tail =
                if (virtual.archiveEntry != null && entry.filePath.endsWith(".zip", ignoreCase = true)) {
                    readZipEntryTail(channel, virtual.archiveEntry!!, WS_FOOTER)
                } else {
                    val size = channel.size()
                    if (size < WS_FOOTER) return null
                    val buffer = ByteBuffer.allocate(WS_FOOTER)
                    channel.read(buffer, size - WS_FOOTER)
                    buffer.array().takeIf { buffer.position() == WS_FOOTER }
                }
            tail?.let { NativeInput.wonderSwanVertical(it) }
        }.onFailure { Timber.w(it) }.getOrNull()

    private const val WS_FOOTER = NativeInput.WONDERSWAN_FOOTER_BYTES

    private fun readZipEntryTail(
        channel: FileChannel,
        name: String,
        length: Int,
    ): ByteArray? {
        ZipInputStream(PositionalInputStream(channel)).use { zip ->
            while (true) {
                val entry = zip.nextEntry ?: return null
                if (entry.name != name) continue
                val ring = ByteArray(length)
                val chunk = ByteArray(64 * 1024)
                var total = 0L
                while (true) {
                    val read = zip.read(chunk)
                    if (read <= 0) break
                    for (i in 0 until read) ring[((total + i) % length).toInt()] = chunk[i]
                    total += read
                }
                if (total < length) return null
                return ByteArray(length) { ring[((total + it) % length).toInt()] }
            }
        }
    }

    private fun readIoSupport(gameFiles: RomFiles): ByteArray? {
        val virtual = gameFiles as? RomFiles.Virtual ?: return null
        virtual.files.forEach { entry ->
            val channel = FileInputStream(entry.fd.fileDescriptor).channel
            // Not closed: closing would close the game's file, which the emulator still uses.
            val head =
                if (virtual.archiveEntry != null && entry.filePath.endsWith(".zip", ignoreCase = true)) {
                    readZipEntryHead(channel, virtual.archiveEntry!!)
                } else {
                    readHead(channel)
                }
            if (head != null) NativeInput.segaIoSupport(head, entry.filePath)?.let { return it }
        }
        return null
    }

    private fun readHead(channel: FileChannel): ByteArray? {
        val buffer = ByteBuffer.allocate(READ_BYTES)
        var position = 0L
        while (buffer.hasRemaining()) {
            val read = channel.read(buffer, position)
            if (read <= 0) break
            position += read
        }
        return buffer.array().copyOf(buffer.position()).takeIf { it.isNotEmpty() }
    }

    private fun readZipEntryHead(
        channel: FileChannel,
        name: String,
    ): ByteArray? {
        ZipInputStream(PositionalInputStream(channel)).use { zip ->
            while (true) {
                val entry = zip.nextEntry ?: return null
                if (entry.name != name) continue
                val out = ByteArray(READ_BYTES)
                var total = 0
                while (total < out.size) {
                    val read = zip.read(out, total, out.size - total)
                    if (read <= 0) break
                    total += read
                }
                return out.copyOf(total)
            }
        }
    }

    /** Reads a file from the start without moving its shared position (the emulator's). */
    private class PositionalInputStream(
        private val channel: FileChannel,
    ) : InputStream() {
        private var position = 0L

        override fun read(): Int {
            val one = ByteArray(1)
            return if (read(one, 0, 1) <= 0) -1 else one[0].toInt() and 0xFF
        }

        override fun read(
            b: ByteArray,
            off: Int,
            len: Int,
        ): Int {
            val read = channel.read(ByteBuffer.wrap(b, off, len), position)
            if (read > 0) position += read
            return read
        }

        // The channel belongs to the game's file: left open.
        override fun close() = Unit
    }
}
