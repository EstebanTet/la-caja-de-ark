package com.lacajadeark

import android.content.Context
import java.io.File

/** How the picture is drawn: as it is, by the app itself (@, cpp/light), or with one of the RetroArch presets of assets/shaders. */
enum class Filter(val title: Say, val preset: String?) {
    LIGHT(Say.PIC_LIGHT, "@light"),
    BIG(Say.PIC_BIG, "@big"),
    PIXEL(Say.PIXEL, "pixel-art-scaling/pixel_aa.slangp"),
    PLAIN(Say.PLAIN, null),
    TV(Say.TV, "crt/crt-easymode.slangp"),
    TV_FAST(Say.TV_FAST, "crt/zfast-crt.slangp"),
    DRAWN(Say.DRAWN, "edge-smoothing/scalefx/scalefx.slangp"),
    ROUND(Say.ROUND, "edge-smoothing/xbrz/4xbrz-linear.slangp"),
    SOFT(Say.SOFT, "anti-aliasing/smaa-bicubic-sharp.slangp"),
    LCD(Say.LCD, "handheld/zfast-lcd.slangp");

    /** Drawn by the app itself. */
    val own get() = preset?.startsWith("@") == true

    /** The emulator reads files, not assets: they are copied once for each version of the app. "" for none. */
    fun path(context: Context): String {
        if (preset == null) return ""
        if (own) return preset
        val dir = File(context.noBackupFilesDir, "shaders")
        val stamp = File(dir, ".version")
        val version = context.packageManager.getPackageInfo(context.packageName, 0).lastUpdateTime.toString()
        if (!stamp.exists() || stamp.readText() != version) {
            dir.deleteRecursively()
            copy(context, "shaders", dir)
            stamp.writeText(version)
        }
        return File(dir, preset).path
    }

    private fun copy(context: Context, from: String, to: File) {
        val inside = context.assets.list(from).orEmpty()
        if (inside.isEmpty()) {
            to.parentFile?.mkdirs()
            context.assets.open(from).use { input -> to.outputStream().use { input.copyTo(it) } }
            return
        }
        inside.forEach { copy(context, "$from/$it", File(to, it)) }
    }
}
