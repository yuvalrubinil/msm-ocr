package com.mathocr.reactnative

import android.app.Activity
import android.content.Intent
import com.facebook.react.bridge.ActivityEventListener
import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.Promise
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReadableMap
import com.mathocr.MathOcr
import com.mathocr.ScanMath
import java.util.concurrent.atomic.AtomicReference

/** Lets JavaScript use the Kotlin SDK, in src/sdk/android. */
class MathOcrModule(private val context: ReactApplicationContext) : NativeMathOcrSpec(context), ActivityEventListener {
    private val waiting = AtomicReference<Promise?>()

    init {
        context.addActivityEventListener(this)
    }

    override fun invalidate() {
        context.removeActivityEventListener(this)
        super.invalidate()
    }

    override fun scanMath(labels: ReadableMap, promise: Promise) {
        val words = labels.toHashMap().entries
            .mapNotNull { (name, word) -> (word as? String)?.let { (if (name == "noCamera") "no_camera" else name) to it } }
            .toMap()
        val activity = context.currentActivity ?: return promise.reject("NO_ACTIVITY", "The app isn't on the screen")
        if (!waiting.compareAndSet(null, promise)) return promise.reject("SCANNER_BUSY", "The scanner is already open")
        activity.runOnUiThread {
            try {
                activity.startActivityForResult(ScanMath(words).createIntent(activity, Unit), REQUEST)
            } catch (e: Exception) {
                waiting.getAndSet(null)?.reject("NO_ACTIVITY", "Can't open the scanner", e)
            }
        }
    }

    override fun onActivityResult(activity: Activity, requestCode: Int, resultCode: Int, data: Intent?) {
        if (requestCode != REQUEST) return
        val out = Arguments.createArray()
        for (exercise in ScanMath().parseResult(resultCode, data)) {
            out.pushMap(Arguments.createMap().apply {
                putString("latex", exercise.latex)
                putBoolean("edited", exercise.edited)
            })
        }
        waiting.getAndSet(null)?.resolve(out)
    }

    override fun onNewIntent(intent: Intent) = Unit

    override fun readMath(uri: String, promise: Promise) {
        Thread { // it takes a moment
            try {
                promise.resolve(MathOcr.readJson(context, uri))
            } catch (e: MathOcr.PhotoUnreadable) {
                promise.reject("PHOTO_UNREADABLE", e.message, e)
            } catch (e: Exception) {
                promise.reject("MODEL_FAILED", e.message, e)
            }
        }.start()
    }

    companion object {
        const val NAME = "MathOcr"
        private const val REQUEST = 0x4D4F // any number that the app isn't likely to use
    }
}
