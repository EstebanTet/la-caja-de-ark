package com.lacajadeark

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.ColorMatrix
import android.graphics.ColorMatrixColorFilter
import android.graphics.CornerPathEffect
import android.graphics.DashPathEffect
import android.graphics.Paint
import android.graphics.Path
import android.graphics.PorterDuff
import android.graphics.PorterDuffXfermode
import android.graphics.RectF

/** What [Game.plan] says: the rooms of a place joined by their doors, or the places of the world. In blocks of 16 pixels. */
class Plan(val town: Boolean, val world: Boolean, val name: String, val rooms: List<Room>, val links: List<Link>, val doors: List<Door>, val chests: List<Chest>, val inside: Pair<Float, Float>?) {
    /** [column] and [row] are in its map, [x] and [y] on the plan. [cells]: a digit for each block, see Ground in cpp/ark_plan.h. */
    data class Room(val map: Int, val column: Int, val row: Int, val w: Int, val h: Int, val x: Int, val y: Int, val here: Boolean, val cells: String) {
        fun at(cx: Int, cy: Int) = if (cx in 0 until w && cy in 0 until h) cells[cy * w + cx] - '0' else 0
        /** Whether it is the same drawing, wherever it is. */
        val key get() = "$map:$column:$row:$w:$h:${cells.hashCode()}"
    }

    data class Link(val x: Float, val y: Float, val x2: Float, val y2: Float, val unknown: Boolean)
    data class Door(val x: Float, val y: Float, val name: String)
    data class Chest(val x: Int, val y: Int, val open: Boolean)

    /** All of it, in blocks. */
    val all = if (rooms.isEmpty()) RectF() else RectF(rooms.minOf { it.x }.toFloat(), rooms.minOf { it.y }.toFloat(), rooms.maxOf { it.x + it.w }.toFloat(), rooms.maxOf { it.y + it.h }.toFloat())

    /** Where someone in [map] is on the plan, in blocks; [x] and [y] in pixels of the game. */
    fun spot(map: Int, x: Int, y: Int): Pair<Float, Float>? {
        val same = rooms.filter { it.map == map }
        val room = same.firstOrNull { it.at(x / 16 - it.column, (y - 1) / 16 - it.row) != 0 } ?: same.firstOrNull { it.here } ?: return inside
        return room.x + x / 16f - room.column to room.y + y / 16f - room.row
    }

    /** The room that holds [spot], or the largest one. In blocks. */
    fun sheet(spot: Pair<Float, Float>?): RectF {
        fun where(r: Room) = RectF(r.x.toFloat(), r.y.toFloat(), (r.x + r.w).toFloat(), (r.y + r.h).toFloat())
        val sheets = rooms.map(::where)
        return sheets.firstOrNull { spot != null && it.contains(spot.first, spot.second) } ?: sheets.maxByOrNull { it.width() * it.height() } ?: RectF(all)
    }

    companion object {
        /** Null when it says nothing. */
        fun of(text: String): Plan? {
            var town = false
            var world = false
            var name = ""
            var said = false
            var inside: Pair<Float, Float>? = null
            val rooms = ArrayList<Room>()
            val links = ArrayList<Link>()
            val doors = ArrayList<Door>()
            val chests = ArrayList<Chest>()
            for (line in text.lineSequence()) {
                val f = line.split('\t')
                fun int(i: Int) = f.getOrNull(i)?.toIntOrNull() ?: 0
                fun number(i: Int) = f.getOrNull(i)?.toFloatOrNull() ?: 0f
                when (f[0]) {
                    "p" -> {
                        said = true
                        town = int(1) == 1
                        world = int(2) == 1
                        name = f.getOrElse(3) { "" }
                    }
                    "r" -> Room(int(1), int(2), int(3), int(4), int(5), int(6), int(7), int(8) == 1, f.getOrElse(9) { "" }).let { if (it.w > 0 && it.h > 0 && it.cells.length == it.w * it.h) rooms += it }
                    "k" -> links += Link(number(1), number(2), number(3), number(4), int(5) == 1)
                    "d" -> doors += Door(number(1), number(2), f.getOrElse(3) { "" })
                    "c" -> chests += Chest(int(1), int(2), int(3) == 1)
                    "u" -> inside = number(1) to number(2)
                }
            }
            return if (said) Plan(town, world, name, rooms, links, doors, chests, inside) else null
        }

        /** The edge of the ground, in blocks from the corner of the room: the diagonal walls are diagonal. */
        fun edge(room: Room): Path {
            // Which sides of its square each block fills: 1 top, 2 right, 4 bottom, 8 left.
            fun sides(x: Int, y: Int): Int {
                val kind = room.at(x, y)
                if (kind == 0) return 0
                fun ground(dx: Int, dy: Int) = room.at(x + dx, y + dy).let { it in 1..7 }
                return when (kind) {
                    RISING -> if (ground(-1, 0) || ground(0, -1)) (if (ground(1, 0) && ground(0, 1)) 15 else 9) else 6
                    FALLING -> if (ground(1, 0) || ground(0, -1)) (if (ground(-1, 0) && ground(0, 1)) 15 else 3) else 12
                    else -> 15
                }
            }
            val next = HashMap<Long, ArrayDeque<Long>>()
            fun corner(x: Int, y: Int) = x.toLong() shl 32 or y.toLong()
            fun line(x: Int, y: Int, x2: Int, y2: Int) = next.getOrPut(corner(x, y)) { ArrayDeque() }.addLast(corner(x2, y2))
            for (y in 0 until room.h) for (x in 0 until room.w) {
                val s = sides(x, y)
                if (s == 0) continue
                if (s and 1 != 0 && sides(x, y - 1) and 4 == 0) line(x, y, x + 1, y)
                if (s and 2 != 0 && sides(x + 1, y) and 8 == 0) line(x + 1, y, x + 1, y + 1)
                if (s and 4 != 0 && sides(x, y + 1) and 1 == 0) line(x + 1, y + 1, x, y + 1)
                if (s and 8 != 0 && sides(x - 1, y) and 2 == 0) line(x, y + 1, x, y)
                when (s) {
                    9 -> line(x + 1, y, x, y + 1)
                    6 -> line(x, y + 1, x + 1, y)
                    3 -> line(x + 1, y + 1, x, y)
                    12 -> line(x, y, x + 1, y + 1)
                }
            }
            val path = Path()
            while (true) {
                val start = next.entries.firstOrNull { it.value.isNotEmpty() }?.key ?: break
                val loop = ArrayList<Long>()
                var at = start
                do {
                    loop += at
                    at = next[at]?.removeLastOrNull() ?: break
                } while (at != start)
                fun px(p: Long) = (p shr 32).toInt()
                fun py(p: Long) = p.toInt()
                val turns = loop.filterIndexed { i, p ->
                    val a = loop[(i + loop.size - 1) % loop.size]
                    val b = loop[(i + 1) % loop.size]
                    (px(p) - px(a)) * (py(b) - py(p)) != (py(p) - py(a)) * (px(b) - px(p))
                }
                if (turns.size < 3) continue
                path.moveTo(px(turns[0]).toFloat(), py(turns[0]).toFloat())
                for (p in turns.drop(1)) path.lineTo(px(p).toFloat(), py(p).toFloat())
                path.close()
            }
            return path
        }

        const val RISING = 8
        const val FALLING = 9
    }
}

/** Draws a plan as a chart: brown ink and washes on parchment. The rooms are painted once, away from the main thread. */
class Chart(val plan: Plan, game: Game, before: Chart?) {
    /** A painted room with [MARGIN] blocks around it, [points] for each block. */
    private class Sheet(val picture: Bitmap, val points: Int, val fine: Boolean)

    private val points = if (plan.rooms.sumOf { it.w * it.h } > 16000) 8 else 16
    private val sheets: Map<String, Sheet> = plan.rooms.associate { r -> r.key to (before?.sheets?.get(r.key)?.takeIf { it.points == points } ?: paint(r, game)) }

    private fun paint(room: Plan.Room, game: Game): Sheet {
        val w = ((room.w + 2 * MARGIN) * points).toInt()
        val h = ((room.h + 2 * MARGIN) * points).toInt()
        val ground = "ground:${room.map}:${room.column}:${room.row}:${room.w}:${room.h}:$points"
        val big = if (room.w * room.h * points * points <= FINE) game.large(ground, 2) else null
        val detail = big ?: game.picture(ground)
        val fine = if (big != null) 2 else 1
        val picture = Bitmap.createBitmap(w * fine, h * fine, Bitmap.Config.ARGB_8888)
        val c = Canvas(picture)
        c.scale((points * fine).toFloat(), (points * fine).toFloat())
        c.translate(MARGIN, MARGIN)
        val whole = RectF(0f, 0f, room.w.toFloat(), room.h.toFloat())
        if (plan.town) {
            // A town is its houses: all of the sheet.
            val paper = Paint().apply { colorFilter = SEPIA; isFilterBitmap = false }
            detail?.let { c.drawBitmap(it, null, whole, paper) }
            return Sheet(picture, points, fine > 1)
        }
        val edge = Path()
        Paint().apply { pathEffect = CornerPathEffect(.7f); style = Paint.Style.FILL }.getFillPath(Plan.edge(room), edge)
        val brush = Paint(Paint.ANTI_ALIAS_FLAG)
        brush.color = Art.rgb(250, 236, 196)
        c.drawPath(edge, brush)
        if (detail != null) {
            brush.xfermode = PorterDuffXfermode(PorterDuff.Mode.SRC_ATOP)
            brush.colorFilter = SEPIA
            brush.alpha = 120
            c.drawBitmap(detail, null, whole, brush)
            brush.xfermode = null
            brush.colorFilter = null
        }
        brush.style = Paint.Style.STROKE
        brush.strokeJoin = Paint.Join.ROUND
        // The wash around it goes under what is already painted.
        brush.xfermode = PorterDuffXfermode(PorterDuff.Mode.DST_OVER)
        for ((width, alpha) in listOf(1.2f to 60, 2.2f to 40, 3.2f to 24)) {
            brush.color = Art.rgb(84, 50, 24)
            brush.alpha = alpha
            brush.strokeWidth = width
            c.drawPath(edge, brush)
        }
        brush.xfermode = null
        brush.color = INK
        brush.strokeWidth = .42f
        c.drawPath(edge, brush)
        return Sheet(picture, points, fine > 1)
    }

    private val spot = RectF()
    private val soft = Paint().apply { isFilterBitmap = true }
    private val sharp = Paint().apply { isFilterBitmap = false }
    private val ink = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = INK; style = Paint.Style.STROKE; strokeCap = Paint.Cap.ROUND }
    private val flat = Paint(Paint.ANTI_ALIAS_FLAG)
    private val way = Path()

    /** [k]: points of the panel for each block; the plan begins at ([x], [y]). [dense]: pixels of the screen in a point. */
    fun draw(c: Canvas, art: Art, x: Float, y: Float, k: Float, dense: Float, frame: RectF) {
        ink.pathEffect = DashPathEffect(floatArrayOf(.1f, 2.4f), 0f)
        ink.strokeWidth = 1.1f
        for (l in plan.links) if (!l.unknown) {
            val x1 = x + l.x * k
            val y1 = y + l.y * k
            val x2 = x + l.x2 * k
            val y2 = y + l.y2 * k
            way.rewind()
            way.moveTo(x1, y1)
            way.quadTo((x1 + x2) / 2 + (y2 - y1) * .12f, (y1 + y2) / 2 - (x2 - x1) * .12f, x2, y2)
            c.drawPath(way, ink)
        }
        ink.pathEffect = null
        for (r in plan.rooms) {
            val s = sheets[r.key] ?: continue
            spot.set(x + r.x * k, y + r.y * k, x + (r.x + r.w) * k, y + (r.y + r.h) * k)
            spot.inset(-MARGIN * k, -MARGIN * k)
            c.drawBitmap(s.picture, null, spot, if (!s.fine && k * dense >= 1.5f * s.points) sharp else soft)
        }
        val size = (k * 1.5f).coerceIn(3.5f, 7f)
        for (l in plan.links) {
            if (l.unknown) {
                mark(c, art, "?", x + l.x * k, y + l.y * k - size)
            } else {
                for ((px, py) in listOf(l.x to l.y, l.x2 to l.y2)) dot(c, x + px * k, y + py * k, size * .32f)
            }
        }
        for (chest in plan.chests) chest(c, x + (chest.x + .5f) * k, y + (chest.y + .5f) * k, size, chest.open)
        labels(c, art, x, y, k, frame)
    }

    /** The names of where the doors lead, once each: where they do not cover a door nor another name. Without place, only the dot. */
    private fun labels(c: Canvas, art: Art, x: Float, y: Float, k: Float, frame: RectF) {
        val size = if (plan.world) .5f else LETTER
        val dots = plan.doors.map { RectF(x + it.x * k - 2, y + it.y * k - 2, x + it.x * k + 2, y + it.y * k + 2) }
        dots.forEach { dot(c, it.centerX(), it.centerY(), 1.7f) }
        val taken = ArrayList<RectF>()
        val written = HashSet<String>()
        plan.doors.forEachIndexed { i, d ->
            if (d.name.isEmpty() || d.name in written) return@forEachIndexed
            val dx = dots[i].centerX()
            val dy = dots[i].centerY()
            val w = art.width(d.name) * size + 5
            val h = 17 * size
            val place = listOf(dx - w / 2 to dy + 3, dx - w / 2 to dy - 3 - h, dx + 3.5f to dy - h / 2, dx - 3.5f - w to dy - h / 2)
                .map { (l, t) -> RectF(l, t, l + w, t + h) }
                .onEach { if (frame.contains(dx, dy)) it.offset((frame.left + 2 - it.left).coerceAtLeast(0f) + (frame.right - 2 - it.right).coerceAtMost(0f), 0f) }
                .sortedBy { frame.contains(dx, dy) && !frame.contains(it) }
                .firstOrNull { new -> taken.none { RectF.intersects(it, new) } && dots.none { RectF.intersects(it, new) } } ?: return@forEachIndexed
            taken += place
            written += d.name
            flat.color = Art.rgb(62, 38, 20)
            c.drawRoundRect(place.left - .6f, place.top - .6f, place.right + .6f, place.bottom + .6f, 2.4f, 2.4f, flat)
            flat.color = PAPER
            c.drawRoundRect(place, 2f, 2f, flat)
            c.save()
            c.translate(place.left + 2.5f, place.top)
            c.scale(size, size)
            art.text(c, d.name, 0f, 0f, Art.Ink.BROWN)
            c.restore()
        }
    }

    private fun mark(c: Canvas, art: Art, sign: String, x: Float, y: Float) {
        flat.color = INK
        c.drawCircle(x, y, 5f, flat)
        flat.color = PAPER
        c.drawCircle(x, y, 4.2f, flat)
        c.save()
        c.translate(x, y - 5.6f)
        c.scale(LETTER, LETTER)
        art.centred(c, sign, 0f, 0f, Art.Ink.BROWN)
        c.restore()
    }

    private fun dot(c: Canvas, x: Float, y: Float, r: Float) {
        flat.color = INK
        c.drawCircle(x, y, r + .7f, flat)
        flat.color = Art.rgb(196, 64, 36)
        c.drawCircle(x, y, r, flat)
    }

    /** Closed it shines; open it is only a line. */
    private fun chest(c: Canvas, x: Float, y: Float, size: Float, open: Boolean) {
        val w = size * .62f
        val h = size * .46f
        spot.set(x - w, y - h, x + w, y + h)
        flat.color = if (open) Art.rgb(176, 146, 98) else Art.rgb(240, 176, 40)
        c.drawRoundRect(spot, size * .16f, size * .16f, flat)
        ink.strokeWidth = size * .13f
        c.drawRoundRect(spot, size * .16f, size * .16f, ink)
        if (open) return
        c.drawLine(x - w, y - h * .15f, x + w, y - h * .15f, ink)
        flat.color = INK
        c.drawCircle(x, y, size * .15f, flat)
    }

    companion object {
        const val MARGIN = 2f
        /** Larger grounds, in pixels, are not drawn again finer: it would take too long. */
        const val FINE = 700_000
        const val LETTER = .62f
        val PAPER = Art.rgb(240, 222, 176)
        val INK = Art.rgb(58, 32, 16)

        /** Half of its color is left, and the rest goes to that of old paper. */
        val SEPIA = paper(.42f, .80f, 0f)

        /** For the world: its seas are too blue for a chart. */
        val OLD = paper(.12f, .66f, 46f)

        private fun paper(color: Float, strong: Float, light: Float) = ColorMatrixColorFilter(ColorMatrix().apply {
            setSaturation(color)
            postConcat(ColorMatrix(floatArrayOf(strong, 0f, 0f, 0f, 58f + light, 0f, strong * .925f, 0f, 0f, 42f + light * .85f, 0f, 0f, strong * .725f, 0f, 22f + light * .6f, 0f, 0f, 0f, 1f, 0f)))
        })
    }
}
