package com.swordfish.lemuroid.app.tv.channel

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent

/**
 * Lemuroid-S: the TV asks for the app's home screen channel after installing it (before it's ever
 * opened), so the channel is there from the start.
 */
class ChannelInitReceiver : BroadcastReceiver() {
    override fun onReceive(
        context: Context,
        intent: Intent,
    ) {
        ChannelUpdateWork.enqueue(context.applicationContext)
    }
}
