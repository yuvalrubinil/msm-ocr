package com.mathocr.example

import android.os.Bundle
import android.util.Log
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.launch
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicText
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.mathocr.MathExercise
import com.mathocr.ScanMath
import com.mathocr.ScannedExercise

/** Opens the scanner, and shows what it returned. */
class MainActivity : ComponentActivity() {
    private var exercises by mutableStateOf(emptyList<ScannedExercise>())

    private val scan = registerForActivityResult(ScanMath()) {
        Log.i("MATHOCR", it.toString())
        exercises = it
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        setContent {
            Column(Modifier.fillMaxSize().background(Color(0xFFF2F2F7)).safeDrawingPadding().padding(20.dp), Arrangement.spacedBy(16.dp)) {
                BasicText("Exercises", style = TextStyle(Color.Black, 34.sp, FontWeight.Bold))
                LazyColumn(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                    items(exercises) {
                        MathExercise(it.latex, Modifier.fillMaxWidth().height(140.dp).background(Color.White, RoundedCornerShape(26.dp)).padding(14.dp), 34.dp)
                    }
                }
                Box(Modifier.fillMaxWidth().height(54.dp).clip(RoundedCornerShape(27.dp)).background(Color(0xFF007AFF)).clickable { scan.launch() }, Alignment.Center) {
                    BasicText("Scan", style = TextStyle(Color.White, 18.sp, FontWeight.SemiBold))
                }
            }
        }
    }
}
