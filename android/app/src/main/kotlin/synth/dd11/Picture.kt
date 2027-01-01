package synth.dd11

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Rect
import android.graphics.RectF

/** A picture made of big pixels, and where it is on the screen. */
class Picture(maxW: Int, maxH: Int) {
    val place = RectF()
    var w = maxW
        private set
    var h = 0
        private set
    private val pixels = IntArray(maxW * maxH)
    private val bitmap = Bitmap.createBitmap(maxW, maxH, Bitmap.Config.ARGB_8888)
    private val from = Rect()
    private val paint = Paint()

    fun fill(width: Int, draw: (IntArray) -> Int) {
        w = width
        h = draw(pixels)
        bitmap.setPixels(pixels, 0, w, 0, 0, w, h)
        from.set(0, 0, w, h)
    }

    fun put(x: Float, y: Float, scale: Float) = place.set(x, y, x + w * scale, y + h * scale)
    fun draw(c: Canvas) = c.drawBitmap(bitmap, from, place, paint)
    fun x(at: Float) = ((at - place.left) * w / place.width()).toInt()
    fun y(at: Float) = ((at - place.top) * h / place.height()).toInt()
}
