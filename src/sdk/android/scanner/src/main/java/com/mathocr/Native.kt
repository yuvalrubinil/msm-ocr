package com.mathocr

import android.content.Context
import android.graphics.Bitmap
import java.util.concurrent.ExecutorService
import java.util.concurrent.Executors

/** The C++; see jni.cpp. */
internal object Native {
    /**
     * False where the C++ can't load, such as on a 32-bit phone: it's built for 64-bit only.
     * Then nothing else here may be used, or the app crashes.
     */
    val loaded: Boolean = try {
        System.loadLibrary("mathocr_jni")
        true
    } catch (e: Throwable) { // UnsatisfiedLinkError, SecurityException
        android.util.Log.w("MathOcr", "Can't load the C++: msm-ocr doesn't run on this phone", e)
        false
    }

    /**
     * Runs the engine, and must never be shut down: the C++ libraries use OpenMP, which crashes the app
     * if its last thread ends and another starts.
     */
    val worker: ExecutorService = Executors.newSingleThreadExecutor { Thread(it, "mathocr") }

    private var engine = 0L

    /** Only on the worker. The model is loaded on first use, and stays loaded. */
    fun engine(context: Context): Long {
        if (engine == 0L) {
            fun asset(name: String) = context.assets.open("mathocr/$name").use { it.readBytes() }
            engine = newEngine(asset("symbols.param"), asset("symbols.bin"))
            check(engine != 0L) { "Can't load the model" }
        }
        return engine
    }

    private external fun newEngine(param: ByteArray, bin: ByteArray): Long
    external fun read(engine: Long, bitmap: Bitmap, scale: Double): String?

    external fun newFocus(): Long
    external fun deleteFocus(focus: Long)
    external fun look(focus: Long, engine: Long, bitmap: Bitmap, maxPieces: Int, latex: Array<String?>): DoubleArray?
    external fun tap(focus: Long, x: Double, y: Double, latex: Array<String?>): DoubleArray?

    external fun drawing(latex: String): String
    external fun newEditor(latex: String): Long
    external fun deleteEditor(editor: Long)
    external fun state(editor: Long): String
    external fun press(editor: Long, key: String)
    external fun place(editor: Long, row: Int, fraction: Int, bottom: Boolean, index: Int, selected: Boolean)
}
