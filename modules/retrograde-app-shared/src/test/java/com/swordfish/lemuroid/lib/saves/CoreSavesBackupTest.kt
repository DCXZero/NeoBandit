package com.swordfish.lemuroid.lib.saves

import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class CoreSavesBackupTest {
    private val id = "0123456789abcdef0123456789abcdef"

    @Test
    fun savesAreMirrored() {
        listOf(
            "PSP/SAVEDATA/ULUS10041DATA00/DATA.BIN",
            "Azahar/sdmc/Nintendo 3DS/$id/$id/title/00040000/00055d00/data/00000001/main",
            "Azahar/sdmc/Nintendo 3DS/$id/$id/extdata/00000000/0000055d/00000000/00000001",
            "fbneo/sf2.hi",
            "fbneo/sf2.nv",
            "DOSBox-pure/Game.pure.zip",
            "Game.A1.bin",
        ).forEach { assertTrue(it, CoreSavesBackup.isCoreSave(it, 1000)) }
    }

    @Test
    fun otherFilesAreNot() {
        listOf(
            "Game.srm",
            "Game.srm.bak1",
            "PSP/SYSTEM/ppsspp.ini",
            "PSP/GAME/HOMEBREW/EBOOT.PBP",
            "PSP/SAVEDATA/X/DATA.BIN.tmp",
            "fbneo/sf2.hi.bak1",
            "Azahar/sdmc/Nintendo 3DS/$id/$id/title/00040000/00055d00/content/00000000.app",
            "Azahar/nand/data/$id/sysdata/00010011/00000000",
            "Azahar/shaders/opengl/transferable/00040000.bin",
            "mame2003-plus/cache/x.bin",
        ).forEach { assertFalse(it, CoreSavesBackup.isCoreSave(it, 1000)) }
    }

    @Test
    fun bigFilesAreNot() {
        assertFalse(CoreSavesBackup.isCoreSave("DOSBox-pure/Game.pure.zip", CoreSavesBackup.MAX_FILE_BYTES + 1))
    }
}
