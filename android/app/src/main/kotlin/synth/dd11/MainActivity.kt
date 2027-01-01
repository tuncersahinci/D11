package synth.dd11

import android.app.Activity
import android.media.AudioManager
import android.os.Bundle
import android.util.Log
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager

class MainActivity : Activity() {
    private lateinit var view: SynthView
    private lateinit var session: Session
    private val stayOn = Runnable { window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON) }

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        session = Session.of(this)
        view = SynthView(this, session, ::keepScreenOn)
        window.attributes.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
        window.setDecorFitsSystemWindows(false)
        setContentView(view)
        volumeControlStream = AudioManager.STREAM_MUSIC
        if (BuildConfig.DEBUG) logSound()
    }

    override fun onStart() {
        super.onStart()
        session.enter()
        keepScreenOn()
    }

    override fun onRequestPermissionsResult(code: Int, asked: Array<String>, answers: IntArray) {
        if (code == BluetoothPiano.ASKED && answers.isNotEmpty()) session.bluetoothAnswered(this)
    }

    override fun onStop() {
        view.releaseAll()
        session.leave()
        super.onStop()
    }

    override fun onDestroy() {
        view.removeCallbacks(stayOn)
        super.onDestroy()
    }

    override fun onWindowFocusChanged(focused: Boolean) {
        if (!focused) return view.releaseAll()
        window.insetsController?.apply {
            systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            hide(WindowInsets.Type.systemBars())
        }
    }

    /** Playing a connected piano doesn't touch the screen, so the screen stays on until nothing was played for a while. */
    private fun keepScreenOn() {
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        view.removeCallbacks(stayOn)
        view.postDelayed(stayOn, 10 * 60_000)
    }

    private fun logSound() {
        if (isDestroyed) return
        Log.i("dd11", Synth.describe())
        view.postDelayed(::logSound, 1000)
    }
}
