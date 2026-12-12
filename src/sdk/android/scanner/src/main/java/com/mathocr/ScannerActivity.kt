package com.mathocr

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.core.view.WindowCompat

/** Opened by [ScanMath]. */
internal class ScannerActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        if (!MathOcr.isSupported()) return finish() // as if the user went back, rather than crash
        enableEdgeToEdge()
        val bars = WindowCompat.getInsetsController(window, window.decorView)
        val labels = intent.getBundleExtra(ScanMath.LABELS)
        setContent {
            Scanner(
                labels = labels?.keySet().orEmpty().associateWith { labels?.getString(it).orEmpty() },
                onResult = {
                    setResult(RESULT_OK, ScanMath.result(it))
                    finish()
                },
                onCancel = ::finish,
                onBackground = { light ->
                    bars.isAppearanceLightStatusBars = light
                    bars.isAppearanceLightNavigationBars = light
                },
            )
        }
    }
}
