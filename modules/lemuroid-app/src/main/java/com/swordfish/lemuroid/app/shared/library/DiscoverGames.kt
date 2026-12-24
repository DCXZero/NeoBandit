package com.swordfish.lemuroid.app.shared.library

import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import com.swordfish.lemuroid.lib.library.db.dao.GameIdScore
import com.swordfish.lemuroid.lib.library.db.entity.Game
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.map
import java.util.TimeZone
import kotlin.math.ln
import kotlin.math.pow
import kotlin.random.Random

/**
 * NeoBandit: games never played, in a weighted order shuffled once a day: acclaimed games
 * (by their score) come first more often, and the order stays put during the day while the
 * library changes (a game played or a cover downloaded).
 */
fun discoverGames(
    retrogradeDb: RetrogradeDatabase,
    limit: Int,
): Flow<List<Game>> =
    retrogradeDb.gameDao().selectNotPlayedScores().map { games ->
        val day = localDay()
        val picked = games.sortedByDescending { discoverKey(it, day) }.take(limit).map { it.id }
        val byId = retrogradeDb.gameDao().selectByIds(picked).associateBy { it.id }
        picked.mapNotNull { byId[it] }
    }

/**
 * A weighted random key (Efraimidis-Spirakis): the highest keys win, and a game with twice the
 * weight is about twice as likely to be picked. Each game's random number depends only on the
 * day and its id, so adding or playing other games doesn't reshuffle it.
 */
private fun discoverKey(
    game: GameIdScore,
    day: Long,
): Double {
    val score = game.score ?: UNKNOWN_SCORE
    val weight = 2.0.pow((score - 50) / SCORE_DOUBLING)
    val random = Random(day * 1_000_003L + game.id).nextDouble().coerceAtLeast(Double.MIN_VALUE)
    return ln(random) / weight
}

/** Today's number in the device's time zone, so the order changes at local midnight. */
private fun localDay(): Long {
    val now = System.currentTimeMillis()
    return (now + TimeZone.getDefault().getOffset(now)) / DAY_MILLIS
}

private const val DAY_MILLIS = 24 * 60 * 60 * 1000L

/** Games without a score count as fairly obscure. */
private const val UNKNOWN_SCORE = 30

/** Every this many points of score doubles a game's chance (90 vs 50: 9 times as likely). */
private const val SCORE_DOUBLING = 12.5
