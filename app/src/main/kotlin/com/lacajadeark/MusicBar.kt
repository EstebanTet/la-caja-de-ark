package com.lacajadeark

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View

/** The song that goes on while one looks at something else: a thin board under the menu and the museum. Touching its title opens the music box. */
@SuppressLint("ViewConstructor")
class MusicBar(context: Context, val box: Jukebox, private val art: Art, private val onOpen: () -> Unit, private val onClose: () -> Unit) : View(context) {
    internal enum class Part { PLAY, NEXT, TITLE, CLOSE }

    /** Pixels that something else takes at each side. */
    var aside: () -> Float = { 0f }
    internal val parts = HashMap<Part, RectF>()
    private var held: Part? = null
    internal var scale = 1f
        private set

    private val ticker = object : Runnable {
        override fun run() {
            if (!isAttachedToWindow) return
            tick()
            postDelayed(this, 33)
        }
    }

    override fun onAttachedToWindow() {
        super.onAttachedToWindow()
        postDelayed(ticker, 33)
    }

    fun tick() {
        box.tick()
        invalidate()
    }

    override fun onDraw(canvas: Canvas) {
        scale = height / TALL
        val w = width / scale
        val x0 = aside() / scale + 4
        val x1 = w - x0
        canvas.save()
        canvas.scale(scale, scale)
        art.wood(canvas, 0f, 0f, w, TALL, dark = true)
        // How far it is, along its upper edge.
        art.fill(canvas, Art.rgb(52, 32, 22), 0f, 0f, w, 2f)
        art.fill(canvas, Art.GOLDS[2], 0f, 0f, w * (box.shown.toFloat() / maxOf(1, box.end)).coerceIn(0f, 1f), 2f)
        button(canvas, Part.PLAY, x0, x0 + 26, if (box.playing) PlayerView.PAUSE else PlayerView.PLAY)
        button(canvas, Part.NEXT, x0 + 29, x0 + 55, PlayerView.NEXT)
        button(canvas, Part.CLOSE, x1 - 26, x1, CROSS)
        val from = x0 + 62
        for (k in 0 until 3) {
            val tall = 2 + box.levels[k * 2] * 10
            art.fill(canvas, Art.GOLDS[1], from + k * 4, 18 - tall, from + 3 + k * 4, 18f)
        }
        parts.getOrPut(Part.TITLE) { RectF() }.set(from - 4, 0f, x1 - 30, TALL)
        canvas.within(from + 16, 0f, x1 - 30, TALL) {
            art.text(canvas, box.track.title, from + 18, 4f, if (held == Part.TITLE) Art.Ink.GOLD else Art.Ink.CREAM)
        }
        canvas.restore()
    }

    private fun button(c: Canvas, part: Part, x0: Float, x1: Float, icon: List<String>) {
        art.button(c, x0, 4f, x1, TALL - 2, icon, 1f, false, held == part)
        parts.getOrPut(part) { RectF() }.set(x0 - 1.5f, 0f, x1 + 1.5f, TALL)
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        val at = parts.entries.firstOrNull { it.value.contains(event.x / scale, event.y / scale) }?.key
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> held = at
            MotionEvent.ACTION_CANCEL -> held = null
            MotionEvent.ACTION_UP -> {
                val part = held
                held = null
                if (part == at) when (part) {
                    Part.PLAY -> box.toggle()
                    Part.NEXT -> box.next()
                    Part.TITLE -> onOpen()
                    Part.CLOSE -> onClose()
                    null -> Unit
                }
            }
        }
        invalidate()
        return true
    }

    companion object {
        /** In points of the game. */
        const val TALL = 23f
        private val CROSS = listOf("##...##", ".##.##.", "..###..", "..###..", ".##.##.", "##...##")
    }
}
