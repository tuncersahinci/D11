package synth.dd11

import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Typeface
import kotlin.math.abs

/** The keys to play on, and above them all 88 in small: what sounds, and which part the big ones show. */
class Piano {
    val keys = RectF()
    val map = RectF()
    var whites = 14
    private val paint = Paint()
    private val label = Paint(Paint.ANTI_ALIAS_FLAG).apply { typeface = Typeface.MONOSPACE; textAlign = Paint.Align.CENTER }

    private val lowest get() = (if (Synth.drums()) 36 else 48) + 12 * Synth.octave()

    fun draw(c: Canvas) {
        val low = lowest
        drawMap(c, low)
        val w = keys.width() / whites
        val drums = Synth.drums()
        val gap = w * .03f
        for (k in 0 until whites) {
            val n = low + white(k)
            val x = keys.left + k * w
            val on = Synth.lit(n)
            box(c, x + gap, keys.top, x + w - gap, keys.bottom, if (on) 0xffb07a20 else 0xff9a9890)
            box(c, x + gap, keys.top, x + w - gap, keys.bottom - w * if (on) .06f else .16f, if (on) YELLOW else IVORY)
            label.color = 0xff55585e.toInt()
            label.textSize = w * .28f
            if (drums && n in DRUMS) mark(c, n, x + w / 2, keys.bottom - w * .28f, w, keys.height() * (1 - BLACK_H))
            else if (n % 12 == 0) c.drawText("C${n / 12 - 1}", x + w / 2, keys.bottom - w * .35f, label)
        }
        for (k in 1 until whites) {
            val n = low + white(k) - 1
            if (!isBlack(n)) continue
            val on = Synth.lit(n)
            val x = keys.left + k * w - w * BLACK_W / 2
            val bottom = keys.top + keys.height() * BLACK_H
            box(c, x, keys.top, x + w * BLACK_W, bottom, if (on) 0xfff0805a else 0xff0c0d0f)
            box(c, x + gap, keys.top, x + w * BLACK_W - gap, bottom - w * if (on) .06f else .16f, if (on) 0xffffa860 else 0xff34383e)
            label.color = IVORY.toInt()
            label.textSize = w * .19f
            if (drums && n in DRUMS) mark(c, n, x + w * BLACK_W / 2, bottom - w * .25f, w, keys.height() * BLACK_H)
        }
    }

    private fun drawMap(c: Canvas, low: Int) {
        val w = map.width() / MAP_WHITES
        val shown = mapX(low)..mapX(low + white(whites - 1)) + w
        for (black in listOf(false, true)) for (n in 21..108) {
            if (isBlack(n) != black) continue
            val x = mapX(n)
            val inside = x + w / 2 in shown
            val color = when {
                Synth.lit(n) -> if (black) 0xfff0805a else YELLOW
                black -> 0xff181a1e
                inside -> IVORY
                else -> 0xff6c6f74
            }
            if (black) box(c, x + w * .2f, map.top, x + w * .8f, map.top + map.height() * .6f, color)
            else box(c, x + 1, map.top, x + w - 1, map.bottom, color)
        }
    }

    private fun mapX(n: Int): Float {
        val k = n / 12 * 7 + STEPS.indexOfLast { it <= n % 12 } - FIRST_WHITE
        return map.left + (k + if (isBlack(n)) .5f else 0f) * map.width() / MAP_WHITES
    }

    /** The octave that brings the part around this place under the big keys. */
    fun octaveAt(x: Float): Int {
        val middle = (x - map.left) / map.width() * MAP_WHITES + FIRST_WHITE
        val base = if (Synth.drums()) 3 else 4
        return Math.round((middle - whites / 2f) / 7 - base).coerceIn(-3, 3)
    }

    fun noteAt(x: Float, y: Float): Int {
        val at = (x - keys.left) / keys.width() * whites
        if (y < keys.top + keys.height() * BLACK_H) {
            val edge = Math.round(at)
            val n = lowest + white(edge.coerceAtLeast(0)) - 1
            if (edge in 1 until whites && abs(at - edge) < BLACK_W / 2 && isBlack(n)) return n
        }
        return lowest + white(at.toInt().coerceIn(0, whites - 1))
    }

    /** As on a real key: further to the front is louder. */
    fun velocityAt(n: Int, y: Float): Float {
        val length = keys.height() * if (isBlack(n)) BLACK_H else 1f
        return .45f + .55f * ((y - keys.top) / length / .85f).coerceIn(0f, 1f)
    }

    private fun mark(c: Canvas, n: Int, x: Float, y: Float, w: Float, room: Float) {
        val (name, color) = DRUMS.getValue(n)
        label.textSize = w * .19f
        if (room > w) box(c, x - w * .1f, y - w * .45f, x + w * .1f, y - w * .25f, color)
        c.drawText(name, x, y, label)
    }

    private fun box(c: Canvas, l: Float, t: Float, r: Float, b: Float, color: Long) {
        paint.color = color.toInt()
        c.drawRect(l, t, r, b, paint)
    }

    private companion object {
        const val BLACK_W = .62f
        const val BLACK_H = .6f
        const val IVORY = 0xffe8e6dc
        const val YELLOW = 0xffffc24a
        const val MAP_WHITES = 52
        const val FIRST_WHITE = 12
        val STEPS = intArrayOf(0, 2, 4, 5, 7, 9, 11)
        val DRUMS = mapOf(36 to ("KICK" to 0xff7be08a), 38 to ("SNARE" to 0xff5ac8e0), 42 to ("HAT" to 0xffe0b000), 49 to ("CRASH" to 0xffb8a0f0))
        fun white(k: Int) = k / 7 * 12 + STEPS[k % 7]
        fun isBlack(n: Int) = n % 12 in intArrayOf(1, 3, 6, 8, 10)
    }
}
