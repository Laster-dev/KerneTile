package com.kernetile.gallery

import android.app.Activity
import android.content.Context
import android.content.Intent
import android.graphics.Color
import android.os.Build
import android.os.Bundle
import android.text.InputType
import android.view.Choreographer
import android.view.HapticFeedbackConstants
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.SurfaceHolder
import android.view.SurfaceView
import android.view.WindowInsets
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.ExtractedText
import android.view.inputmethod.ExtractedTextRequest
import android.view.inputmethod.InputConnection
import android.view.inputmethod.InputMethodManager

class MainActivity : Activity(), SurfaceHolder.Callback, Choreographer.FrameCallback {
    private lateinit var surfaceView: KerneTileSurfaceView
    private var choreographerRunning = false
    private var lastBottomInsetDp = 0f

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.statusBarColor = Color.parseColor("#202020")
        window.navigationBarColor = Color.parseColor("#202020")

        KerneTileBridge.attachActivity(this)
        KerneTileBridge.nativeInit()

        surfaceView = KerneTileSurfaceView(this).apply {
            holder.addCallback(this@MainActivity)
            isFocusable = true
            isFocusableInTouchMode = true
            setOnApplyWindowInsetsListener { v, insets ->
                val imeBottomPx = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                    insets.getInsets(WindowInsets.Type.ime()).bottom
                } else {
                    @Suppress("DEPRECATION")
                    insets.systemWindowInsetBottom
                }
                val density = resources.displayMetrics.density.coerceAtLeast(0.5f)
                val bottomDp = imeBottomPx.toFloat() / density
                if (kotlin.math.abs(bottomDp - lastBottomInsetDp) > 0.5f) {
                    lastBottomInsetDp = bottomDp
                    KerneTileBridge.nativeOnViewInsetsChanged(0f, 0f, 0f, bottomDp)
                }
                v.onApplyWindowInsets(insets)
            }
        }
        setContentView(surfaceView)
    }

    override fun onResume() {
        super.onResume()
        startFrameLoop()
    }

    override fun onPause() {
        stopFrameLoop()
        super.onPause()
    }

    override fun onDestroy() {
        stopFrameLoop()
        KerneTileBridge.detachActivity(this)
        if (isFinishing) {
            KerneTileBridge.nativeShutdown()
        }
        super.onDestroy()
    }

    private fun startFrameLoop() {
        if (!choreographerRunning) {
            choreographerRunning = true
            Choreographer.getInstance().postFrameCallback(this)
        }
    }

    private fun stopFrameLoop() {
        if (choreographerRunning) {
            choreographerRunning = false
            Choreographer.getInstance().removeFrameCallback(this)
        }
    }

    override fun doFrame(frameTimeNanos: Long) {
        if (!choreographerRunning) return
        KerneTileBridge.nativeStepFrame()
        Choreographer.getInstance().postFrameCallback(this)
    }

    override fun surfaceCreated(holder: SurfaceHolder) {
        val rect = holder.surfaceFrame
        val density = resources.displayMetrics.density
        KerneTileBridge.nativeSurfaceChanged(holder.surface, rect.width(), rect.height(), density)
    }

    override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) {
        val density = resources.displayMetrics.density
        KerneTileBridge.nativeSurfaceChanged(holder.surface, width, height, density)
    }

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        KerneTileBridge.nativeSurfaceDestroyed()
    }

    fun setSoftKeyboardVisible(visible: Boolean) {
        val imm = getSystemService(Context.INPUT_METHOD_SERVICE) as? InputMethodManager ?: return
        if (visible) {
            surfaceView.post {
                surfaceView.isFocusable = true
                surfaceView.isFocusableInTouchMode = true
                surfaceView.requestFocus()
                if (!surfaceView.imeVisible || surfaceView.imeConfigDirty) {
                    surfaceView.imeConfigDirty = false
                    imm.restartInput(surfaceView)
                }
                surfaceView.imeVisible = true
                imm.showSoftInput(surfaceView, InputMethodManager.SHOW_IMPLICIT)
            }
        } else {
            surfaceView.post {
                surfaceView.imeVisible = false
                imm.hideSoftInputFromWindow(surfaceView.windowToken, 0)
            }
        }
    }

    fun setImeConfiguration(inputType: Int, imeAction: Int) {
        surfaceView.setImeConfiguration(inputType, imeAction)
    }

    fun updateImeEditingValue(text: String, selBaseUtf8: Int, selExtentUtf8: Int) {
        val imm = getSystemService(Context.INPUT_METHOD_SERVICE) as? InputMethodManager
        surfaceView.updateImeMirror(text, selBaseUtf8, selExtentUtf8, imm)
    }

    fun performHaptic(kind: Int) {
        val constant = when (kind) {
            2 -> HapticFeedbackConstants.LONG_PRESS
            else -> HapticFeedbackConstants.KEYBOARD_TAP
        }
        surfaceView.performHapticFeedback(constant)
    }

    @Suppress("DEPRECATION")
    override fun onBackPressed() {
        KerneTileBridge.nativeOnSystemBack(2, 1.0f, 0)
    }
    @Suppress("DEPRECATION")
    fun launchFileDialog(kind: Int, title: String, defaultName: String, allowMultiple: Boolean) {
        try {
            val intent = when (kind) {
                2 -> Intent(Intent.ACTION_CREATE_DOCUMENT).apply {
                    addCategory(Intent.CATEGORY_OPENABLE)
                    type = "*/*"
                    if (defaultName.isNotEmpty()) putExtra(Intent.EXTRA_TITLE, defaultName)
                }
                3 -> Intent(Intent.ACTION_OPEN_DOCUMENT_TREE)
                else -> Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
                    addCategory(Intent.CATEGORY_OPENABLE)
                    type = "*/*"
                    if (allowMultiple) putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true)
                }
            }
            if (title.isNotEmpty()) {
                intent.putExtra(Intent.EXTRA_TITLE, title)
            }
            startActivityForResult(intent, REQ_CODE_FILE_DIALOG)
        } catch (_: Throwable) {
            KerneTileBridge.nativeOnFileDialogResult(emptyArray())
        }
    }

    @Suppress("DEPRECATION")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode == REQ_CODE_FILE_DIALOG) {
            if (resultCode != RESULT_OK || data == null) {
                KerneTileBridge.nativeOnFileDialogResult(emptyArray())
                return
            }
            val uris = mutableListOf<String>()
            data.clipData?.let { clip ->
                for (i in 0 until clip.itemCount) {
                    clip.getItemAt(i).uri?.toString()?.let { uris.add(it) }
                }
            }
            if (uris.isEmpty()) {
                data.data?.toString()?.let { uris.add(it) }
            }
            KerneTileBridge.nativeOnFileDialogResult(uris.toTypedArray())
        }
    }

    @Suppress("DEPRECATION")
    fun announceA11y(text: String) {
        if (text.isNotEmpty()) {
            surfaceView.announceForAccessibility(text)
        }
    }

    companion object {
        private const val REQ_CODE_FILE_DIALOG = 49102
    }
}

private class KerneTileSurfaceView(context: Context) : SurfaceView(context) {
    var imeVisible = false
    var imeConfigDirty = false
    private var imeInputType = 0
    private var imeActionType = 0
    private var imeText = ""
    private var imeSelStart = 0
    private var imeSelEnd = 0
    private var extractedToken = 0

    fun setImeConfiguration(inputType: Int, imeAction: Int) {
        if (imeInputType != inputType || imeActionType != imeAction) {
            imeInputType = inputType
            imeActionType = imeAction
            imeConfigDirty = true
        }
    }

    fun updateImeMirror(
        text: String,
        selBaseUtf8: Int,
        selExtentUtf8: Int,
        imm: InputMethodManager?
    ) {
        imeText = text
        val b = utf8ByteOffsetToUtf16Index(text, selBaseUtf8)
        val e = utf8ByteOffsetToUtf16Index(text, selExtentUtf8)
        imeSelStart = kotlin.math.min(b, e).coerceIn(0, text.length)
        imeSelEnd = kotlin.math.max(b, e).coerceIn(0, text.length)
        if (imeVisible) {
            imm?.updateSelection(this, imeSelStart, imeSelEnd, -1, -1)
        }
    }

    private fun utf8ByteOffsetToUtf16Index(text: String, byteOffset: Int): Int {
        if (byteOffset <= 0) return 0
        val utf8 = text.toByteArray(Charsets.UTF_8)
        val limit = byteOffset.coerceAtMost(utf8.size)
        var i = 0
        var utf16 = 0
        while (i < limit) {
            val b = utf8[i].toInt() and 0xFF
            val seqLen = when {
                b < 0x80 -> 1
                (b and 0xE0) == 0xC0 -> 2
                (b and 0xF0) == 0xE0 -> 3
                else -> 4
            }
            if (i + seqLen > limit) break
            utf16 += if (seqLen == 4) 2 else 1
            i += seqLen
        }
        return utf16.coerceIn(0, text.length)
    }

    private fun utf16IndexToUtf8ByteOffset(text: String, index: Int): Int {
        val clamped = index.coerceIn(0, text.length)
        return text.substring(0, clamped).toByteArray(Charsets.UTF_8).size
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        val masked = event.actionMasked
        val nativeAction = when (masked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> 0
            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> 1
            MotionEvent.ACTION_MOVE -> 2
            MotionEvent.ACTION_CANCEL -> 3
            else -> return super.onTouchEvent(event)
        }
        if (masked == MotionEvent.ACTION_MOVE) {
            for (i in 0 until event.pointerCount) {
                KerneTileBridge.nativeOnTouchPointer(
                    nativeAction,
                    event.getPointerId(i),
                    event.getX(i),
                    event.getY(i),
                    event.getPressure(i),
                    event.getTouchMajor(i)
                )
            }
        } else {
            val idx = event.actionIndex
            KerneTileBridge.nativeOnTouchPointer(
                nativeAction,
                event.getPointerId(idx),
                event.getX(idx),
                event.getY(idx),
                event.getPressure(idx),
                event.getTouchMajor(idx)
            )
        }
        return true
    }

    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean {
        KerneTileBridge.nativeOnKey(
            0, keyCode, event.isShiftPressed, event.isCtrlPressed, event.isAltPressed
        )
        return true
    }

    override fun onKeyUp(keyCode: Int, event: KeyEvent): Boolean {
        KerneTileBridge.nativeOnKey(
            1, keyCode, event.isShiftPressed, event.isCtrlPressed, event.isAltPressed
        )
        return true
    }

    override fun onCheckIsTextEditor(): Boolean = true

    override fun onCreateInputConnection(outAttrs: EditorInfo): InputConnection {
        outAttrs.inputType = when (imeInputType) {
            1 -> InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_MULTI_LINE
            2 -> InputType.TYPE_CLASS_NUMBER or InputType.TYPE_NUMBER_FLAG_DECIMAL or InputType.TYPE_NUMBER_FLAG_SIGNED
            3 -> InputType.TYPE_CLASS_PHONE
            4 -> InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_EMAIL_ADDRESS
            5 -> InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_URI
            6 -> InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_PASSWORD
            else -> InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_NORMAL
        }
        val mappedAction = when (imeActionType) {
            1 -> EditorInfo.IME_ACTION_NEXT
            2 -> EditorInfo.IME_ACTION_SEARCH
            3 -> EditorInfo.IME_ACTION_SEND
            4 -> EditorInfo.IME_ACTION_NONE
            5 -> EditorInfo.IME_ACTION_GO
            6 -> EditorInfo.IME_ACTION_PREVIOUS
            else -> EditorInfo.IME_ACTION_DONE
        }
        outAttrs.imeOptions = EditorInfo.IME_FLAG_NO_EXTRACT_UI or mappedAction
        outAttrs.initialSelStart = imeSelStart
        outAttrs.initialSelEnd = imeSelEnd

        return object : BaseInputConnection(this, false) {
            override fun getTextBeforeCursor(n: Int, flags: Int): CharSequence {
                val start = (imeSelStart - n.coerceAtLeast(0)).coerceAtLeast(0)
                return imeText.substring(start, imeSelStart.coerceIn(0, imeText.length))
            }

            override fun getTextAfterCursor(n: Int, flags: Int): CharSequence {
                val end = (imeSelEnd + n.coerceAtLeast(0)).coerceAtMost(imeText.length)
                return imeText.substring(imeSelEnd.coerceIn(0, imeText.length), end)
            }

            override fun getSelectedText(flags: Int): CharSequence? {
                if (imeSelStart == imeSelEnd) return null
                val s = imeSelStart.coerceIn(0, imeText.length)
                val e = imeSelEnd.coerceIn(s, imeText.length)
                return imeText.substring(s, e)
            }

            override fun getExtractedText(request: ExtractedTextRequest?, flags: Int): ExtractedText {
                if (request != null) extractedToken = request.token
                return ExtractedText().apply {
                    text = imeText
                    startOffset = 0
                    selectionStart = imeSelStart
                    selectionEnd = imeSelEnd
                }
            }

            override fun setSelection(start: Int, end: Int): Boolean {
                val s = start.coerceIn(0, imeText.length)
                val e = end.coerceIn(0, imeText.length)
                imeSelStart = kotlin.math.min(s, e)
                imeSelEnd = kotlin.math.max(s, e)
                val imm = context.getSystemService(Context.INPUT_METHOD_SERVICE) as? InputMethodManager
                imm?.updateSelection(this@KerneTileSurfaceView, imeSelStart, imeSelEnd, -1, -1)
                KerneTileBridge.nativeOnImeEditingValue(
                    imeText,
                    utf16IndexToUtf8ByteOffset(imeText, s),
                    utf16IndexToUtf8ByteOffset(imeText, e)
                )
                return true
            }

            override fun performContextMenuAction(id: Int): Boolean {
                val keyCode = when (id) {
                    android.R.id.selectAll -> KeyEvent.KEYCODE_A
                    android.R.id.copy -> KeyEvent.KEYCODE_C
                    android.R.id.cut -> KeyEvent.KEYCODE_X
                    android.R.id.paste -> KeyEvent.KEYCODE_V
                    else -> return false
                }
                KerneTileBridge.nativeOnKey(0, keyCode, false, true, false)
                KerneTileBridge.nativeOnKey(1, keyCode, false, true, false)
                return true
            }

            override fun setComposingText(text: CharSequence?, newCursorPosition: Int): Boolean {
                val s = text?.toString() ?: ""
                KerneTileBridge.nativeOnImeComposition(s, s.toByteArray(Charsets.UTF_8).size)
                return true
            }

            override fun finishComposingText(): Boolean {
                KerneTileBridge.nativeOnImeComposition("", 0)
                return true
            }

            override fun commitText(text: CharSequence?, newCursorPosition: Int): Boolean {
                val s = text?.toString() ?: ""
                if (s.isNotEmpty()) {
                    KerneTileBridge.nativeOnImeCommit(s)
                }
                KerneTileBridge.nativeOnImeComposition("", 0)
                return true
            }

            override fun performEditorAction(editorAction: Int): Boolean {
                val ktuiAction = when (editorAction) {
                    EditorInfo.IME_ACTION_NEXT -> 1
                    EditorInfo.IME_ACTION_SEARCH -> 2
                    EditorInfo.IME_ACTION_SEND -> 3
                    EditorInfo.IME_ACTION_GO -> 5
                    EditorInfo.IME_ACTION_PREVIOUS -> 6
                    else -> imeActionType
                }
                KerneTileBridge.nativeOnImeAction(ktuiAction)
                return true
            }

            override fun deleteSurroundingText(beforeLength: Int, afterLength: Int): Boolean {
                repeat(beforeLength.coerceAtLeast(0)) {
                    KerneTileBridge.nativeOnKey(0, KeyEvent.KEYCODE_DEL, false, false, false)
                    KerneTileBridge.nativeOnKey(1, KeyEvent.KEYCODE_DEL, false, false, false)
                }
                repeat(afterLength.coerceAtLeast(0)) {
                    KerneTileBridge.nativeOnKey(0, KeyEvent.KEYCODE_FORWARD_DEL, false, false, false)
                    KerneTileBridge.nativeOnKey(1, KeyEvent.KEYCODE_FORWARD_DEL, false, false, false)
                }
                return true
            }

            override fun sendKeyEvent(event: KeyEvent): Boolean {
                val act = if (event.action == KeyEvent.ACTION_DOWN) 0 else 1
                KerneTileBridge.nativeOnKey(
                    act, event.keyCode, event.isShiftPressed, event.isCtrlPressed, event.isAltPressed
                )
                return true
            }
        }
    }
}
