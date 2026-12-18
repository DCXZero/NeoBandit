package com.swordfish.lemuroid.lib.saves

import org.junit.Assert.assertEquals
import org.junit.Test

class CoreSaveFoldersTest {
    @Test
    fun treeIsOneSegment() {
        // As LibretroDroid's retro_vfs_path_join_saf writes it.
        assertEquals(
            "content:%2F%2Fcom.android.externalstorage.documents%2Ftree%2Fprimary%253AGames",
            CoreSaveFolders.encodeTree("content://com.android.externalstorage.documents/tree/primary%3AGames"),
        )
    }
}
