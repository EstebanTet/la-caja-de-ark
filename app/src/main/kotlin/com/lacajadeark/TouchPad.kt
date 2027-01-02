package com.lacajadeark

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RectF
import android.os.SystemClock
import android.view.HapticFeedbackConstants
import android.view.MotionEvent
import android.view.View
import kotlin.math.abs
import kotlin.math.atan2
import kotlin.math.cos
import kotlin.math.hypot
import kotlin.math.sin

/** How one wants the buttons on the screen, all of it in hundredths. [high]: from the bottom, [inside]: from the edges, of the room that there is. */
data class PadLook(val cross: Int = 100, val keys: Int = 100, val solid: Int = 100, val high: Int = 0, val inside: Int = 0, val buzz: Boolean = true) {
    companion object {
        val CROSS = (70..140 step 5).toList()
        val KEYS = (80..120 step 5).toList()
        val SOLID = (20..100 step 5).toList()
        val PLACE = (0..100 step 5).toList()
    }
}

enum class PadWhen(val title: Say) { AUTOMATIC(Say.AUTOMATIC), ALWAYS(Say.ALWAYS), NEVER(Say.NEVER) }

/** A stick, of a pad or of the screen, as the cross of the console: it knows eight ways and no more. */
object Stick {
    /** Bits of [Button]. [before]: what it said last; it is not left for a thumb that trembles. [half]: degrees at each side of up, down, left and right that are theirs; the rest is of the slants. */
    fun ways(x: Float, y: Float, dead: Float, before: Int = 0, half: Double = 22.5): Int {
        if (hypot(x, y) < (if (before == 0) dead else dead * .8f)) return 0
        val angle = Math.toDegrees(atan2(y.toDouble(), x.toDouble()))
        if (before != 0) MIDDLE[before]?.let { if (abs(turn(angle - it)) < (if (it % 90 == 0.0) half else 45 - half) + STAY) return before }
        val straight = Math.round(angle / 90).toInt()
        if (abs(angle - straight * 90) <= half) return WAYS[Math.floorMod(straight * 2, 8)]
        return WAYS[Math.floorMod(Math.floor(angle / 90).toInt() * 2 + 1, 8)]
    }

    private fun turn(a: Double) = (a + 540).mod(360.0) - 180

    private const val STAY = 5
    private val R = 1 shl Button.RIGHT.bit
    private val D = 1 shl Button.DOWN.bit
    private val L = 1 shl Button.LEFT.bit
    private val U = 1 shl Button.UP.bit
    private val WAYS = intArrayOf(R, R or D, D, D or L, L, L or U, U, U or R)
    private val MIDDLE = WAYS.withIndex().associate { (i, w) -> w to i * 45.0 }
}

/**
 * Where things are on a screen of [w] by [h] pixels. The cross is a circle that does not move: where the thumb comes down
 * says the way. Select and Start are up in the middle, far from both thumbs and from each other.
 */
class PadLayout(val w: Float, val h: Float, look: PadLook = PadLook(), private val inMenu: Boolean = false) {
    class Key(val button: Button, val x: Float, val y: Float, val halfW: Float, val halfH: Float)

    private val base = minOf(h / 9f, w / 17f)
    val unit = base * look.keys / 100
    private val inside = look.inside / 100f * 2 * base

    /** In the menu before the game: only what it needs, in a strip at each side of the list. */
    val side = 2.8f * unit

    /** The cross. */
    val reach = if (inMenu) 1.25f * unit else 1.7f * base * look.cross / 100
    val restX = if (inMenu) side / 2 else minOf(.6f * base + reach + inside, w * .45f - reach)
    val restY = lift(h - (if (inMenu) 1.35f * unit else .7f * base) - reach, reach, look.high)

    private val faceX = w - 2.35f * unit - inside
    private val faceY = lift(h - 2.6f * unit, 1.88f * unit, look.high)

    /** What is at the top stays there. */
    private fun lift(y: Float, half: Float, high: Int) = y - maxOf(0f, y - half - 2.85f * unit) * high / 100

    val keys = buildList {
        val u = unit
        if (inMenu) {
            add(Key(Button.A, w - .85f * u, h - 2.6f * u, .68f * u, .68f * u))
            add(Key(Button.B, w - 2.05f * u, h - 1.4f * u, .68f * u, .68f * u))
            return@buildList
        }
        for ((b, dx, dy) in listOf(Triple(Button.A, 1.2f, 0f), Triple(Button.B, 0f, 1.2f), Triple(Button.X, 0f, -1.2f), Triple(Button.Y, -1.2f, 0f))) {
            add(Key(b, faceX + dx * u, faceY + dy * u, .68f * u, .68f * u))
        }
        add(Key(Button.L, 1.35f * u, .75f * u, 1.05f * u, .45f * u))
        add(Key(Button.R, w - 1.35f * u, .75f * u, 1.05f * u, .45f * u))
        add(Key(Button.REWIND, .8f * u, 2.1f * u, .5f * u, .42f * u))
        add(Key(Button.FAST, w - .8f * u, 2.1f * u, .5f * u, .42f * u))
        add(Key(Button.SPELL, w - 2f * u, 2.1f * u, .5f * u, .42f * u))
        add(Key(Button.WEAPON, w - 3.2f * u, 2.1f * u, .5f * u, .42f * u))
        add(Key(Button.SELECT, w / 2 - 3f * u, .5f * u, .95f * u, .36f * u))
        add(Key(Button.START, w / 2 + 3f * u, .5f * u, .95f * u, .36f * u))
    }

    /** The nearest, with some room around: a thumb does not look. Up in the middle, only what is touched. */
    fun at(x: Float, y: Float, idle: Set<Button> = emptySet()): Button? =
        keys.filter { it.button !in idle }.map { it to maxOf(abs(x - it.x) - it.halfW, abs(y - it.y) - it.halfH) }.minBy { it.second }
            .takeIf { (k, far) -> far <= if (k.button == Button.SELECT || k.button == Button.START) 0f else unit * .25f }?.first?.button

    /** On the cross, or a little past its edge. */
    fun steers(x: Float, y: Float) = hypot(x - restX, y - restY) <= reach * 1.25f

    /** The way of a thumb there, in bits of [Button]. In the very middle there is none. */
    fun way(x: Float, y: Float, before: Int) = Stick.ways(x - restX, y - restY, reach * .2f, before, 27.0)

    /** What is not of these buttons is of the list. */
    fun ours(x: Float) = !inMenu || x < side || x > w - side
}

/** The buttons on the screen, for whoever has no pad. [onKey] gets each button when it goes down and up; [onStick], the ways of the cross. */
@SuppressLint("ViewConstructor")
class TouchPad(context: Context, private val onKey: (Button, Boolean) -> Unit, private val onStick: (Int) -> Unit) : View(context) {
    var art: Art? = null
        set(value) {
            field = value
            invalidate()
        }
    var look = PadLook()
        set(value) {
            field = value
            arrange()
        }

    /** What is over it meanwhile. */
    var covered = RectF()
        set(value) {
            if (field == value) return
            field = value
            invalidate()
        }

    /** While its looks are chosen: as it will be in the game, and it lights up but does nothing. */
    var onTrial = false
        set(value) {
            if (field == value) return
            release()
            field = value
            arrange()
        }

    /** Before the game: it goes about the menu. */
    var inMenu = false
        set(value) {
            if (field == value) return
            field = value
            arrange()
        }

    /** Those that would do nothing now: they are not there. While the looks are chosen, all are. */
    var idle = setOf(Button.SPELL, Button.WEAPON)
        set(value) {
            if (field == value) return
            field = value
            invalidate()
        }
    private val away get() = if (onTrial) emptySet() else idle

    /** With nothing drawn a touch still says that there is a finger, see [onWake]. */
    var asleep = false
        set(value) {
            if (value) release()
            field = value
            invalidate()
        }
    var onWake: () -> Unit = {}

    /** A finger comes down where there is no button. */
    var onElse: (Float, Float) -> Unit = { _, _ -> }

    var layout = PadLayout(1f, 1f)
        private set
    private val under = HashMap<Int, Button?>()
    private val held = HashMap<Button, Long>()
    private var stick = -1
    private var ways = 0

    private fun arrange() {
        if (width > 0) layout = PadLayout(width.toFloat(), height.toFloat(), look, inMenu && !onTrial)
        alpha = if (inMenu && !onTrial) 1f else look.solid / 100f
        release()
    }

    override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) = arrange()

    fun release() {
        under.clear()
        leaveStick()
        removeCallbacks(late)
        held.keys.toList().forEach { up(it) }
        leaving.clear()
        invalidate()
    }

    private fun buzz() {
        if (look.buzz) performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP)
    }

    private fun leaveStick() {
        stick = -1
        steer(0)
    }

    private fun steer(now: Int) {
        if (now == ways) return
        if (ways == 0) buzz()
        ways = now
        if (!onTrial) onStick(now)
    }

    // ---- a short touch lasts enough for the game to see it ----

    private val leaving = HashSet<Button>()
    private val late = Runnable { sweep() }

    private fun sweep() {
        val now = SystemClock.uptimeMillis()
        leaving.filter { now - (held[it] ?: 0) >= SHORTEST_MS }.forEach { up(it) }
        if (leaving.isNotEmpty()) postDelayed(late, 10)
    }

    /** A finger there is for these buttons, in pixels. */
    fun takes(x: Float, y: Float) = visibility == VISIBLE && !asleep && (layout.at(x, y, away) != null || layout.steers(x, y))

    private fun down(b: Button) {
        leaving -= b
        if (b in held) return
        held[b] = SystemClock.uptimeMillis()
        buzz()
        if (!onTrial) onKey(b, true)
    }

    private fun up(b: Button) {
        leaving -= b
        if (held.remove(b) != null && !onTrial) onKey(b, false)
    }

    private fun settle() {
        val now = under.values.filterNotNull().toSet()
        now.forEach(::down)
        // A button may have opened the menu, which lets go of everything.
        (held.keys - now).forEach { leaving += it }
        removeCallbacks(late)
        sweep()
        invalidate()
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        val i = event.actionIndex
        val id = event.getPointerId(i)
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                if (event.actionMasked == MotionEvent.ACTION_DOWN && !layout.ours(event.x)) return false
                if (asleep) {
                    onWake()
                    return false
                }
                val x = event.getX(i)
                val y = event.getY(i)
                val key = layout.at(x, y, away)
                // What is not of the buttons is of the list.
                if (onTrial && event.actionMasked == MotionEvent.ACTION_DOWN && (covered.contains(x, y) || key == null && !layout.steers(x, y))) return false
                if (key == null && stick < 0 && layout.steers(x, y)) {
                    stick = id
                    steer(layout.way(x, y, ways))
                } else {
                    under[id] = key
                    if (key == null && !inMenu) onElse(x, y)
                }
            }
            MotionEvent.ACTION_MOVE -> for (n in 0 until event.pointerCount) {
                val who = event.getPointerId(n)
                if (who == stick) {
                    steer(layout.way(event.getX(n), event.getY(n), ways))
                } else if (who in under) {
                    // From one to another without lifting the thumb, but not into those of the middle.
                    val key = layout.at(event.getX(n), event.getY(n), away)
                    under[who] = if (key in LONELY && key != under[who]) null else key
                }
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> {
                if (id == stick) leaveStick()
                under -= id
            }
            MotionEvent.ACTION_CANCEL -> release()
        }
        settle()
        return true
    }

    // ---- drawing ----

    private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val path = Path()

    private fun disc(c: Canvas, x: Float, y: Float, r: Float, on: Boolean) {
        val line = layout.unit * .045f
        paint.style = Paint.Style.FILL
        paint.color = if (on) 0xD0A06030.toInt() else 0x80301810.toInt()
        c.drawCircle(x, y, r, paint)
        paint.style = Paint.Style.STROKE
        paint.strokeWidth = line * 3
        paint.color = 0xB0281410.toInt()
        c.drawCircle(x, y, r, paint)
        paint.strokeWidth = line * 1.3f
        paint.color = Art.GOLDS[if (on) 0 else 2]
        paint.alpha = 230
        c.drawCircle(x, y, r, paint)
    }

    private fun plate(c: Canvas, k: PadLayout.Key, on: Boolean) {
        val line = layout.unit * .045f
        val round = k.halfH * .5f
        fun draw(style: Paint.Style, width: Float, color: Int) {
            paint.style = style
            paint.strokeWidth = width
            paint.color = color
            c.drawRoundRect(k.x - k.halfW, k.y - k.halfH, k.x + k.halfW, k.y + k.halfH, round, round, paint)
        }
        draw(Paint.Style.FILL, 0f, if (on) 0xD0A06030.toInt() else 0x80301810.toInt())
        draw(Paint.Style.STROKE, line * 3, 0xB0281410.toInt())
        draw(Paint.Style.STROKE, line * 1.3f, Art.GOLDS[if (on) 0 else 2])
    }

    private fun word(c: Canvas, art: Art, text: String, x: Float, y: Float, times: Float, on: Boolean) {
        c.save()
        c.translate(x, y)
        c.scale(times, times)
        art.centred(c, text, 0f, -8f, if (on) Art.Ink.GOLD else Art.Ink.CREAM)
        c.restore()
    }

    /** The A of the game leans and the others do not: these are all upright, seven points high. */
    private fun letter(c: Canvas, b: Button, x: Float, y: Float, point: Float, on: Boolean) {
        val rows = LETTERS[b] ?: return
        paint.style = Paint.Style.FILL
        val left = x - rows[0].length * point / 2
        val top = y - rows.size * point / 2
        for (shadow in listOf(true, false)) {
            paint.color = if (shadow) 0xFF281410.toInt() else if (on) Art.GOLDS[0] else Art.Ink.CREAM.light
            val by = if (shadow) point * .6f else 0f
            rows.forEachIndexed { j, row ->
                row.forEachIndexed { i, dot ->
                    // A hair more than a point, so that no line shows between them.
                    if (dot == '#') c.drawRect(left + i * point + by, top + j * point + by, left + (i + 1) * point + by + .5f, top + (j + 1) * point + by + .5f, paint)
                }
            }
        }
    }

    override fun onDraw(canvas: Canvas) {
        val art = art ?: return
        if (asleep) return
        if (onTrial) canvas.clipOutRect(covered)
        val u = layout.unit
        for (k in layout.keys) {
            if (k.button in away) continue
            val on = k.button in held
            if (k.halfW == k.halfH) disc(canvas, k.x, k.y, k.halfW, on) else plate(canvas, k, on)
            when (k.button) {
                Button.REWIND, Button.FAST -> {
                    val way = if (k.button == Button.FAST) 1 else -1
                    paint.style = Paint.Style.FILL
                    paint.color = Art.GOLDS[if (on) 0 else 1]
                    for (n in 0..1) {
                        val tip = k.x + way * (.28f * u - n * .26f * u)
                        path.rewind()
                        path.moveTo(tip, k.y)
                        path.lineTo(tip - way * .24f * u, k.y - .18f * u)
                        path.lineTo(tip - way * .24f * u, k.y + .18f * u)
                        path.close()
                        canvas.drawPath(path, paint)
                    }
                }
                Button.SPELL, Button.WEAPON -> art.icon(canvas, if (k.button == Button.SPELL) PanelView.SPELL_SIGN else PanelView.WEAPON_SIGN, k.x - .3f * u, k.y - .3f * u, .6f * u)
                Button.SELECT -> word(canvas, art, "Select", k.x, k.y, u / 30, on)
                Button.START -> word(canvas, art, "Start", k.x, k.y, u / 30, on)
                else -> letter(canvas, k.button, k.x, k.y, u * .085f, on)
            }
        }
        cross(canvas)
    }

    /** A circle with its four arrows, and a dot for each slant. What is pressed lights up. */
    private fun cross(c: Canvas) {
        val x = layout.restX
        val y = layout.restY
        val r = layout.reach
        disc(c, x, y, r, false)
        paint.style = Paint.Style.FILL
        for (n in 0 until 8) {
            val a = n * 45f
            val straight = n % 2 == 0
            val wide = if (straight) 54f else 36f
            val on = ways != 0 && ways == Stick.ways(cos(Math.toRadians(a.toDouble())).toFloat(), sin(Math.toRadians(a.toDouble())).toFloat(), .1f)
            if (on) {
                paint.color = 0xB0A06030.toInt()
                c.drawArc(x - r * .95f, y - r * .95f, x + r * .95f, y + r * .95f, a - wide / 2, wide, true, paint)
            }
            paint.color = Art.GOLDS[if (on) 0 else if (straight) 1 else 3]
            c.save()
            c.rotate(a, x, y)
            if (straight) {
                path.rewind()
                path.moveTo(x + r * .84f, y)
                path.lineTo(x + r * .56f, y - r * .19f)
                path.lineTo(x + r * .56f, y + r * .19f)
                path.close()
                c.drawPath(path, paint)
            } else {
                c.drawCircle(x + r * .74f, y, r * .045f, paint)
            }
            c.restore()
        }
        disc(c, x, y, r * .2f, false)
    }

    private companion object {
        /** Four frames of the game. */
        const val SHORTEST_MS = 80L
        val LETTERS = mapOf(
            Button.A to listOf(".####.", "##..##", "##..##", "######", "##..##", "##..##", "##..##"),
            Button.B to listOf("#####.", "##..##", "##..##", "#####.", "##..##", "##..##", "#####."),
            Button.X to listOf("##..##", "##..##", ".####.", "..##..", ".####.", "##..##", "##..##"),
            Button.Y to listOf("##..##", "##..##", "##..##", ".####.", "..##..", "..##..", "..##.."),
            Button.L to listOf("##....", "##....", "##....", "##....", "##....", "##....", "######"),
            Button.R to listOf("#####.", "##..##", "##..##", "#####.", "####..", "##.##.", "##..##"),
        )
        val LONELY = setOf(Button.SELECT, Button.START)
    }
}
