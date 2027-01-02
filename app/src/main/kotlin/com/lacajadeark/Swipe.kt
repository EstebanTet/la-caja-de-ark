package com.lacajadeark

import android.annotation.SuppressLint
import android.content.Context
import android.view.MotionEvent
import android.widget.FrameLayout

/** Whether a finger goes up or down far enough, and soon enough, to be a swipe. Distances in dp, times in ms. */
class SwipeTrack {
    private var x = 0f
    private var y = 0f
    private var time = 0L
    private var possible = false

    fun down(x: Float, y: Float, time: Long) {
        this.x = x
        this.y = y
        this.time = time
        possible = true
    }

    fun cancel() {
        possible = false
    }

    /** True or false once, when it has gone up or down; null while it has not. */
    fun move(x: Float, y: Float, time: Long): Boolean? {
        if (!possible) return null
        val dx = Math.abs(x - this.x)
        val dy = Math.abs(y - this.y)
        if (time - this.time > LIMIT_MS || dx > LENGTH && dx > dy) {
            possible = false
            return null
        }
        if (dy < LENGTH || dx > dy) return null
        possible = false
        return y < this.y
    }

    companion object {
        const val LIMIT_MS = 700L
        const val LENGTH = 48f
        /** At the right side, where a swipe can always begin in the menu. */
        const val EDGE = 56f
    }
}

/**
 * What fills a screen: a finger that goes up or down in it brings the lower screen and sends it back. [free]: nothing
 * at that place wants the finger that begins there, or the one that gets there.
 */
@SuppressLint("ViewConstructor")
class SwipeFrame(context: Context, private val free: (x: Float, y: Float, begins: Boolean) -> Boolean, private val onSwipe: (up: Boolean) -> Boolean) : FrameLayout(context) {
    private val track = SwipeTrack()

    /** True when the swipe has been made and used: whoever had the finger loses it. */
    private fun follow(event: MotionEvent): Boolean {
        val dp = resources.displayMetrics.density
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> if (free(event.x, event.y, true)) track.down(event.x / dp, event.y / dp, event.eventTime) else track.cancel()
            MotionEvent.ACTION_POINTER_DOWN, MotionEvent.ACTION_CANCEL -> track.cancel()
            MotionEvent.ACTION_MOVE, MotionEvent.ACTION_UP -> {
                if (!free(event.x, event.y, false)) track.cancel()  // the thumb goes to a button
                return track.move(event.x / dp, event.y / dp, event.eventTime)?.let(onSwipe) == true
            }
        }
        return false
    }

    override fun onInterceptTouchEvent(event: MotionEvent) = follow(event)

    /** What nobody else wanted. */
    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        follow(event)
        return true
    }
}
