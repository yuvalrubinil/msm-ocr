package com.mathocr

import android.content.Context
import org.json.JSONObject
import java.util.concurrent.ExecutionException

/** Reads a photo, without the scanner. */
object MathOcr {
    class PhotoUnreadable internal constructor(cause: Throwable? = null) : Exception("Can't read the photo", cause)

    /** x, y, width and height, in pixels of the upright photo. */
    data class Box(val x: Int, val y: Int, val width: Int, val height: Int)

    /** @property confidence that of the least certain symbol, 0 to 1 */
    data class Exercise(val latex: String, val box: Box, val confidence: Float)

    /** @property width of the upright photo */
    data class Page(val width: Int, val height: Int, val exercises: List<Exercise>)

    /**
     * Every exercise in a photo of a worksheet. Nothing leaves the device.
     *
     * This takes a moment: don't call it on the main thread.
     *
     * @param uri a file:// or content:// address, or a path
     */
    @Throws(PhotoUnreadable::class)
    fun read(context: Context, uri: String): Page {
        val page = JSONObject(readJson(context, uri))
        val list = page.getJSONArray("exercises")
        return Page(page.getInt("width"), page.getInt("height"), List(list.length()) {
            val e = list.getJSONObject(it)
            val b = e.getJSONArray("box")
            Exercise(e.getString("latex"), Box(b.getInt(0), b.getInt(1), b.getInt(2), b.getInt(3)), e.getDouble("confidence").toFloat())
        })
    }

    /**
     * Does msm-ocr run on this phone? Not on a 32-bit one. Where it doesn't, the scanner gives nothing,
     * and [read] throws [UnsupportedOperationException].
     */
    @JvmStatic
    fun isSupported(): Boolean = Native.loaded

    /** The same as JSON: `{"width", "height", "exercises": [{"latex", "box": [x, y, width, height], "confidence"}]}` */
    @Throws(PhotoUnreadable::class)
    fun readJson(context: Context, uri: String): String {
        if (!isSupported()) throw UnsupportedOperationException("msm-ocr doesn't run on this phone")
        val app = context.applicationContext
        try {
            return Native.worker.submit<String> {
                val photo = Photo.open(app, uri)
                val json = Native.read(Native.engine(app), photo.bitmap, photo.scale) ?: throw PhotoUnreadable()
                "{\"width\": ${photo.width}, \"height\": ${photo.height}, " + json.substring(1)
            }.get()
        } catch (e: ExecutionException) {
            throw if (e.cause is IllegalStateException) e.cause!! else PhotoUnreadable(e.cause)
        }
    }
}
