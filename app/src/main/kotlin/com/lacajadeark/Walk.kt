package com.lacajadeark

import kotlin.math.abs

/** How Ark goes about on a map: which way he looks, and with which step. Only by where he is: whatever else he does there, he does not do it here. */
class Walk {
    enum class Way { DOWN, UP, RIGHT, LEFT }

    var way = Way.DOWN
        private set
    private var map = -1
    private var x = 0
    private var y = 0
    private var since = 0L
    private var until = Long.MIN_VALUE

    /** [now], in milliseconds, he is there, in points of the game. */
    fun to(map: Int, x: Int, y: Int, now: Long) {
        val dx = x - this.x
        val dy = y - this.y
        val far = map != this.map || abs(dx) > JUMP || abs(dy) > JUMP
        this.map = map
        this.x = x
        this.y = y
        if (far) until = Long.MIN_VALUE
        if (far || dx == 0 && dy == 0) return
        // Going aslant, he goes on looking where he looked.
        val still = when (way) { Way.DOWN -> dy > 0; Way.UP -> dy < 0; Way.RIGHT -> dx > 0; Way.LEFT -> dx < 0 }
        if (!still || abs(dx) >= 2 * abs(dy) || abs(dy) >= 2 * abs(dx)) {
            way = if (abs(dx) > abs(dy)) (if (dx > 0) Way.RIGHT else Way.LEFT) else if (dy > 0) Way.DOWN else Way.UP
        }
        if (now > until) since = now
        until = now + REST_MS
    }

    fun goes(now: Long) = now <= until

    /** 0: standing; 1 to 6. */
    fun step(now: Long) = if (goes(now)) 1 + ((now - since) / STEP_MS % 6).toInt() else 0

    companion object {
        const val STEP_MS = 110L
        /** Where he is comes now and then: meanwhile he goes on. */
        const val REST_MS = 260L
        private const val JUMP = 64
    }
}
