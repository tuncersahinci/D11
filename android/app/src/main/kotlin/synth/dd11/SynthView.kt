package synth.dd11

import android.annotation.SuppressLint
import android.app.Activity
import android.graphics.Canvas
import android.graphics.Rect
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View
import android.view.WindowInsets
import kotlin.math.min

@SuppressLint("ViewConstructor")
class SynthView(private val screen: Activity, private val session: Session, private val onPlayed: () -> Unit) : View(screen) {
    private val panel = Picture(Synth.W, Synth.FULL_H)
    private val bar = Picture(Synth.W, Synth.BAR_ROW * Synth.BAR_ROWS)
    private val piano = Piano()
    private var cutout = Rect()
    private var frame = 0
    private var played = 0
    private var excluded = Rect()

    private enum class Part { PANEL, LIST, BAR, MAP }
    private val notes = mutableMapOf<Int, Int>()
    private val holds = mutableMapOf<Int, Part>()
    private var listY = 0f
    private var listMoved = false
    private val hold = Runnable { Synth.barHold() }

    override fun onApplyWindowInsets(insets: WindowInsets): WindowInsets {
        val cut = insets.getInsets(WindowInsets.Type.displayCutout())
        cutout = Rect(cut.left, cut.top, cut.right, cut.bottom)
        return insets
    }

    override fun onDraw(canvas: Canvas) {
        if (frame++ % 2 == 0) arrange()
        canvas.drawColor(BACK)
        panel.draw(canvas)
        bar.draw(canvas)
        piano.draw(canvas)
        Synth.played().let { if (it != played) { played = it; onPlayed() } }
        postInvalidateOnAnimation()
    }

    private fun arrange() {
        val mm = resources.displayMetrics.run { xdpi.coerceIn(densityDpi * .75f, densityDpi * 1.35f) } / 25.4f      // some foldables report the other screen's
        val area = RectF(cutout.left.toFloat(), cutout.top.toFloat(), (width - cutout.right).toFloat(), (height - cutout.bottom).toFloat())
        val w = area.width()
        val full = w / Synth.W
        val narrow = area.height() > w
        val barScale = if (narrow) w / Synth.BAR_NARROW else full
        val mapHeight = if (narrow) 5 * mm else 6 * mm
        val barHeight = barScale * if (narrow) Synth.BAR_ROW * Synth.BAR_ROWS else Synth.BAR_ROW
        val roomy = area.height() - full * Synth.FULL_H - barHeight - mapHeight > 28 * mm

        Synth.roomy(roomy)
        panel.fill(Synth.W, Synth::drawPanel)
        val scale = min(full, (area.height() - mapHeight - 14 * mm) / (panel.h + Synth.BAR_ROW))
        panel.put(area.left + (w - panel.w * scale) / 2, area.top, scale)
        bar.fill(if (narrow && roomy) Synth.BAR_NARROW else Synth.W) { Synth.drawBar(it, if (narrow && roomy) Synth.BAR_NARROW else Synth.W) }
        val s = if (narrow && roomy) barScale else scale
        bar.put(area.left + (w - bar.w * s) / 2, panel.place.bottom, s)

        val rest = area.bottom - bar.place.bottom - mapHeight - mm
        piano.whites = (w / (9.5f * mm)).toInt().coerceIn(9, 29)
        piano.keys.set(area.left, area.bottom - min(rest, w / piano.whites * 5.7f), area.right, area.bottom)
        piano.map.set(area.left, piano.keys.top - mm - mapHeight, area.right, piano.keys.top - mm)
        val edge = Rect(0, piano.map.top.toInt(), width, height)
        if (edge != excluded) { excluded = edge; systemGestureExclusionRects = listOf(edge) }
    }

    private fun press(finger: Int, x: Float, y: Float) {
        val n = piano.noteAt(x, y)
        if (notes[finger] == n) return
        release(finger)
        notes[finger] = n
        Synth.note(n, piano.velocityAt(n, y), true)
    }

    private fun release(finger: Int) {
        val n = notes.remove(finger) ?: return
        if (n !in notes.values) Synth.note(n, 0f, false)
    }

    fun releaseAll() {
        notes.keys.toList().forEach(::release)
        holds.keys.toList().forEach { letGo(it, null) }
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(e: MotionEvent): Boolean {
        val i = e.actionIndex
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                if (e.actionMasked == MotionEvent.ACTION_DOWN) requestUnbufferedDispatch(e)
                touch(e.getPointerId(i), e.getX(i), e.getY(i))
            }
            MotionEvent.ACTION_MOVE -> for (k in 0 until e.pointerCount) {
                val id = e.getPointerId(k)
                if (id in notes) press(id, e.getX(k), e.getY(k)) else holds[id]?.let { drag(it, e.getX(k), e.getY(k)) }
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> {
                release(e.getPointerId(i))
                letGo(e.getPointerId(i), e.getX(i) to e.getY(i))
            }
            MotionEvent.ACTION_CANCEL -> releaseAll()
        }
        return true
    }

    private fun touch(id: Int, x: Float, y: Float) {
        if (y >= piano.keys.top) return press(id, x, y)
        val part = when {
            y >= piano.map.top -> Part.MAP
            bar.place.contains(x, y) -> Part.BAR
            !panel.place.contains(x, y) -> return
            panel.h == Synth.FULL_H && panel.x(x) in LIST_X && panel.y(y) in LIST_Y -> Part.LIST
            else -> Part.PANEL
        }
        if (part in holds.values || (part == Part.LIST || part == Part.PANEL) && holds.values.any { it == Part.LIST || it == Part.PANEL }) return
        holds[id] = part
        when (part) {
            Part.MAP -> Synth.setOctave(piano.octaveAt(x))
            Part.PANEL -> Synth.down(panel.x(x), panel.y(y))
            Part.LIST -> { listY = y; listMoved = false }
            Part.BAR -> { postDelayed(hold, 600); when (Synth.barDown(bar.x(x), bar.y(y))) {
                Synth.TAP_RECORD -> session.toggleRecording()
                Synth.TAP_STATUS -> if (hasWindowFocus()) session.shareLast(screen)      // not another window over an open one
                Synth.TAP_PIANO -> if (hasWindowFocus()) session.pianoTapped(screen)
            } }
        }
    }

    private fun drag(part: Part, x: Float, y: Float) {
        when (part) {
            Part.MAP -> Synth.setOctave(piano.octaveAt(x))
            Part.PANEL -> Synth.move(panel.x(x), panel.y(y))
            Part.BAR -> Synth.barMove(bar.x(x))
            Part.LIST -> {
                val row = 18 * panel.place.height() / panel.h
                val rows = ((listY - y) / row).toInt()
                if (rows == 0) return
                Synth.scroll(rows)
                listY -= rows * row
                listMoved = true
            }
        }
    }

    private fun letGo(id: Int, at: Pair<Float, Float>?) {
        when (holds.remove(id) ?: return) {
            Part.MAP -> {}
            Part.BAR -> { removeCallbacks(hold); Synth.barUp() }
            Part.PANEL -> Synth.up()
            Part.LIST -> if (at != null && !listMoved) { Synth.down(panel.x(at.first), panel.y(at.second)); Synth.up() }
        }
    }

    private companion object {
        const val BACK = 0xff181a1e.toInt()
        val LIST_X = 106 until 233
        val LIST_Y = 34 until 182
    }
}
