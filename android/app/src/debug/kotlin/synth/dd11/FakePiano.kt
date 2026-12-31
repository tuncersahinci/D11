package synth.dd11

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.media.midi.MidiDeviceService
import android.media.midi.MidiReceiver

/** A MIDI device to test with: adb shell am broadcast -n synth.dd11.android.debug/synth.dd11.FakePianoKeys --es hex "90 3c 64" */
class FakePiano : MidiDeviceService() {
    override fun onCreate() { super.onCreate(); on = this }
    override fun onGetInputPortReceivers(): Array<MidiReceiver> = emptyArray()
    companion object { var on: FakePiano? = null }
}

class FakePianoKeys : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        val bytes = intent.getStringExtra("hex")!!.trim().split(" ").map { it.toInt(16).toByte() }.toByteArray()
        FakePiano.on!!.outputPortReceivers[0].send(bytes, 0, bytes.size)
    }
}
