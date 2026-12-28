package com.swordfish.lemuroid.ext.feature.savesync

import android.content.Context
import com.swordfish.lemuroid.drive.DriveAccess
import com.swordfish.lemuroid.drive.DriveSaveSyncManager
import com.swordfish.lemuroid.lib.storage.DirectoriesManager

/** The Google Play version signs in to Drive through Play services. */
class SaveSyncManagerImpl(
    appContext: Context,
    directoriesManager: DirectoriesManager,
) : DriveSaveSyncManager(
        appContext,
        directoriesManager,
        object : DriveAccess {
            override fun accountEmail(): String? = DriveAuth.accountEmail(appContext)

            override fun accessToken(): String? = DriveAuth.accessToken(appContext)

            override fun clearToken(token: String) = DriveAuth.clearToken(appContext, token)
        },
        ActivateGoogleDriveActivity::class.java,
    )
