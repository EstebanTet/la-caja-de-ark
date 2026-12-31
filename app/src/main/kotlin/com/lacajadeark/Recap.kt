package com.lacajadeark

import android.content.SharedPreferences

/** "Where was I?": the place, the level and what to do, as they were when last played. */
class Recap(val place: String, val level: Int, val hint: String, val at: Long) {
    /** In a few lines. [said]: the last things heard. */
    fun text(said: List<Sayings.Line>): String = buildList {
        add(listOf(place, "${Texts(Say.FULL_LEVEL).lowercase()} $level").filter { it.isNotEmpty() }.joinToString(", ") + ".")
        said.lastOrNull()?.let { add("${Texts(Say.RECAP_SAID)} " + (if (it.who.isEmpty()) "" else "${it.who}: ") + "\"${short(it.text)}\"") }
        if (hint.isNotEmpty()) add("${Texts(Say.RECAP_NOW)} $hint")
    }.joinToString(" ")

    companion object {
        const val REST = 24 * 3600_000L
        private const val MOST = 110

        /** Up to a whole word. */
        fun short(text: String) = if (text.length <= MOST) text else text.take(MOST).substringBeforeLast(' ').trimEnd(',', '.', ' ') + "..."

        private fun key(s: String, what: String) = "recap $s $what"

        fun note(prefs: SharedPreferences, s: State, now: Long = System.currentTimeMillis()) {
            if (!s.playing || s.area == null) return
            val place = if (s.world) Texts(Say.WORLD) else s.place
            val hint = Guide.now(s)?.hint.orEmpty()
            val before = of(prefs, s.language)
            if (before != null && before.place == place && before.level == s.level && before.hint == hint && now - before.at in 0 until 60_000) return
            prefs.edit().putString(key(s.language, "place"), place).putInt(key(s.language, "level"), s.level).putString(key(s.language, "hint"), hint).putLong(key(s.language, "at"), now).apply()
        }

        fun of(prefs: SharedPreferences, language: String): Recap? {
            val at = prefs.getLong(key(language, "at"), 0)
            return if (at == 0L) null else Recap(prefs.getString(key(language, "place"), "")!!, prefs.getInt(key(language, "level"), 0), prefs.getString(key(language, "hint"), "")!!, at)
        }
    }
}
