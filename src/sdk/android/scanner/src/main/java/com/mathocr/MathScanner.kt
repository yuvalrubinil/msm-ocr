package com.mathocr

import android.Manifest
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.provider.Settings
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.Spring
import androidx.compose.animation.core.animateRectAsState
import androidx.compose.animation.core.spring
import androidx.compose.animation.core.tween
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsPressedAsState
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.WindowInsetsSides
import androidx.compose.foundation.layout.defaultMinSize
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.only
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.SideEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.key
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.saveable.listSaver
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.clipToBounds
import androidx.compose.ui.draw.shadow
import androidx.compose.ui.geometry.Rect
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalLayoutDirection
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.LayoutDirection
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.core.content.ContextCompat
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.compose.LifecycleEventEffect
import androidx.lifecycle.compose.LocalLifecycleOwner
import kotlinx.coroutines.launch

/**
 * The scanner, for a screen of your own. [ScanMath] is easier: it opens one.
 *
 * The camera runs for as long as this is on the screen, so take it off when there's a result.
 *
 * @param onResult the user confirmed: everything they scanned, in order
 * @param onCancel with this, there's a close button
 * @param labels see [ScanMath]
 */
@Composable
fun MathScanner(
    onResult: (List<ScannedExercise>) -> Unit,
    modifier: Modifier = Modifier,
    onCancel: (() -> Unit)? = null,
    labels: Map<String, String> = emptyMap(),
) = Scanner(labels, onResult, onCancel, modifier) {}

private data class Scanned(val id: Int, val latex: String, val edited: Boolean)
private data class Fixing(val latex: String, val id: Int) // id: -1 for a new one

private val ScannedList = listSaver<List<Scanned>, Any>(
    save = { all -> all.flatMap { listOf(it.id, it.latex, it.edited) } },
    restore = { all -> all.chunked(3).map { (id, latex, edited) -> Scanned(id as Int, latex as String, edited as Boolean) } },
)
private val FixingSaver = listSaver<Fixing?, Any>(
    save = { if (it == null) emptyList() else listOf(it.latex, it.id) },
    restore = { if (it.isEmpty()) null else Fixing(it[0] as String, it[1] as Int) },
)

/** @param onBackground is it light, under the status bar? */
@Composable
internal fun Scanner(
    labels: Map<String, String>,
    onResult: (List<ScannedExercise>) -> Unit,
    onCancel: (() -> Unit)?,
    modifier: Modifier = Modifier,
    onBackground: (Boolean) -> Unit,
) {
    val context = LocalContext.current
    val word = { name: String -> labels[name] ?: words[name]?.let(context::getString).orEmpty() }
    var list by rememberSaveable(stateSaver = ScannedList) { mutableStateOf(emptyList()) }
    var reviewing by rememberSaveable { mutableStateOf(false) }
    var fixing by rememberSaveable(stateSaver = FixingSaver) { mutableStateOf(null) }

    val light = reviewing && !isSystemInDarkTheme()
    SideEffect { onBackground(light) }

    // Leaving the camera goes back to the list, if there is one: nothing scanned gets lost by accident.
    BackHandler(list.isNotEmpty()) { reviewing = !reviewing }

    CompositionLocalProvider(LocalLayoutDirection provides LayoutDirection.Ltr) {
        Box(modifier.fillMaxSize().background(Color.Black).clipToBounds()) {
            if (reviewing) Review(
                list, word,
                onEdit = { fixing = Fixing(it.latex, it.id) },
                onRemove = { gone ->
                    list = list.filter { it.id != gone.id }
                    if (list.isEmpty()) reviewing = false
                },
                onMore = { reviewing = false },
                onConfirm = {
                    val all = list.map { ScannedExercise(it.latex, it.edited) }
                    list = emptyList()
                    reviewing = false
                    onResult(all)
                },
            ) else Viewfinder(
                word,
                paused = fixing != null,
                onPick = { fixing = Fixing(it, -1) },
                onClose = if (list.isNotEmpty()) ({ reviewing = true }) else onCancel,
            )
            fixing?.let { (before, id) ->
                FixSheet(before, word, onCancel = { fixing = null }, onDone = { latex ->
                    list = if (id < 0) list + Scanned((list.maxOfOrNull { it.id } ?: 0) + 1, latex, latex != before)
                    else list.map { if (it.id == id) Scanned(id, latex, it.edited || latex != before) else it }
                    fixing = null
                    reviewing = true
                })
            }
        }
    }
}

private val words = mapOf(
    "aim" to R.string.mathocr_aim, "no_camera" to R.string.mathocr_no_camera, "failed" to R.string.mathocr_failed, "title" to R.string.mathocr_title,
    "help" to R.string.mathocr_help, "done" to R.string.mathocr_done, "cancel" to R.string.mathocr_cancel, "close" to R.string.mathocr_close,
    "list" to R.string.mathocr_list, "more" to R.string.mathocr_more, "confirm" to R.string.mathocr_confirm, "remove" to R.string.mathocr_remove,
    "delete" to R.string.mathocr_delete, "fraction" to R.string.mathocr_fraction, "blank" to R.string.mathocr_blank, "left" to R.string.mathocr_left,
    "right" to R.string.mathocr_right,
)

// ---------- the camera ----------

private fun allowed(context: Context) = ContextCompat.checkSelfPermission(context, Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED

@Composable
private fun Viewfinder(word: (String) -> String, paused: Boolean, onPick: (String) -> Unit, onClose: (() -> Unit)?) {
    val context = LocalContext.current
    val owner = LocalLifecycleOwner.current
    var allowed by remember { mutableStateOf(allowed(context)) }
    var denied by remember { mutableStateOf(false) }
    var failed by remember { mutableStateOf(false) }
    val ask = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) {
        allowed = it
        denied = !it
    }
    LaunchedEffect(Unit) { if (!allowed) ask.launch(Manifest.permission.CAMERA) }
    // The user may allow it in the phone's settings, and come back.
    LifecycleEventEffect(Lifecycle.Event.ON_RESUME) { allowed = allowed(context) }

    var seen by remember { mutableStateOf<Seen?>(null) }
    var camera by remember { mutableStateOf<CameraView?>(null) }
    // Under the finger it mustn't change.
    val touch = remember { MutableInteractionSource() }
    val pressed by touch.collectIsPressedAsState()
    val held = remember { arrayOfNulls<Seen>(1) }
    if (!pressed) held[0] = seen
    val shown = held[0]

    Box(Modifier.fillMaxSize()) {
        if (allowed) {
            AndroidView(
                factory = { CameraView(it, owner, onSeen = { s -> seen = s; failed = false }, onFail = { failed = true }).also { v -> camera = v } },
                modifier = Modifier.fillMaxSize().pointerInput(Unit) {
                    detectTapGestures { camera?.tap(it.x / size.width, it.y / size.height) }
                },
                onRelease = { it.release() },
                update = { it.paused = paused },
            )
        }
        seen?.let { Outline(it) }
        if (onClose != null) {
            Press(
                onClose,
                Modifier.windowInsetsPadding(WindowInsets.safeDrawing).padding(start = 16.dp, top = 12.dp),
                Modifier.size(44.dp).background(Color(0x991E1E20), CircleShape).border(.5.dp, Color(0x4DFFFFFF), CircleShape),
                label = word("close"),
            ) { Words("✕", Color.White, 16, FontWeight.SemiBold) }
        }
        Box(Modifier.align(Alignment.BottomCenter).windowInsetsPadding(WindowInsets.safeDrawing).padding(start = 16.dp, end = 16.dp, bottom = 20.dp)) {
            if (shown != null) {
                Preview(shown.latex, touch) { onPick(shown.latex) }
            } else {
                val hint = Modifier.background(Color(0xB31E1E20), CircleShape)
                val text: @Composable () -> Unit = {
                    Words(word(if (denied && !allowed) "no_camera" else if (failed) "failed" else "aim"), Color.White, 16, FontWeight.Medium, Modifier.padding(20.dp, 12.dp))
                }
                if (denied && !allowed) Press({ openSettings(context) }, look = hint) { text() } else Box(hint) { text() }
            }
        }
    }
}

private fun openSettings(context: Context) =
    context.startActivity(Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.fromParts("package", context.packageName, null)))

/** Glides from where the exercise was to where it is. */
@Composable
private fun Outline(seen: Seen) = BoxWithConstraints(Modifier.fillMaxSize()) {
    val b = seen.box
    val box by animateRectAsState(
        Rect(b.left * maxWidth.value, b.top * maxHeight.value, b.right * maxWidth.value, b.bottom * maxHeight.value).inflate(10f),
        spring(.8f, Spring.StiffnessMediumLow),
    )
    val color = if (seen.tapped) Color(0xFFFFD60A) else Color.White
    val shape = RoundedCornerShape(14.dp)
    Spacer(
        Modifier.graphicsLayer {
            translationX = box.left.dp.toPx()
            translationY = box.top.dp.toPx()
        }.size(box.width.dp, box.height.dp).background(color.copy(alpha = .09f), shape).border(2.5.dp, color, shape),
    )
}

/** The exercise, in a box that floats over the camera. */
@Composable
private fun Preview(latex: String, touch: MutableInteractionSource, onClick: () -> Unit) {
    val colors = colors()
    val rise = remember { Animatable(0f) }
    LaunchedEffect(Unit) { rise.animateTo(1f, spring(.65f, Spring.StiffnessMediumLow)) }
    val shape = RoundedCornerShape(32.dp)
    Press(
        onClick,
        Modifier.fillMaxWidth().graphicsLayer {
            alpha = rise.value.coerceIn(0f, 1f)
            translationY = (1 - rise.value) * 40.dp.toPx()
        },
        Modifier.fillMaxWidth().height(148.dp).shadow(16.dp, shape).background(colors.card, shape),
        touch = touch,
    ) {
        MathExercise(latex, Modifier.fillMaxSize().padding(60.dp, 16.dp), 34.dp, colors.text)
        Box(Modifier.align(Alignment.CenterEnd).padding(end = 16.dp).size(36.dp).background(colors.blue, CircleShape), Alignment.Center) {
            Words("›", Color.White, 26, FontWeight.Medium, Modifier.padding(bottom = 3.dp))
        }
    }
}

// ---------- fixing one ----------

/** Slides up. */
@Composable
private fun FixSheet(latex: String, word: (String) -> String, onCancel: () -> Unit, onDone: (String) -> Unit) {
    val colors = colors()
    val scope = rememberCoroutineScope()
    val editor = remember { Editor(latex) }
    val rise = remember { Animatable(0f) }
    var leaving by remember { mutableStateOf(false) }
    val cancelled by rememberUpdatedState(onCancel)
    val done by rememberUpdatedState(onDone)

    fun leave(then: () -> Unit) {
        if (leaving) return
        leaving = true
        scope.launch {
            rise.animateTo(0f, tween(220))
            then()
        }
    }
    LaunchedEffect(Unit) { rise.animateTo(1f, spring(.8f, Spring.StiffnessMediumLow)) }
    BackHandler { leave { cancelled() } }

    BoxWithConstraints(Modifier.fillMaxSize()) {
        Spacer(
            Modifier.fillMaxSize().graphicsLayer { alpha = rise.value.coerceIn(0f, 1f) }.background(Color(0x73000000)).clickable(null, null) { leave { cancelled() } },
        )
        val keyHeight = (maxHeight / 16).coerceIn(38.dp, 54.dp)
        Column(
            Modifier
                .align(Alignment.BottomCenter)
                .windowInsetsPadding(WindowInsets.safeDrawing.only(WindowInsetsSides.Top))
                .fillMaxWidth()
                // Reaches below the screen, so that nothing shows under it when it bounces.
                .graphicsLayer { translationY = (1 - rise.value) * size.height + 24.dp.toPx() }
                .clip(RoundedCornerShape(topStart = 34.dp, topEnd = 34.dp))
                .background(colors.sheet)
                .pointerInput(Unit) { detectTapGestures { } } // not through to what's behind it
                .verticalScroll(rememberScrollState())
                .windowInsetsPadding(WindowInsets.safeDrawing.only(WindowInsetsSides.Horizontal + WindowInsetsSides.Bottom))
                .padding(start = 16.dp, end = 16.dp, top = 8.dp, bottom = 36.dp),
            horizontalAlignment = Alignment.CenterHorizontally,
        ) {
            Spacer(Modifier.size(38.dp, 5.dp).background(colors.line, CircleShape))
            Words(word("title"), colors.text, 20, FontWeight.Bold, Modifier.padding(top = 14.dp))
            Words(word("help"), colors.dim, 15, modifier = Modifier.padding(top = 3.dp, bottom = 16.dp))
            EditorPad(editor, keyHeight, word)
            val now = editor.state.latex
            Spacer(Modifier.height(18.dp))
            BigButton(word("done"), colors.blue, Color.White, Modifier.fillMaxWidth(), enabled = now.isNotEmpty()) { leave { done(now) } }
            Press({ leave { cancelled() } }, Modifier.fillMaxWidth(), Modifier.height(48.dp)) { Words(word("cancel"), colors.blue, 17) }
        }
    }
}

@Composable
private fun BigButton(text: String, background: Color, color: Color, modifier: Modifier, enabled: Boolean = true, onClick: () -> Unit) =
    Press(onClick, modifier, Modifier.fillMaxWidth().height(54.dp).background(background, CircleShape), enabled = enabled) { Words(text, color, 18, FontWeight.SemiBold) }

// ---------- everything scanned so far ----------

@Composable
private fun Review(list: List<Scanned>, word: (String) -> String, onEdit: (Scanned) -> Unit, onRemove: (Scanned) -> Unit, onMore: () -> Unit, onConfirm: () -> Unit) {
    val colors = colors()
    Column(Modifier.fillMaxSize().background(colors.sheet).windowInsetsPadding(WindowInsets.safeDrawing).padding(top = 20.dp)) {
        Row(Modifier.fillMaxWidth().padding(start = 20.dp, end = 20.dp, bottom = 12.dp), Arrangement.SpaceBetween, Alignment.CenterVertically) {
            Words(word("list"), colors.text, 34, FontWeight.Bold)
            Box(Modifier.background(colors.sign, CircleShape).defaultMinSize(34.dp, 34.dp), Alignment.Center) { Words("${list.size}", colors.dim, 17, FontWeight.SemiBold, Modifier.padding(horizontal = 10.dp)) }
        }
        val scroll = rememberScrollState()
        LaunchedEffect(list.size, scroll.maxValue) { scroll.animateScrollTo(scroll.maxValue) }
        Column(Modifier.weight(1f).fillMaxWidth().verticalScroll(scroll).padding(start = 20.dp, end = 20.dp, top = 4.dp, bottom = 20.dp), Arrangement.spacedBy(12.dp)) {
            for (one in list) key(one.id) {
                Press({ onEdit(one) }, Modifier.fillMaxWidth(), Modifier.fillMaxWidth().height(140.dp).background(colors.card, RoundedCornerShape(26.dp))) {
                    MathExercise(one.latex, Modifier.fillMaxSize().padding(52.dp, 14.dp), 34.dp, colors.text)
                    Press({ onRemove(one) }, Modifier.align(Alignment.TopEnd), Modifier.padding(12.dp).size(28.dp).background(colors.sign, CircleShape), label = word("remove")) {
                        Words("✕", colors.dim, 12, FontWeight.Bold)
                    }
                }
            }
        }
        Spacer(Modifier.fillMaxWidth().height(.5.dp).background(colors.line))
        Row(Modifier.padding(20.dp, 14.dp), Arrangement.spacedBy(12.dp)) {
            BigButton(word("more"), colors.tint, colors.blue, Modifier.weight(1f), onClick = onMore)
            BigButton(word("confirm"), colors.blue, Color.White, Modifier.weight(1f), onClick = onConfirm)
        }
    }
}
