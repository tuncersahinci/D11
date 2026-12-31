package synth.dd11

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.os.SystemClock
import android.view.MotionEvent
import android.view.inspector.WindowInspector
import kotlin.random.Random

/** Touches only this app, unlike `monkey`, which also finds the airplane mode. Several fingers at once, which `input` can't do: --es at "100,1500 260,1500" puts them down, --es at "" lifts them all, --ei random 5000 plays wildly. */
class FakeFingers : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        val random = intent.getIntExtra("random", 0)
        if (random > 0) return play(random)
        val at = intent.getStringExtra("at").orEmpty().split(" ").filter { it.isNotBlank() }.map { p -> p.split(",").map { it.toFloat() } }
        if (at.isEmpty()) lift() else press(at)
    }

    private fun play(times: Int) {
        val view = WindowInspector.getGlobalWindowViews().last()
        val r = Random(times)
        fun step(left: Int) {
            lift()
            if (left == 0) return
            if (!view.hasWindowFocus()) return view.postDelayed({ step(left) }, 500).let {}
            press(List(r.nextInt(1, 6)) { listOf(r.nextFloat() * view.width, r.nextFloat() * view.height) }.filterNot { it[1] / view.height in .33f..<.39f }.ifEmpty { listOf(listOf(9f, view.height - 9f)) })      // not on SHARE (portrait)
            view.postDelayed({ step(left - 1) }, r.nextLong(12))
        }
        step(times)
    }

    private fun press(at: List<List<Float>>) = send(at, false)
    private fun lift() = send(emptyList(), true)

    private fun send(at: List<List<Float>>, lift: Boolean) {
        if (!lift) down = at
        val order = if (lift) down.indices.reversed() else down.indices
        for (i in order) {
            val now = SystemClock.uptimeMillis()
            val props = Array(i + 1) { MotionEvent.PointerProperties().apply { id = it } }
            val coords = Array(i + 1) { MotionEvent.PointerCoords().apply { x = down[it][0]; y = down[it][1]; pressure = 1f } }
            val action = when {
                i == 0 -> if (lift) MotionEvent.ACTION_UP else MotionEvent.ACTION_DOWN
                else -> (if (lift) MotionEvent.ACTION_POINTER_UP else MotionEvent.ACTION_POINTER_DOWN) or (i shl MotionEvent.ACTION_POINTER_INDEX_SHIFT)
            }
            val e = MotionEvent.obtain(now, now, action, i + 1, props, coords, 0, 0, 1f, 1f, 0, 0, 0, 0)
            WindowInspector.getGlobalWindowViews().last().dispatchTouchEvent(e)
            e.recycle()
        }
    }

    private companion object { var down = emptyList<List<Float>>() }
}
