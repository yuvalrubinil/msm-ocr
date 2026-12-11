package com.mathocr

import android.app.Activity
import android.content.Context
import android.content.Intent
import android.os.Bundle
import androidx.activity.result.contract.ActivityResultContract

/** One exercise that the user scanned. */
data class ScannedExercise(
    /** Such as `\frac{12}{36} = \frac{\square}{3}`, where `\square` is a blank. [MathExercise] draws it. */
    val latex: String,
    /** Did the user change what the camera read? */
    val edited: Boolean,
)

/**
 * Opens the scanner, and gives what the user scanned. Nothing, if they went back.
 *
 * ```
 * val scan = registerForActivityResult(ScanMath()) { exercises -> }
 * scan.launch()
 * ```
 *
 * @param labels other words for the scanner, by the names in mathocr.xml without "mathocr_".
 *     Or have strings of the same names in your app.
 */
class ScanMath(private val labels: Map<String, String> = emptyMap()) : ActivityResultContract<Unit, List<ScannedExercise>>() {
    override fun createIntent(context: Context, input: Unit): Intent {
        val bundle = Bundle()
        for ((name, word) in labels) bundle.putString(name, word)
        return Intent(context, ScannerActivity::class.java).putExtra(LABELS, bundle)
    }

    override fun parseResult(resultCode: Int, intent: Intent?): List<ScannedExercise> {
        val latex = intent?.getStringArrayExtra(LATEX)
        val edited = intent?.getBooleanArrayExtra(EDITED)
        if (resultCode != Activity.RESULT_OK || latex == null || edited == null) return emptyList()
        return latex.mapIndexed { i, s -> ScannedExercise(s, edited[i]) }
    }

    internal companion object {
        const val LABELS = "com.mathocr.labels"
        private const val LATEX = "com.mathocr.latex"
        private const val EDITED = "com.mathocr.edited"

        fun result(exercises: List<ScannedExercise>): Intent = Intent()
            .putExtra(LATEX, exercises.map { it.latex }.toTypedArray())
            .putExtra(EDITED, exercises.map { it.edited }.toBooleanArray())
    }
}
