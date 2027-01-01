package synth.dd11

object Synth {
    const val W = 480
    const val FULL_H = 206
    const val BAR_NARROW = 240
    const val BAR_ROW = 26
    const val BAR_ROWS = 2
    const val TAP_RECORD = 1
    const val TAP_STATUS = 2
    const val TAP_PIANO = 3

    init { System.loadLibrary("dd11") }

    external fun init(files: String, state: String)
    external fun state(): String
    external fun start()
    external fun stop()
    external fun note(n: Int, vel: Float, on: Boolean)
    external fun midi(bytes: ByteArray, at: Int, count: Int)
    external fun midiOff()
    external fun status(text: String, connected: Boolean)
    external fun roomy(on: Boolean)
    external fun drawPanel(out: IntArray): Int
    external fun drawBar(out: IntArray, w: Int): Int
    external fun down(x: Int, y: Int)
    external fun move(x: Int, y: Int)
    external fun up()
    external fun scroll(rows: Int)
    external fun barDown(x: Int, y: Int): Int
    external fun barMove(x: Int)
    external fun barHold()
    external fun barUp()
    external fun octave(): Int
    external fun setOctave(o: Int)
    external fun drums(): Boolean
    external fun lit(n: Int): Boolean
    external fun played(): Int
    external fun record(path: String): Boolean
    external fun recordStop()
    external fun recording(): Boolean
    external fun rate(): Int
    external fun describe(): String
}
