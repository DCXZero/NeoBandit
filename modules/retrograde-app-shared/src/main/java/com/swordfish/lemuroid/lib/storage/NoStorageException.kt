package com.swordfish.lemuroid.lib.storage

/** NeoBandit: a save wasn't written because the storage is (nearly) full; the old one is kept. */
class NoStorageException(
    message: String,
) : java.io.IOException(message)
