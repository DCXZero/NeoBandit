package com.swordfish.lemuroid.drive

/** The linked Google account, as each version of the app signs in to it. */
interface DriveAccess {
    /** The account's email; empty if it's linked but not known; null if none is linked. */
    fun accountEmail(): String?

    /** A token for Drive, without showing anything; null if there's none (offline, access withdrawn...). Blocks. */
    fun accessToken(): String?

    /** Drive refused [token]: the next one must be new. */
    fun clearToken(token: String)

    companion object {
        /** All that's asked for: the app's own hidden folder. */
        const val SCOPE = "https://www.googleapis.com/auth/drive.appdata"
    }
}
