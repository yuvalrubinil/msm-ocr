package com.mathocr

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.RememberObserver
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import org.json.JSONObject

/** An exercise while the user fixes it; see editor.h. */
internal class Editor(latex: String) : RememberObserver {
    class State(json: JSONObject) {
        val sum = Sum(json)
        val latex: String = json.getString("latex") // empty if there's nothing left
        val off = json.getJSONArray("off").let { all -> List(all.length()) { all.getString(it) } } // keys that can't be pressed
        val caret = Caret(json.getInt("row"), json.getInt("fraction"), json.getBoolean("bottom"), json.getInt("index"), json.getBoolean("selected"))
    }

    private var native = Native.newEditor(latex)
    var state by mutableStateOf(load())
        private set

    fun press(key: String) {
        if (native == 0L) return
        Native.press(native, key)
        state = load()
    }

    fun place(caret: Caret) {
        if (native == 0L) return
        Native.place(native, caret.row, caret.fraction, caret.bottom, caret.index, caret.selected)
        state = load()
    }

    private fun load() = State(JSONObject(Native.state(native)))

    override fun onRemembered() = Unit
    override fun onForgotten() = close()
    override fun onAbandoned() = close()

    private fun close() {
        if (native != 0L) Native.deleteEditor(native)
        native = 0
    }
}

private val Keys = listOf(
    listOf("7", "8", "9", "÷", "delete"),
    listOf("4", "5", "6", "×", "fraction blank"),
    listOf("1", "2", "3", "−", "< >"),
    listOf("0 .", "= ≈", "( )", "+", "left right"),
)

/** Tap a symbol, then press a key. */
@Composable
internal fun EditorPad(editor: Editor, keyHeight: Dp, word: (String) -> String) {
    val colors = colors()
    val state = editor.state
    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
        Box(Modifier.padding(bottom = 8.dp).fillMaxWidth().height(190.dp).background(colors.card, RoundedCornerShape(22.dp)).padding(16.dp)) {
            SumDrawing(state.sum, 46.dp, colors.text, Modifier.fillMaxSize(), Editing(state.caret, colors.blue, colors.tint, colors.dim, editor::place))
        }
        for (row in Keys) {
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                row.forEachIndexed { column, keys ->
                    Row(Modifier.weight(1f), Arrangement.spacedBy(4.dp)) {
                        for (key in keys.split(" ")) {
                            Press(
                                { editor.press(key) },
                                Modifier.weight(1f),
                                Modifier.fillMaxWidth().height(keyHeight).background(if (column > 2) colors.sign else colors.key, RoundedCornerShape(14.dp)),
                                label = if (key.length > 1) word(key) else key,
                                enabled = key !in state.off,
                            ) { Face(key) }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun Face(key: String) {
    val color = colors().text
    @Composable fun square(size: Dp, radius: Dp) = Spacer(Modifier.size(size).border(1.8.dp, color, RoundedCornerShape(radius)))
    when (key) {
        "fraction" -> Column(horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(3.dp)) {
            square(12.dp, 3.dp)
            Spacer(Modifier.size(20.dp, 2.dp).background(color))
            square(12.dp, 3.dp)
        }
        "blank" -> square(20.dp, 5.dp)
        else -> Words(mapOf("delete" to "⌫", "left" to "‹", "right" to "›")[key] ?: key, color, 25)
    }
}
