package synth.dd11

import android.Manifest.permission.BLUETOOTH_CONNECT
import android.Manifest.permission.BLUETOOTH_SCAN
import android.annotation.SuppressLint
import android.app.Activity
import android.app.AlertDialog
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanFilter
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.SharedPreferences
import android.content.pm.PackageManager.PERMISSION_GRANTED
import android.media.midi.MidiDevice
import android.media.midi.MidiDeviceInfo
import android.media.midi.MidiManager
import android.os.Handler
import android.os.Looper
import android.os.ParcelUuid

/** Finds a Bluetooth piano and keeps it connected. MidiInput listens to it through the same connection. */
@SuppressLint("MissingPermission")
class BluetoothPiano(private val context: Context, private val prefs: SharedPreferences, private val input: MidiInput, private val changed: () -> Unit) {
    private enum class State { IDLE, WAITING, LOOKING, CONNECTING }      // WAITING: for the piano of last time, without a word

    private val midi = context.getSystemService(MidiManager::class.java)
    private val bluetooth: BluetoothManager? = context.getSystemService(BluetoothManager::class.java)
    private val adapter: BluetoothAdapter? = bluetooth?.adapter
    private val main = Handler(Looper.getMainLooper())
    private val found = linkedMapOf<String, Pair<BluetoothDevice, String>>()
    private var state = State.IDLE
    private var screen: Activity? = null
    private var held: MidiDevice? = null
    private var piano: BluetoothDevice? = null
    private var attempt = 0
    private var running = false
    private var pairing = false

    val busy get() = if (pairing) "PAIR IT ABOVE" else when (state) { State.LOOKING -> "LOOKING..."; State.CONNECTING -> "CONNECTING..."; else -> null }

    private val scan = object : ScanCallback() {
        override fun onScanResult(type: Int, r: ScanResult) {
            val first = found.isEmpty()
            found[r.device.address] = r.device to (r.scanRecord?.deviceName ?: r.device.name ?: "Piano")
            if (state == State.WAITING && r.device.address == prefs.getString(LAST, null)) connect(r.device)
            else if (state == State.LOOKING && first) { main.removeCallbacks(done); main.postDelayed(done, 1500) }      // others may be near
        }
        override fun onScanFailed(error: Int) { if (state == State.LOOKING) done.run() }
    }

    private val done = Runnable {
        val on = screen
        rest()
        if (on == null || on.isDestroyed) return@Runnable
        val all = found.values.toList()
        when (all.size) {
            0 -> dialog(on).setTitle("No Bluetooth piano found")
                .setMessage("Check that the piano is on, that its Bluetooth is on, and that no other app or phone is connected to it. It does not need pairing in Android's settings.")
                .setPositiveButton("OK", null).show()
            1 -> connect(all[0].first)
            else -> dialog(on).setTitle("Which piano?").setItems(all.map { it.second }.toTypedArray()) { _, i -> if (running) connect(all[i].first) }.show()
        }
    }

    /** Some pianos want to be paired. Android asks that in a notification, easily missed in a full screen app. */
    private val news = object : BroadcastReceiver() {
        override fun onReceive(c: Context, i: Intent) {
            if (i.action == BluetoothAdapter.ACTION_STATE_CHANGED) return when (i.getIntExtra(BluetoothAdapter.EXTRA_STATE, 0)) {
                BluetoothAdapter.STATE_TURNING_OFF, BluetoothAdapter.STATE_ON -> hangUp()
                else -> {}
            }
            pairing = i.getIntExtra(BluetoothDevice.EXTRA_BOND_STATE, 0) == BluetoothDevice.BOND_BONDING && (held != null || state == State.CONNECTING)
            changed()
        }
    }

    private val gone = object : MidiManager.DeviceCallback() {
        override fun onDeviceRemoved(info: MidiDeviceInfo) {
            if (info.id != held?.info?.id) return
            hangUp()
        }
    }

    fun start() {
        running = true
        midi.registerDeviceCallback(MidiManager.TRANSPORT_MIDI_BYTE_STREAM, main::post, gone)
        context.registerReceiver(news, IntentFilter(BluetoothDevice.ACTION_BOND_STATE_CHANGED).apply { addAction(BluetoothAdapter.ACTION_STATE_CHANGED) }, Context.RECEIVER_EXPORTED)
        rest()
    }

    fun stop() {
        running = false
        midi.unregisterDeviceCallback(gone)
        context.unregisterReceiver(news)
        pairing = false
        hangUp()
    }

    fun tap(on: Activity) {
        val device = held
        when {
            device != null && state == State.IDLE && !works(device) -> { hangUp(); look(on) }
            device != null && state == State.IDLE -> dialog(on).setTitle(device.info.properties.getString(MidiDeviceInfo.PROPERTY_NAME) ?: "Piano")
                .setMessage("Connected over Bluetooth, and again by itself next time.")
                .setPositiveButton("OK", null).setNegativeButton("Disconnect") { _, _ -> forget() }
                .setNeutralButton("Reconnect") { _, _ -> hangUp(); look(on) }.show()
            state == State.LOOKING -> rest()
            state == State.CONNECTING -> {}
            !allowed() -> on.requestPermissions(NEEDED, ASKED)
            else -> look(on)
        }
    }

    /** After the user answered Android's question about Bluetooth. */
    fun answered(on: Activity) {
        if (allowed()) return look(on)
        dialog(on).setTitle("Bluetooth piano").setMessage("To find a piano the app needs the \"Nearby devices\" permission. It can be allowed in Android's settings for this app.").setPositiveButton("OK", null).show()
    }

    private fun look(on: Activity) {
        if (adapter == null) return dialog(on).setTitle("This device has no Bluetooth").setPositiveButton("OK", null).show().let {}
        if (!adapter.isEnabled) return on.startActivity(Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE))
        quiet()
        found.clear()
        screen = on
        become(State.LOOKING)
        main.postDelayed(done, 12_000)
        listen(ScanSettings.SCAN_MODE_LOW_LATENCY)
    }

    private fun connect(piano: BluetoothDevice) {
        quiet()
        become(State.CONNECTING)
        val mine = ++attempt
        main.postDelayed({ if (mine == attempt && state == State.CONNECTING) hangUp() }, 10_000)
        midi.openBluetoothDevice(piano, { device ->
            if (mine != attempt || !running) return@openBluetoothDevice device?.close() ?: Unit
            if (device == null) return@openBluetoothDevice rest()
            held = device
            this.piano = piano
            awaitLink(piano, mine)
        }, main)
    }

    /** Android hands out the MIDI device before the piano has answered. */
    private fun awaitLink(piano: BluetoothDevice, mine: Int) {
        if (mine != attempt) return
        if (!linked(piano)) return main.postDelayed({ awaitLink(piano, mine) }, 200).let {}
        input.listen(held ?: return)
        prefs.edit().putString(LAST, piano.address).apply()
        become(State.IDLE)
    }

    private fun forget() {
        prefs.edit().remove(LAST).apply()
        hangUp()
    }

    private fun hangUp() {
        held?.let { input.drop(it.info.id); it.close() }      // the piano hangs up when nobody has it open
        held = null
        piano = null
        rest()
    }

    private fun rest() {
        quiet()
        attempt++
        val wait = running && held == null && prefs.contains(LAST) && allowed() && adapter?.isEnabled == true
        pairing = pairing && held != null
        if (wait) listen(ScanSettings.SCAN_MODE_BALANCED)
        become(if (wait) State.WAITING else State.IDLE)
    }

    private fun quiet() {
        main.removeCallbacks(done)
        screen = null
        if (state == State.WAITING || state == State.LOOKING) runCatching { adapter?.bluetoothLeScanner?.stopScan(scan) }
    }

    private fun listen(mode: Int) {
        adapter?.bluetoothLeScanner?.startScan(listOf(ScanFilter.Builder().setServiceUuid(MIDI).build()), ScanSettings.Builder().setScanMode(mode).build(), scan)
    }

    private fun linked(piano: BluetoothDevice) = bluetooth?.getConnectionState(piano, BluetoothProfile.GATT) == BluetoothProfile.STATE_CONNECTED
    private fun works(device: MidiDevice) = input.hears(device.info.id) && piano?.let(::linked) == true
    private fun become(s: State) { state = s; changed() }
    private fun allowed() = NEEDED.all { context.checkSelfPermission(it) == PERMISSION_GRANTED }
    private fun dialog(on: Activity) = AlertDialog.Builder(on, android.R.style.Theme_DeviceDefault_Dialog_Alert)

    companion object {
        const val ASKED = 1
        private const val LAST = "bluetooth"
        private val NEEDED = arrayOf(BLUETOOTH_SCAN, BLUETOOTH_CONNECT)
        private val MIDI = ParcelUuid.fromString("03B80E5A-EDE8-4B33-A751-6CE34EC4C700")
    }
}
