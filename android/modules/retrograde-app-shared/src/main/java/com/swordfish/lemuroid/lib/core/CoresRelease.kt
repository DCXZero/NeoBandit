package com.swordfish.lemuroid.lib.core

/**
 * NeoBandit's cores: the "cores" branch of the NeoBandit repository, one folder per set, zipped. Every release (Android,
 * Windows, Linux) uses the same set: desktop/package.sh reads [VERSION] too. scripts/cores.txt has the version of each core.
 * Android's files are "<abi>-lib<core>_libretro_android.so.zip"; the GitHub build downloads the on-demand ones from there.
 * Change [VERSION] to move every user to a new set (old cores are deleted on the next download).
 */
object CoresRelease {
    const val VERSION = "2026.12.30"

    private const val BASE_URL = "https://github.com/DCXZero/NeoBandit/raw/cores/$VERSION/"

    fun coreUrl(
        abi: String,
        libFileName: String,
    ): String = "$BASE_URL$abi-$libFileName.zip"

    /**
     * Download size in bytes of each core of this release, as published ("<abi>-<library>"), so the
     * app can show it without asking the server (Google Play doesn't say before installing).
     * Regenerate when VERSION changes.
     */
    fun downloadSize(
        abi: String,
        libFileName: String,
    ): Long? {
        val core = DOWNLOAD_SIZES["$abi-$libFileName"] ?: return null
        // PPSSPP also needs its support files, downloaded along with it.
        return if (libFileName == PPSSPP_LIBRARY) core + PPSSPP_ASSETS_SIZE else core
    }

    private const val PPSSPP_LIBRARY = "libppsspp_libretro_android.so"
    private const val PPSSPP_ASSETS_SIZE = 10_202_198L

    private val DOWNLOAD_SIZES =
        mapOf(
            "arm64-v8a-liba5200_libretro_android.so" to 101041L,
            "arm64-v8a-libazahar_libretro_android.so" to 12566626L,
            "arm64-v8a-libdosbox_pure_libretro_android.so" to 1565047L,
            "arm64-v8a-libfbneo_libretro_android.so" to 17100638L,
            "arm64-v8a-libflycast_libretro_android.so" to 4910844L,
            "arm64-v8a-libfreeintv_libretro_android.so" to 499355L,
            "arm64-v8a-libgearcoleco_libretro_android.so" to 309102L,
            "arm64-v8a-libgenesis_plus_gx_libretro_android.so" to 1129141L,
            "arm64-v8a-libhandy_libretro_android.so" to 141020L,
            "arm64-v8a-libmame2003_plus_libretro_android.so" to 10085071L,
            "arm64-v8a-libmednafen_ngp_libretro_android.so" to 152520L,
            "arm64-v8a-libmednafen_pce_fast_libretro_android.so" to 375174L,
            "arm64-v8a-libmednafen_vb_libretro_android.so" to 133380L,
            "arm64-v8a-libmednafen_wswan_libretro_android.so" to 108696L,
            "arm64-v8a-libmelondsds_libretro_android.so" to 2003724L,
            "arm64-v8a-libmupen64plus_next_gles3_libretro_android.so" to 2201469L,
            "arm64-v8a-libneocd_libretro_android.so" to 535179L,
            "arm64-v8a-libpicodrive_libretro_android.so" to 603801L,
            "arm64-v8a-libpokemini_libretro_android.so" to 85574L,
            "arm64-v8a-libppsspp_libretro_android.so" to 8422196L,
            "arm64-v8a-libprosystem_libretro_android.so" to 47540L,
            "arm64-v8a-libstella_libretro_android.so" to 1479249L,
            "arm64-v8a-libvecx_libretro_android.so" to 39653L,
            "armeabi-v7a-liba5200_libretro_android.so" to 76830L,
            "armeabi-v7a-libdosbox_pure_libretro_android.so" to 1531199L,
            "armeabi-v7a-libfbneo_libretro_android.so" to 15977345L,
            "armeabi-v7a-libflycast_libretro_android.so" to 4946946L,
            "armeabi-v7a-libfreeintv_libretro_android.so" to 463157L,
            "armeabi-v7a-libgearcoleco_libretro_android.so" to 258983L,
            "armeabi-v7a-libgenesis_plus_gx_libretro_android.so" to 1074167L,
            "armeabi-v7a-libhandy_libretro_android.so" to 113799L,
            "armeabi-v7a-libmame2003_plus_libretro_android.so" to 8017178L,
            "armeabi-v7a-libmednafen_ngp_libretro_android.so" to 124934L,
            "armeabi-v7a-libmednafen_pce_fast_libretro_android.so" to 300374L,
            "armeabi-v7a-libmednafen_vb_libretro_android.so" to 103340L,
            "armeabi-v7a-libmednafen_wswan_libretro_android.so" to 101709L,
            "armeabi-v7a-libmelondsds_libretro_android.so" to 1689542L,
            "armeabi-v7a-libmupen64plus_next_gles3_libretro_android.so" to 2301264L,
            "armeabi-v7a-libneocd_libretro_android.so" to 506292L,
            "armeabi-v7a-libpicodrive_libretro_android.so" to 630839L,
            "armeabi-v7a-libpokemini_libretro_android.so" to 67547L,
            "armeabi-v7a-libppsspp_libretro_android.so" to 8582128L,
            "armeabi-v7a-libprosystem_libretro_android.so" to 36344L,
            "armeabi-v7a-libstella_libretro_android.so" to 1135517L,
            "armeabi-v7a-libvecx_libretro_android.so" to 33125L,
            "x86-liba5200_libretro_android.so" to 98839L,
            "x86-libdosbox_pure_libretro_android.so" to 1577487L,
            "x86-libfbneo_libretro_android.so" to 15589558L,
            "x86-libflycast_libretro_android.so" to 4996109L,
            "x86-libfreeintv_libretro_android.so" to 501030L,
            "x86-libgearcoleco_libretro_android.so" to 324793L,
            "x86-libgenesis_plus_gx_libretro_android.so" to 1050775L,
            "x86-libhandy_libretro_android.so" to 141230L,
            "x86-libmame2003_plus_libretro_android.so" to 9513551L,
            "x86-libmednafen_ngp_libretro_android.so" to 152948L,
            "x86-libmednafen_pce_fast_libretro_android.so" to 370120L,
            "x86-libmednafen_vb_libretro_android.so" to 133584L,
            "x86-libmednafen_wswan_libretro_android.so" to 100049L,
            "x86-libmupen64plus_next_gles3_libretro_android.so" to 1337671L,
            "x86-libneocd_libretro_android.so" to 573938L,
            "x86-libpicodrive_libretro_android.so" to 578497L,
            "x86-libpokemini_libretro_android.so" to 89923L,
            "x86-libppsspp_libretro_android.so" to 8980261L,
            "x86-libprosystem_libretro_android.so" to 47926L,
            "x86-libstella_libretro_android.so" to 1480659L,
            "x86-libvecx_libretro_android.so" to 38314L,
            "x86_64-liba5200_libretro_android.so" to 101307L,
            "x86_64-libdosbox_pure_libretro_android.so" to 1637239L,
            "x86_64-libfbneo_libretro_android.so" to 18059577L,
            "x86_64-libflycast_libretro_android.so" to 5067035L,
            "x86_64-libfreeintv_libretro_android.so" to 502911L,
            "x86_64-libgearcoleco_libretro_android.so" to 319931L,
            "x86_64-libgenesis_plus_gx_libretro_android.so" to 1158721L,
            "x86_64-libhandy_libretro_android.so" to 142939L,
            "x86_64-libmame2003_plus_libretro_android.so" to 10529521L,
            "x86_64-libmednafen_ngp_libretro_android.so" to 157727L,
            "x86_64-libmednafen_pce_fast_libretro_android.so" to 409111L,
            "x86_64-libmednafen_vb_libretro_android.so" to 132446L,
            "x86_64-libmednafen_wswan_libretro_android.so" to 117445L,
            "x86_64-libmelondsds_libretro_android.so" to 2057694L,
            "x86_64-libmupen64plus_next_gles3_libretro_android.so" to 1324849L,
            "x86_64-libneocd_libretro_android.so" to 598269L,
            "x86_64-libpicodrive_libretro_android.so" to 618691L,
            "x86_64-libpokemini_libretro_android.so" to 86999L,
            "x86_64-libppsspp_libretro_android.so" to 8867550L,
            "x86_64-libprosystem_libretro_android.so" to 48370L,
            "x86_64-libstella_libretro_android.so" to 1509461L,
            "x86_64-libvecx_libretro_android.so" to 41081L,
        )

    /** Support files for PPSSPP (fonts, shaders...), matching the PPSSPP core of this release. */
    const val PPSSPP_ASSETS_URL = "${BASE_URL}ppsspp-assets.zip"
}
