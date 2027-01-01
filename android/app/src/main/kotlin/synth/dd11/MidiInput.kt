package synth.dd11

import android.content.Context
import android.media.midi.MidiDevice
import android.media.midi.MidiDeviceInfo
import android.media.midi.MidiManager
import android.media.midi.MidiReceiver
import android.os.Handler
import android.os.Looper

/** Listens to every MIDI device that is connected, and to those plugged in later. */
class MidiInput(context: Context, private val changed: (List<String>) -> Unit) {
    private val manager = context.getSystemService(MidiManager::class.java)
    private val main = Handler(Looper.getMainLooper())
    private val open = mutableMapOf<Int, MidiDevice>()
    private var running = false

    private val receiver = object : MidiReceiver() {
        override fun onSend(msg: ByteArray, offset: Int, count: Int, timestamp: Long) = Synth.midi(msg, offset, count)
    }

    private val callback = object : MidiManager.DeviceCallback() {
        override fun onDeviceAdded(info: MidiDeviceInfo) = connect(info)
        override fun onDeviceRemoved(info: MidiDeviceInfo) = drop(info.id)
    }

    fun start() {
        running = true
        manager.registerDeviceCallback(MidiManager.TRANSPORT_MIDI_BYTE_STREAM, main::post, callback)
        manager.getDevicesForTransport(MidiManager.TRANSPORT_MIDI_BYTE_STREAM).forEach(::connect)
        report()
    }

    fun stop() {
        running = false
        manager.unregisterDeviceCallback(callback)
        open.values.forEach { it.close() }
        open.clear()
    }

    fun drop(id: Int) {
        open.remove(id)?.close()
        Synth.midiOff()
        report()
    }

    private fun connect(info: MidiDeviceInfo) {
        if (info.outputPortCount == 0) return
        manager.openDevice(info, { device ->
            if (device == null) return@openDevice
            if (!running || info.id in open) return@openDevice device.close()
            open[info.id] = device
            repeat(info.outputPortCount) { device.openOutputPort(it)?.connect(receiver) }
            report()
        }, main)
    }

    private fun report() = changed(open.values.map { it.info.properties.run { getString(MidiDeviceInfo.PROPERTY_NAME) ?: getString(MidiDeviceInfo.PROPERTY_PRODUCT) } ?: "KEYBOARD" })
}
