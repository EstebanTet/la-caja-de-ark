package com.lacajadeark

import android.graphics.Path
import kotlin.math.abs
import kotlin.math.hypot

/** The letters of the game drawn again with a pen: their outline, in straight lines and curves instead of points. */
object Pen {
    private const val SIDE = 16
    private const val OFF = .3f  // how far from the points of the outline a line may pass

    private class At(val x: Float, val y: Float)
    private class Turn(val at: At, val hard: Boolean)

    /** What is [on] in a square of 16 x 16, in those same points. Two that only touch at their corner are together. */
    fun draw(on: (Int, Int) -> Boolean): Path {
        val path = Path()
        path.fillType = Path.FillType.EVEN_ODD
        for (line in outlines { x, y -> x in 0 until SIDE && y in 0 until SIDE && on(x, y) }) add(path, corners(turns(line)))
        return path
    }

    /** The same without any drawing: the points themselves. */
    fun points(on: (Int, Int) -> Boolean) = Path().apply {
        for (y in 0 until SIDE) {
            var x = 0
            while (x < SIDE) {
                val from = x
                while (x < SIDE && on(x, y)) ++x
                if (x > from) addRect(from.toFloat(), y.toFloat(), x.toFloat(), y + 1f, Path.Direction.CW) else ++x
            }
        }
    }

    /** Around each part, with what is drawn always at the same hand; each step is one point long. */
    private fun outlines(on: (Int, Int) -> Boolean): List<List<Pair<Int, Int>>> {
        val next = LinkedHashMap<Pair<Int, Int>, MutableList<Pair<Int, Int>>>()
        fun step(a: Pair<Int, Int>, b: Pair<Int, Int>) = next.getOrPut(a) { mutableListOf() }.add(b)
        for (y in 0 until SIDE) for (x in 0 until SIDE) {
            if (!on(x, y)) continue
            if (!on(x, y - 1)) step(x + 1 to y, x to y)
            if (!on(x - 1, y)) step(x to y, x to y + 1)
            if (!on(x, y + 1)) step(x to y + 1, x + 1 to y + 1)
            if (!on(x + 1, y)) step(x + 1 to y + 1, x + 1 to y)
        }
        val all = mutableListOf<List<Pair<Int, Int>>>()
        while (next.isNotEmpty()) {
            val first = next.keys.first()
            val line = mutableListOf(first)
            var at = first
            var way = 0 to 0
            while (true) {
                val to = next.getValue(at)
                val one = to.firstOrNull { to.size > 1 && it.first - at.first == -way.second && it.second - at.second == way.first } ?: to[0]
                to.remove(one)
                if (to.isEmpty()) next.remove(at)
                way = one.first - at.first to one.second - at.second
                at = one
                if (at == first) break
                line.add(at)
            }
            all.add(line)
        }
        return all
    }

    private fun off(p: At, a: At, b: At): Float {
        val dx = b.x - a.x
        val dy = b.y - a.y
        val long = hypot(dx, dy)
        return if (long == 0f) hypot(p.x - a.x, p.y - a.y) else abs((p.x - a.x) * dy - (p.y - a.y) * dx) / long
    }

    /** The fewest lines that pass by the middle of every step. */
    private fun turns(line: List<Pair<Int, Int>>): List<At> {
        val n = line.size
        val middles = List(n) { i -> line[(i + 1) % n].let { At((line[i].first + it.first) / 2f, (line[i].second + it.second) / 2f) } }
        // From where the longest straight part begins.
        val start = (0 until n).maxByOrNull { i -> (0 until n).takeWhile { off(middles[(i + it) % n], middles[i], middles[(i + 1) % n]) < 1e-4f }.size } ?: 0
        val at = List(n + 1) { middles[(start + it) % n] }
        val lines = IntArray(n + 1) { if (it == 0) 0 else Int.MAX_VALUE }
        val worse = FloatArray(n + 1)
        val from = IntArray(n + 1)
        for (j in 1..n) for (i in maxOf(0, j - 40) until j) {
            if (i == 0 && j == n) continue
            var sum = 0f
            var fits = true
            for (k in i + 1 until j) {
                val o = off(at[k], at[i], at[j])
                if (o > OFF) { fits = false; break }
                sum += o * o
            }
            if (!fits || lines[i] == Int.MAX_VALUE) continue
            val many = lines[i] + 1
            if (many < lines[j] || (many == lines[j] && worse[i] + sum < worse[j])) {
                lines[j] = many
                worse[j] = worse[i] + sum
                from[j] = i
            }
        }
        val all = mutableListOf<At>()
        var j = n
        while (j > 0) {
            j = from[j]
            all.add(at[j])
        }
        return all.reversed()
    }

    /** Where two long sides meet, going from middle to middle has cut the corner: here it is again. */
    private fun corners(all: List<At>): List<Turn> {
        val n = all.size
        if (n <= 3) return all.map { Turn(it, false) }
        val back = HashMap<Int, At>()
        val gone = HashSet<Int>()
        for (i in 0 until n) {
            if (i in gone) continue
            val a = all[(i + n - 1) % n]
            val b = all[i]
            val c = all[(i + 1) % n]
            val d = all[(i + 2) % n]
            if (abs(hypot(c.x - b.x, c.y - b.y) - .70711f) > 1e-3f) continue
            val ux = b.x - a.x
            val uy = b.y - a.y
            val vx = d.x - c.x
            val vy = d.y - c.y
            val u = hypot(ux, uy)
            val v = hypot(vx, vy)
            val cross = ux * vy - uy * vx
            if (u < 1.4f || v < 1.4f || abs(ux * vx + uy * vy) >= .35f * u * v || cross == 0f) continue
            val t = ((c.x - b.x) * vy - (c.y - b.y) * vx) / cross
            back[i] = At(b.x + ux * t, b.y + uy * t)
            gone.add((i + 1) % n)
        }
        return (0 until n).filter { it !in gone }.map { i -> back[i]?.let { Turn(it, true) } ?: Turn(all[i], false) }
    }

    /** From the middle of each line to that of the next, rounder the less it turns, as potrace does. */
    private fun add(path: Path, all: List<Turn>) {
        val n = all.size
        if (n < 3) return
        fun middle(i: Int): At {
            val a = all[i % n].at
            val b = all[(i + 1) % n].at
            return At((a.x + b.x) / 2, (a.y + b.y) / 2)
        }
        middle(n - 1).let { path.moveTo(it.x, it.y) }
        for (i in 0 until n) {
            val b = all[i].at
            val p = middle(i + n - 1)
            val q = middle(i)
            val far = off(b, p, q)
            val much = if (far > 1e-5f) 4 / 3f * (far - .5f) / far else 0f
            if (all[i].hard || much > 1) {
                path.lineTo(b.x, b.y)
                path.lineTo(q.x, q.y)
            } else {
                val k = maxOf(.55f, much)
                path.cubicTo(p.x + (b.x - p.x) * k, p.y + (b.y - p.y) * k, q.x + (b.x - q.x) * k, q.y + (b.y - q.y) * k, q.x, q.y)
            }
        }
        path.close()
    }
}
