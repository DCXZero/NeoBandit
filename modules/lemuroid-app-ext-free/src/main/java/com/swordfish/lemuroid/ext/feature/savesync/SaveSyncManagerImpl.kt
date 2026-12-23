package com.swordfish.lemuroid.ext.feature.savesync

import android.content.Context
import com.swordfish.lemuroid.drive.DriveSaveSyncManager
import com.swordfish.lemuroid.lib.storage.DirectoriesManager

/** The GitHub version signs in to Drive with a code typed at google.com/device: no Google libraries. */
class SaveSyncManagerImpl(
    appContext: Context,
    directoriesManager: DirectoriesManager,
) : DriveSaveSyncManager(
        appContext,
        directoriesManager,
        DriveAccount.of(appContext),
        DriveCodeActivity::class.java,
    ) {
    /** Only builds with a Google client (see build.gradle.kts) have Drive sync. */
    override fun isSupported(): Boolean = DriveAccount.isAvailable
}
