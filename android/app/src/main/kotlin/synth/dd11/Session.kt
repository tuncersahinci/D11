package synth.dd11

import android.app.Activity
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Handler
import android.os.Looper
import java.io.File
import kotlin.concurrent.thread

/** Sound, MIDI and recording, for as long as any screen of the app shows: Android may start a new one before it stops the old. */
class Session private constructor(private val context: Context) {
    private val prefs = context.getSharedPreferences("dd11", Context.MODE_PRIVATE)
    private val main = Handler(Looper.getMainLooper())
    private val midi = MidiInput(context) { if (it != names) { names = it; showNames() } }
    private val bluetooth: BluetoothPiano = BluetoothPiano(context, prefs, midi::drop) { report() }
    private val take = File(context.cacheDir, "take.pcm")
    private var names = emptyList<String>()
    private var screens = 0
    private var last: Uri? = null
    private var message: String? = null
    private var greeting = ""
    private val greeted = Runnable { greeting = ""; report() }

    init { Synth.init(context.filesDir.path, prefs.getString("state", "")!!) }

    fun enter() {
        if (screens++ > 0) return
        Synth.start()
        midi.start()
        bluetooth.start()
    }

    fun leave() {
        if (--screens > 0) return
        if (Synth.recording()) finishTake()
        bluetooth.stop()
        midi.stop()
        Synth.stop()
        prefs.edit().putString("state", Synth.state()).apply()
    }

    fun toggleRecording() {
        if (Synth.recording()) return finishTake()
        last = null
        message = null
        if (!Synth.record(take.path)) say("CAN'T RECORD NOW")
        report()
    }

    private fun finishTake() {
        val rate = Synth.rate()
        Synth.recordStop()
        val pcm = File(context.cacheDir, "take-${System.nanoTime()}.pcm")
        take.renameTo(pcm)
        say("SAVING...")
        thread {
            val saved = runCatching { Takes.save(context, pcm, rate) }
            pcm.delete()
            main.post {
                last = saved.getOrNull()
                say(if (last != null) "SAVED: SHARE" else "COULD NOT SAVE")
            }
        }
    }

    fun pianoTapped(on: Activity) = bluetooth.tap(on)

    fun bluetoothAnswered(on: Activity) = bluetooth.answered(on)

    fun shareLast(from: Context) {
        val uri = last ?: return
        val send = Intent(Intent.ACTION_SEND).setType("audio/mp4").putExtra(Intent.EXTRA_STREAM, uri).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
        from.startActivity(Intent.createChooser(send, null))
    }

    private fun say(text: String) {
        message = text
        report()
        main.postDelayed({ if (message == text) { message = null; last = null; report() } }, 15_000)
    }

    private fun showNames() {
        greeting = names.joinToString(", ")
        main.removeCallbacks(greeted)
        main.postDelayed(greeted, 4000)
        report()
    }

    private fun report() = Synth.status(message ?: bluetooth.busy ?: greeting, names.isNotEmpty())

    companion object {
        private var one: Session? = null
        fun of(context: Context) = one ?: Session(context.applicationContext).also { one = it }
    }
}
