package com.mathocr

import androidx.compose.animation.core.Spring
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.spring
import androidx.compose.foundation.clickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsPressedAsState
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.text.BasicText
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.scale
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.sp

// Small pieces of the scanner's look.

internal class Colors(val sheet: Color, val card: Color, val key: Color, val sign: Color, val text: Color, val dim: Color, val line: Color, val blue: Color, val tint: Color)

private val Light = Colors(Color(0xFFF2F2F7), Color.White, Color.White, Color(0xFFE3E3E8), Color.Black, Color(0xFF6C6C70), Color(0x2E3C3C43), Color(0xFF007AFF), Color(0x2E007AFF))
private val Dark = Colors(Color(0xFF1C1C1E), Color(0xFF2C2C2E), Color(0xFF3A3A3C), Color(0xFF505054), Color.White, Color(0xFF98989F), Color(0x99545458), Color(0xFF0A84FF), Color(0x520A84FF))

@Composable
internal fun colors() = if (isSystemInDarkTheme()) Dark else Light

/** A button that gives a little under the finger. [look] is what moves. */
@Composable
internal fun Press(
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
    look: Modifier = Modifier,
    label: String? = null,
    enabled: Boolean = true,
    touch: MutableInteractionSource = remember { MutableInteractionSource() },
    content: @Composable BoxScope.() -> Unit,
) {
    val pressed by touch.collectIsPressedAsState()
    val scale by animateFloatAsState(if (pressed) .95f else 1f, spring(Spring.DampingRatioMediumBouncy, Spring.StiffnessMedium))
    Box(
        modifier
            .semantics { if (label != null) contentDescription = label }
            .clickable(touch, null, enabled, role = Role.Button, onClick = onClick)
            .alpha(if (enabled) 1f else .35f)
            .scale(scale)
            .then(look),
        Alignment.Center,
        propagateMinConstraints = false,
        content = content,
    )
}

@Composable
internal fun Words(text: String, color: Color, size: Int, weight: FontWeight = FontWeight.Normal, modifier: Modifier = Modifier) =
    BasicText(text, modifier, TextStyle(color, size.sp, weight, textAlign = TextAlign.Center))
