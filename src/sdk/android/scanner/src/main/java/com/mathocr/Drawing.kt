package com.mathocr

import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.keyframes
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.IntrinsicSize
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.defaultMinSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.wrapContentWidth
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicText
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.LocalLayoutDirection
import androidx.compose.ui.semantics.clearAndSetSemantics
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.text.PlatformTextStyle
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.LayoutDirection
import androidx.compose.ui.unit.dp
import org.json.JSONArray
import org.json.JSONObject

/** One symbol of an exercise. Digits are one by one. */
internal sealed interface Symbol {
    data class Sign(val text: String) : Symbol {
        val isNumber = text[0].isDigit() || text == "."
        val isBracket = text == "(" || text == ")"
        val isCircle = text == "○" // the gap for a < or >
    }
    data object Blank : Symbol
    data class Fraction(val top: List<Symbol>, val bottom: List<Symbol>) : Symbol
}

/** Before symbol [index] of a row, or of one part of a fraction in it. With [selected], the symbol before it is selected. */
internal data class Caret(val row: Int, val fraction: Int, val bottom: Boolean, val index: Int = 0, val selected: Boolean = false)

/** An exercise to draw; see editor.h. A null row is the line above the answer. */
internal class Sum(json: JSONObject) {
    val vertical = json.getBoolean("vertical")
    val division: String = json.optString("division") // of a long division, how its bar is drawn: longdiv, left or right
    val width = json.getDouble("width").toFloat() // at font size 1
    val height = json.getDouble("height").toFloat()
    val spoken: String = json.getString("spoken")
    val rows = json.getJSONArray("rows").let { all -> List(all.length()) { i -> if (all.isNull(i)) null else symbols(all.getJSONArray(i)) } }

    private fun symbols(all: JSONArray): List<Symbol> = List(all.length()) { i ->
        when (val s = all.get(i)) {
            is JSONObject -> Symbol.Fraction(symbols(s.getJSONArray("top")), symbols(s.getJSONArray("bottom")))
            "" -> Symbol.Blank
            else -> Symbol.Sign(s as String)
        }
    }
}

/**
 * Draws an exercise, as large as fits but no larger than [size].
 *
 * @param latex from [ScannedExercise.latex]. Only what this SDK writes can be drawn, not all of LaTeX.
 */
@Composable
fun MathExercise(latex: String, modifier: Modifier = Modifier, size: Dp = 40.dp, color: Color = Color.Black) {
    val sum = remember(latex) { Sum(JSONObject(Native.drawing(latex))) }
    SumDrawing(sum, size, color, modifier.clearAndSetSemantics { contentDescription = sum.spoken })
}

/** What's needed to change it. */
internal class Editing(val caret: Caret, val blue: Color, val tint: Color, val dim: Color, val place: (Caret) -> Unit)

@Composable
internal fun SumDrawing(sum: Sum, size: Dp, color: Color, modifier: Modifier = Modifier, editing: Editing? = null) {
    // Math is left to right, also in a Hebrew or Arabic app.
    CompositionLocalProvider(LocalLayoutDirection provides LayoutDirection.Ltr) {
        BoxWithConstraints(modifier, contentAlignment = Alignment.Center) {
            val em = minOf(size, maxWidth / sum.width, maxHeight / sum.height)
            if (sum.division.isNotEmpty()) LongDivision(sum, em, color, editing)
            else Column(Modifier.width(IntrinsicSize.Max), horizontalAlignment = if (sum.vertical) Alignment.End else Alignment.CenterHorizontally) {
                sum.rows.forEachIndexed { i, row ->
                    if (row == null) Line(em, color, Modifier.padding(vertical = em * .07f))
                    else Field(row, Caret(i, -1, false), sum.vertical, em, color, editing)
                }
            }
        }
    }
}

/** The answer over the dividend, and the divisor beside it: 4)84, 4|84 or 84|4, as on the page. Its rows are the answer, the divisor and the dividend. */
@Composable
private fun LongDivision(sum: Sum, em: Dp, color: Color, editing: Editing?) {
    @Composable fun field(row: Int, modifier: Modifier = Modifier) =
        Box(modifier.padding(top = em * .12f)) { Field(sum.rows[row].orEmpty(), Caret(row, -1, false), true, em, color, editing) }
    val bar = sum.division
    val dividend = Modifier.bar(bar, em, color).padding(start = if (bar == "longdiv") em * .4f else if (bar == "left") em * .2f else 0.dp, end = if (bar == "right") em * .2f else 0.dp)
    if (bar == "right") {
        Row(verticalAlignment = Alignment.Bottom) {
            Column(horizontalAlignment = Alignment.End) {
                field(0)
                field(2, dividend)
            }
            field(1, Modifier.padding(start = em * .15f))
        }
    } else {
        Column(horizontalAlignment = Alignment.End) {
            field(0)
            Row(verticalAlignment = Alignment.Bottom) {
                field(1, Modifier.padding(end = em * .1f))
                field(2, dividend)
            }
        }
    }
}

/** The line over the dividend, and the bar beside it: straight on the left or right, or round as in 4)84. */
private fun Modifier.bar(bar: String, em: Dp, color: Color) = drawBehind {
    val pen = (em * .06f).toPx()
    drawLine(color, Offset(0f, pen / 2), Offset(size.width, pen / 2), pen)
    when (bar) {
        "right" -> drawLine(color, Offset(size.width - pen / 2, 0f), Offset(size.width - pen / 2, size.height), pen)
        "left" -> drawLine(color, Offset(pen / 2, 0f), Offset(pen / 2, size.height), pen)
        else -> drawPath(Path().apply {
            moveTo(0f, 0f)
            quadraticTo((em * .5f).toPx(), size.height / 2, 0f, size.height)
        }, color, style = Stroke(pen))
    }
}

@Composable
private fun Line(em: Dp, color: Color, modifier: Modifier = Modifier) = Spacer(modifier.fillMaxWidth().height(em * .06f).background(color))

/** A row, or the top or bottom of a fraction. */
@Composable
private fun Field(symbols: List<Symbol>, at: Caret, vertical: Boolean, em: Dp, color: Color, editing: Editing?) {
    val here = editing?.caret?.copy(index = 0, selected = false) == at
    fun caretAt(i: Int) = here && !editing!!.caret.selected && editing.caret.index == i
    val touch = if (editing == null) Modifier else Modifier.clickable(null, null) { editing.place(at.copy(index = symbols.size)) }
    Row(
        touch.defaultMinSize(minWidth = em * .8f, minHeight = em * 1.3f),
        horizontalArrangement = Arrangement.Center,
        verticalAlignment = Alignment.CenterVertically,
    ) {
        if (symbols.isEmpty() && (at.fraction >= 0 || vertical)) {
            if (editing == null) BlankBox(em, color)
            else Box(Modifier.size(em * .75f, em * .95f).dashed(if (here) editing.blue else editing.dim), Alignment.Center) { if (here) Blinking(em, editing.blue) }
            return@Row
        }
        symbols.forEachIndexed { i, symbol ->
            if (caretAt(i)) Blinking(em, editing!!.blue)
            val selected = here && editing!!.caret.selected && editing.caret.index == i + 1
            val ink = if (selected) editing!!.blue else color
            val tap = if (editing == null) Modifier else Modifier
                .clip(RoundedCornerShape(8.dp))
                .background(if (selected) editing.tint else Color.Transparent)
                .clickable(null, null) { editing.place(at.copy(index = i + 1, selected = true)) }
            Box(tap, Alignment.Center) {
                when (symbol) {
                    is Symbol.Blank -> BlankBox(em, ink)
                    is Symbol.Sign -> if (symbol.isCircle) BlankCircle(em, ink) else Sign(symbol, em, ink)
                    is Symbol.Fraction -> Column(Modifier.padding(horizontal = em * .2f).width(IntrinsicSize.Max), horizontalAlignment = Alignment.CenterHorizontally) {
                        Field(symbol.top, Caret(at.row, i, false), vertical, em, ink, editing)
                        Line(em, ink)
                        Field(symbol.bottom, Caret(at.row, i, true), vertical, em, ink, editing)
                    }
                }
            }
        }
        if (caretAt(symbols.size)) Blinking(em, editing!!.blue)
    }
}

@Composable
private fun Sign(symbol: Symbol.Sign, em: Dp, color: Color) {
    val size = with(LocalDensity.current) { em.toSp() } // the same on every phone, whatever its font size
    BasicText(
        symbol.text,
        Modifier.padding(horizontal = if (symbol.isNumber) 0.dp else if (symbol.isBracket) em * .06f else em * .28f),
        TextStyle(color, size, lineHeight = size * 1.3f, fontFeatureSettings = "tnum", platformStyle = PlatformTextStyle(includeFontPadding = false)),
        softWrap = false,
    )
}

@Composable
private fun BlankBox(em: Dp, color: Color) =
    Spacer(Modifier.padding(horizontal = em * .1f).size(em * .75f).border(em * .05f, color, RoundedCornerShape(em * .12f)))

@Composable
private fun BlankCircle(em: Dp, color: Color) =
    Spacer(Modifier.padding(horizontal = em * .1f).size(em * .8f).border(em * .05f, color, CircleShape))

private fun Modifier.dashed(color: Color) = drawBehind {
    val dash = 4.dp.toPx()
    drawRoundRect(color, cornerRadius = CornerRadius(8.dp.toPx()), style = Stroke(1.5.dp.toPx(), pathEffect = PathEffect.dashPathEffect(floatArrayOf(dash, dash))))
}

@Composable
private fun Blinking(em: Dp, color: Color) {
    val alpha by rememberInfiniteTransition().animateFloat(1f, 0f, infiniteRepeatable(keyframes {
        durationMillis = 550
        1f at 400
    }, RepeatMode.Reverse))
    // It takes no room.
    Box(Modifier.width(0.dp).wrapContentWidth(unbounded = true)) {
        Spacer(Modifier.size(2.5.dp, em).graphicsLayer { this.alpha = alpha }.background(color, RoundedCornerShape(2.dp)))
    }
}
