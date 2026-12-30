package com.lacajadeark

import java.io.File

/** What has been said in the game in one language, the last [MOST] phrases: a line of the file for each one. */
class Sayings(private val file: File) {
    /** [who]: only if the game says it. */
    data class Line(val place: String, val who: String, val text: String)

    private val all = ArrayList<Line>()

    init {
        runCatching { if (file.exists()) file.readLines().mapNotNullTo(all) { f -> f.split('\t').takeIf { it.size == 3 }?.let { Line(it[0], it[1], it[2]) } } }
    }

    /** The oldest first. */
    @Synchronized fun lines(): List<Line> = all.toList()

    /** Lines of [Game.heard]. What was already there is told once, where it was heard last. */
    @Synchronized fun add(heard: String) {
        val new = heard.lineSequence().map { it.split('\t') }.filter { it.size == 4 && it[3].isNotBlank() }.map { Line(it[1], it[2], it[3]) }.toList()
        if (new.isEmpty()) return
        for (line in new) {
            all.removeAll { it.who == line.who && it.text == line.text }
            all += line
        }
        while (all.size > MOST) all.removeAt(0)
        runCatching { file.writeText(all.joinToString("\n") { "${it.place}\t${it.who}\t${it.text}" }) }
    }

    companion object {
        const val MOST = 200
    }
}
