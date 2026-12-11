package com.mathocr

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.ColorSpace
import android.graphics.Matrix
import android.media.ExifInterface
import android.net.Uri
import android.os.Build
import java.io.File
import java.io.IOException
import java.io.InputStream

/**
 * A photo, the right way up. Big photos are loaded at a half, a quarter... of their size to save memory.
 * width and height are the real size; scale is how many times larger that is than the bitmap.
 */
internal class Photo(val bitmap: Bitmap, val width: Int, val height: Int, val scale: Double) {
    companion object {
        private const val LONG_SIDE = 1600 // what the engine works at

        fun open(context: Context, uri: String): Photo = try {
            decode(context, uri)
        } catch (e: MathOcr.PhotoUnreadable) {
            throw e
        } catch (e: Exception) {
            throw MathOcr.PhotoUnreadable(e)
        } catch (e: OutOfMemoryError) {
            throw MathOcr.PhotoUnreadable(e)
        }

        private fun decode(context: Context, uri: String): Photo {
            val options = BitmapFactory.Options().apply { inJustDecodeBounds = true }
            stream(context, uri).use { BitmapFactory.decodeStream(it, null, options) }
            val (w, h) = options.outWidth to options.outHeight
            if (minOf(w, h) < 16 || maxOf(w, h) > minOf(w, h) * 20) throw MathOcr.PhotoUnreadable()

            options.inJustDecodeBounds = false
            options.inPreferredConfig = Bitmap.Config.ARGB_8888
            if (Build.VERSION.SDK_INT >= 26) options.inPreferredColorSpace = ColorSpace.get(ColorSpace.Named.SRGB)
            options.inSampleSize = 1
            while (maxOf(w, h) / (options.inSampleSize * 2) >= LONG_SIDE) options.inSampleSize *= 2
            val raw = stream(context, uri).use { BitmapFactory.decodeStream(it, null, options) } ?: throw MathOcr.PhotoUnreadable()

            val turn = orientation(context, uri)
            val upright = if (turn.isIdentity) raw else Bitmap.createBitmap(raw, 0, 0, raw.width, raw.height, turn, true)
            val swapped = (upright.width > upright.height) != (w > h)
            val bitmap = if (upright.config == Bitmap.Config.ARGB_8888) upright else upright.copy(Bitmap.Config.ARGB_8888, false)
            return Photo(bitmap, if (swapped) h else w, if (swapped) w else h, maxOf(w, h).toDouble() / maxOf(raw.width, raw.height))
        }

        /** How to turn the photo upright: phones often save it sideways, with a tag. */
        private fun orientation(context: Context, uri: String): Matrix {
            val tag = try {
                stream(context, uri).use { ExifInterface(it) }.getAttributeInt(ExifInterface.TAG_ORIENTATION, 1)
            } catch (e: IOException) {
                1
            }
            return Matrix().apply {
                when (tag) {
                    2 -> postScale(-1f, 1f)
                    3 -> postRotate(180f)
                    4 -> postScale(1f, -1f)
                    5 -> { postRotate(90f); postScale(-1f, 1f) }
                    6 -> postRotate(90f)
                    7 -> { postRotate(-90f); postScale(-1f, 1f) }
                    8 -> postRotate(-90f)
                }
            }
        }

        private fun stream(context: Context, uri: String): InputStream {
            val parsed = Uri.parse(uri)
            return when (parsed.scheme) {
                null -> File(uri).inputStream()
                "file", "content", "android.resource" -> context.contentResolver.openInputStream(parsed)
                else -> null
            } ?: throw MathOcr.PhotoUnreadable()
        }
    }
}
