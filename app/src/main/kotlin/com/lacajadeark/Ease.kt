package com.lacajadeark

import android.content.SharedPreferences

/** What makes the game easier or handier, each on its own. In the order of cpp/ark_balance.h, a bit each. */
enum class Ease(val title: Say) {
    FULL(Say.EASE_FULL), STRONG(Say.EASE_STRONG), LEARN(Say.EASE_LEARN), RICH(Say.EASE_RICH), MAGIC(Say.EASE_MAGIC), RUN(Say.EASE_RUN), FORCE(Say.EASE_FORCE);

    companion object {
        val TRICKS = listOf(FULL, STRONG, LEARN, RICH, MAGIC, FORCE)
        /** What a game with everything new begins with; the rest is a trick of whoever asks for it. */
        val NEW = listOf(RUN, FORCE)

        fun of(prefs: SharedPreferences) = entries.filter { prefs.getBoolean("ease ${it.name}", false) }.toSet()
        fun set(prefs: SharedPreferences, which: Ease, on: Boolean) = prefs.edit().putBoolean("ease ${which.name}", on).apply()
        fun bits(all: Set<Ease>) = all.sumOf { 1 shl it.ordinal }
    }
}
