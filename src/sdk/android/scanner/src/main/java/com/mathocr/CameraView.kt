package com.mathocr

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Bitmap
import android.util.Log
import android.util.Size
import android.widget.FrameLayout
import androidx.camera.core.Camera
import androidx.camera.core.CameraSelector
import androidx.camera.core.FocusMeteringAction
import androidx.camera.core.ImageAnalysis
import androidx.camera.core.ImageProxy
import androidx.camera.core.Preview
import androidx.camera.core.UseCase
import androidx.camera.core.UseCaseGroup
import androidx.camera.core.resolutionselector.ResolutionSelector
import androidx.camera.core.resolutionselector.ResolutionStrategy
import androidx.camera.lifecycle.ProcessCameraProvider
import androidx.camera.view.PreviewView
import androidx.compose.ui.geometry.Rect
import androidx.core.content.ContextCompat
import androidx.lifecycle.LifecycleOwner

/** The exercise the camera is pointed at. The box is 0 to 1, across and down the view. */
internal class Seen(val latex: String, val box: Rect, val tapped: Boolean)

/** The back camera. Reads what it shows, over and over. */
@SuppressLint("ViewConstructor")
internal class CameraView(
    context: Context,
    private val owner: LifecycleOwner,
    private val onSeen: (Seen?) -> Unit,
    private val onFail: () -> Unit,
) : FrameLayout(context) {
    /** Keep showing the camera, but stop reading. */
    @Volatile var paused = false

    private val preview = PreviewView(context).apply { implementationMode = PreviewView.ImplementationMode.COMPATIBLE }
    private val main = ContextCompat.getMainExecutor(context)
    private val focus = Native.newFocus()
    private var released = false
    private var provider: ProcessCameraProvider? = null
    private var camera: Camera? = null
    private var running: List<UseCase> = emptyList()

    init {
        addView(preview, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT))
    }

    override fun onAttachedToWindow() {
        super.onAttachedToWindow()
        post(::start)
    }

    override fun onSizeChanged(w: Int, h: Int, oldW: Int, oldH: Int) {
        super.onSizeChanged(w, h, oldW, oldH)
        post(::start)
    }

    override fun onDetachedFromWindow() {
        stop()
        super.onDetachedFromWindow()
    }

    /** For good. */
    fun release() {
        stop()
        released = true
        Native.worker.execute { Native.deleteFocus(focus) } // after whatever it's reading now
    }

    /** Aims the camera's focus and exposure at one place, and reads the exercise there. x and y are 0 to 1. */
    fun tap(x: Float, y: Float) {
        if (released) return
        val point = preview.meteringPointFactory.createPoint(x * width, y * height)
        camera?.cameraControl?.startFocusAndMetering(FocusMeteringAction.Builder(point).build())
        val latex = arrayOfNulls<String>(1)
        onSeen(seen(Native.tap(focus, x.toDouble(), y.toDouble(), latex), latex))
    }

    private fun start() {
        if (released || !isAttachedToWindow || width == 0 || height == 0) return
        val future = ProcessCameraProvider.getInstance(context)
        future.addListener({
            try {
                provider = future.get()
                bind()
            } catch (e: Exception) {
                fail(e)
            }
        }, main)
    }

    private fun bind() {
        if (released || !isAttachedToWindow) return
        val viewPort = preview.viewPort ?: return // not laid out yet
        stop()
        val rotation = preview.display.rotation
        val show = Preview.Builder().setTargetRotation(rotation).build()
        show.surfaceProvider = preview.surfaceProvider
        val size = ResolutionStrategy(Size(1600, 1200), ResolutionStrategy.FALLBACK_RULE_CLOSEST_HIGHER_THEN_LOWER)
        val read = ImageAnalysis.Builder()
            .setTargetRotation(rotation)
            .setResolutionSelector(ResolutionSelector.Builder().setResolutionStrategy(size).build())
            .setOutputImageFormat(ImageAnalysis.OUTPUT_IMAGE_FORMAT_RGBA_8888)
            .setOutputImageRotationEnabled(true)
            .setBackpressureStrategy(ImageAnalysis.STRATEGY_KEEP_ONLY_LATEST) // frames that come while reading are skipped
            .build()
        read.setAnalyzer(Native.worker, ::read)
        running = listOf(show, read)
        // The view port makes what's read the same as what's shown.
        val group = UseCaseGroup.Builder().addUseCase(show).addUseCase(read).setViewPort(viewPort).build()
        camera = provider?.bindToLifecycle(owner, CameraSelector.DEFAULT_BACK_CAMERA, group)
    }

    /** Stops only our own use of the camera: the app may use it too. */
    private fun stop() {
        if (running.isNotEmpty()) provider?.unbind(*running.toTypedArray())
        running = emptyList()
        camera = null
    }

    /** On the worker. */
    private fun read(frame: ImageProxy) {
        if (paused) return frame.close()
        val engine = try {
            Native.engine(context)
        } catch (e: Exception) {
            frame.close()
            main.execute {
                stop()
                fail(e)
            }
            return
        }
        try {
            val bitmap = frame.use(::visible)
            val latex = arrayOfNulls<String>(1)
            val seen = seen(Native.look(focus, engine, bitmap, MAX_PIECES, latex), latex)
            main.execute { if (!released && !paused) onSeen(seen) }
        } catch (e: Exception) {
            Log.w(TAG, "A bad frame. The next may be fine.", e)
        } catch (e: OutOfMemoryError) {
            Log.w(TAG, "No memory for this frame", e)
        }
    }

    private fun visible(frame: ImageProxy): Bitmap {
        val all = frame.toBitmap()
        val crop = frame.cropRect
        if (!crop.intersect(0, 0, all.width, all.height)) return all
        return Bitmap.createBitmap(all, crop.left, crop.top, crop.width(), crop.height())
    }

    private fun seen(found: DoubleArray?, latex: Array<String?>): Seen? {
        val (x, y, w, h) = found?.map { it.toFloat() } ?: return null
        return Seen(latex[0] ?: return null, Rect(x, y, x + w, y + h), found[4] != 0.0)
    }

    private fun fail(e: Exception) {
        Log.e(TAG, "The camera isn't working", e)
        onFail()
    }

    private companion object {
        const val TAG = "MathOcr"
        const val MAX_PIECES = 500 // more than on any worksheet that's close enough to read
    }
}
