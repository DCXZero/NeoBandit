package com.swordfish.lemuroid.lib.core

import android.content.Context
import com.swordfish.lemuroid.lib.library.CoreID
import retrofit2.Response
import retrofit2.http.GET
import retrofit2.http.Streaming
import retrofit2.http.Url
import java.io.FilterInputStream
import java.io.InputStream
import java.util.zip.ZipInputStream

interface CoreUpdater {
    suspend fun downloadCores(
        context: Context,
        coreIDs: List<CoreID>,
        /** How many bytes are here, and of how many: 0 while it isn't known. */
        onProgress: (done: Long, all: Long) -> Unit = { _, _ -> },
    )

    /**
     * NeoBandit: whether a core is on the device ([bundled] with the app, or downloaded), and its
     * download size when known.
     */
    data class CoreStatus(
        val installed: Boolean,
        val sizeBytes: Long?,
        val bundled: Boolean = false,
    )

    suspend fun coreStatus(
        context: Context,
        coreIDs: List<CoreID>,
    ): Map<CoreID, CoreStatus>

    interface CoreManagerApi {
        @GET
        @Streaming
        suspend fun downloadZip(
            @Url url: String,
        ): Response<DownloadedZip>
    }
}

/** NeoBandit: a zip that's read as it's downloaded. */
class DownloadedZip private constructor(
    private val counter: Counter,
) : ZipInputStream(counter) {
    constructor(stream: InputStream) : this(Counter(stream))

    /** How much of it is here. */
    val downloaded: Long get() = counter.count

    private class Counter(
        stream: InputStream,
    ) : FilterInputStream(stream) {
        var count = 0L
            private set

        override fun read(): Int = super.read().also { if (it >= 0) count++ }

        override fun read(
            buffer: ByteArray,
            offset: Int,
            length: Int,
        ): Int = super.read(buffer, offset, length).also { if (it > 0) count += it }
    }
}
