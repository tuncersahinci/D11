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
        present().forEach { connect(it) }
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

    fun hears(id: Int) = id in open

    /** Android refuses to open a device that it has only just announced, so a refusal is asked again. */
    private fun connect(info: MidiDeviceInfo, tries: Int = 10) {
        if (!running || info.outputPortCount == 0 || info.id in open) return
        manager.openDevice(info, { device ->
            if (device != null) listen(device) else if (tries > 0) main.postDelayed({ if (info in present()) connect(info, tries - 1) }, 200)
        }, main)
    }

    fun listen(device: MidiDevice) {
        val info = device.info
        if (!running || info.id in open) return device.close()
        open[info.id] = device
        repeat(info.outputPortCount) { device.openOutputPort(it)?.connect(receiver) }
        report()
    }

    private fun present() = manager.getDevicesForTransport(MidiManager.TRANSPORT_MIDI_BYTE_STREAM)

    private fun report() = changed(open.values.map { it.info.properties.run { getString(MidiDeviceInfo.PROPERTY_NAME) ?: getString(MidiDeviceInfo.PROPERTY_PRODUCT) } ?: "KEYBOARD" })
}
