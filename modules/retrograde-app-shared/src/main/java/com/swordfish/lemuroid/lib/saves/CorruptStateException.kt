package com.swordfish.lemuroid.lib.saves

/** Lemuroid-S: a state file that was read but is damaged (empty, cut short or not a state). */
class CorruptStateException(
    message: String,
) : Exception(message)
