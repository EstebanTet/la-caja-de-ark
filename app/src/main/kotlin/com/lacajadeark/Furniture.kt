package com.lacajadeark

import android.graphics.Canvas

/** What the player and the museum are made of, in points of the game. */
val DARK = Art.rgb(40, 20, 16)

val BACK_ICON = listOf("...#....", "..##....", ".#######", "########", ".#######", "..##....", "...#....")
val LEFT_ICON = listOf("....##", "..####", "######", "######", "..####", "....##")
val RIGHT_ICON = LEFT_ICON.map { it.reversed() }

/** The hall of the Box, as in the menu one comes from, over all of a view of [width] by [height] pixels. */
fun Art.backdrop(on: Canvas, width: Int, height: Int) {
    val whole = height / 270f
    val w = width / whole
    on.save()
    on.scale(whole, whole)
    on.save()
    on.scale(1.5f, 1.5f)
    hall(on, 0f, w / 1.5f, 0f, true, 216f)
    on.restore()
    fill(on, 0x90000000.toInt(), 0f, 0f, w, 270f)
    on.restore()
}

/** A dark hole with a golden edge around it. */
fun Art.frame(on: Canvas, x0: Float, y0: Float, x1: Float, y1: Float, lit: Boolean = false) {
    edge(on, DARK, x0 - 2, y0 - 2, x1 + 2, y1 + 2)
    edge(on, if (lit) Art.GOLDS[0] else Art.rgb(214, 168, 84), x0 - 1, y0 - 1, x1 + 1, y1 + 1)
    fill(on, Art.rgb(24, 16, 14), x0, y0, x1, y1)
}

fun Art.button(on: Canvas, x0: Float, y0: Float, x1: Float, y1: Float, icon: List<String>, dot: Float, lit: Boolean, down: Boolean) {
    wood(on, x0, y0, x1, y1, chosen = lit || down)
    val x = Math.round((x0 + x1 - icon[0].length * dot) / 2).toFloat()
    val y = Math.round((y0 + y1 - icon.size * dot) / 2).toFloat() + if (down) 1 else 0
    for (shadow in listOf(true, false)) icon.forEachIndexed { j, row ->
        row.forEachIndexed { i, dotted ->
            val by = if (shadow) dot / 2 else 0f
            if (dotted == '#') fill(on, if (shadow) DARK else if (lit) Art.GOLDS[0] else Art.Ink.CREAM.light, x + i * dot + by, y + j * dot + by, x + (i + 1) * dot + by, y + (j + 1) * dot + by)
        }
    }
}

inline fun Canvas.within(x0: Float, y0: Float, x1: Float, y1: Float, draw: () -> Unit) {
    save()
    clipRect(x0, y0, x1, y1)
    draw()
    restore()
}
