package com.lacajadeark

import android.content.SharedPreferences
import android.view.KeyEvent

/** What a key can do. The first twelve are the console's, with their bit in the emulator. */
enum class Button(val bit: Int, val label: Say?, val key: Int) {
    A(8, null, KeyEvent.KEYCODE_BUTTON_A),
    B(0, null, KeyEvent.KEYCODE_BUTTON_B),
    X(9, null, KeyEvent.KEYCODE_BUTTON_X),
    Y(1, null, KeyEvent.KEYCODE_BUTTON_Y),
    L(10, null, KeyEvent.KEYCODE_BUTTON_L1),
    R(11, null, KeyEvent.KEYCODE_BUTTON_R1),
    START(3, null, KeyEvent.KEYCODE_BUTTON_START),
    SELECT(2, null, KeyEvent.KEYCODE_BUTTON_SELECT),
    UP(4, Say.UP, KeyEvent.KEYCODE_DPAD_UP),
    DOWN(5, Say.DOWN, KeyEvent.KEYCODE_DPAD_DOWN),
    LEFT(6, Say.LEFT, KeyEvent.KEYCODE_DPAD_LEFT),
    RIGHT(7, Say.RIGHT, KeyEvent.KEYCODE_DPAD_RIGHT),
    REWIND(-1, Say.REWIND, KeyEvent.KEYCODE_BUTTON_THUMBL),
    FAST(-1, Say.FAST, KeyEvent.KEYCODE_BUTTON_R2),
    MENU(-1, Say.MENU, KeyEvent.KEYCODE_BUTTON_L2),
    SPELL(-1, Say.SPELL, KeyEvent.KEYCODE_BUTTON_THUMBR),
    WEAPON(-1, Say.SWAP_WEAPON, 0),
    ITEM_1(-1, Say.ITEM_1, 0),
    ITEM_2(-1, Say.ITEM_2, 0),
    QUICK_SAVE(-1, Say.QUICK_SAVE, 0),
    QUICK_LOAD(-1, Say.QUICK_LOAD, 0),
    VERSION(-1, Say.VERSION_SWAP, 0);

    val title get() = label?.let { Texts(it) } ?: name.lowercase().replaceFirstChar(Char::uppercase)
}

/** Which key does what: one key for each thing, and one thing for each key. */
class Keys(private val prefs: SharedPreferences) {
    private var keys = Button.entries.associateWith { prefs.getInt("key_${it.name}", it.key) }
    private var things = byKey()

    private fun byKey() = keys.entries.filter { it.value != 0 }.associate { it.value to it.key }

    fun of(key: Int): Button? = things[key]
    fun key(button: Button) = keys.getValue(button)

    /** The one that had [key] takes the old one of [button]. */
    fun set(button: Button, key: Int) {
        val before = key(button)
        keys = keys.mapValues { (b, k) ->
            when {
                b == button -> key
                k == key -> before
                else -> k
            }
        }
        store()
    }

    fun reset() {
        keys = Button.entries.associateWith { it.key }
        store()
    }

    private fun store() {
        things = byKey()
        prefs.edit().apply { keys.forEach { (b, k) -> putInt("key_${b.name}", k) } }.apply()
    }

    companion object {
        fun name(key: Int): String = when (key) {
            0 -> Texts(Say.NOTHING)
            KeyEvent.KEYCODE_BUTTON_THUMBL -> "L3"
            KeyEvent.KEYCODE_BUTTON_THUMBR -> "R3"
            KeyEvent.KEYCODE_DPAD_UP -> Texts(Say.UP)
            KeyEvent.KEYCODE_DPAD_DOWN -> Texts(Say.DOWN)
            KeyEvent.KEYCODE_DPAD_LEFT -> Texts(Say.LEFT)
            KeyEvent.KEYCODE_DPAD_RIGHT -> Texts(Say.RIGHT)
            else -> KeyEvent.keyCodeToString(key).removePrefix("KEYCODE_").removePrefix("BUTTON_")
                .lowercase().replaceFirstChar(Char::uppercase).replace('_', ' ')
        }

        /** Those that a menu needs, or that Android keeps. */
        fun canBe(key: Int) = key != KeyEvent.KEYCODE_BACK && key != KeyEvent.KEYCODE_HOME && key != KeyEvent.KEYCODE_VOLUME_UP &&
            key != KeyEvent.KEYCODE_VOLUME_DOWN && key != KeyEvent.KEYCODE_POWER && key != 0
    }
}
