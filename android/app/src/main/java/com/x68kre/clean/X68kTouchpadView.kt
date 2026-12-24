// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
package com.x68kre.clean

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Typeface
import android.os.Handler
import android.os.Looper
import android.util.AttributeSet
import android.util.SparseArray
import android.view.MotionEvent
import android.view.View
import kotlin.math.abs
import kotlin.math.roundToInt

/**
 * Multi-touch touchpad emulating an X68000 mouse.
 * - Drag on pad surface moves cursor
 * - Short single-finger tap -> momentary left click
 * - Short two-finger tap -> momentary right click
 * - Dedicated Left / Right buttons at bottom support hold + drag
 */
class X68kTouchpadView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : View(context, attrs) {

    private val handler = Handler(Looper.getMainLooper())
    private var sensitivityIndex = 1 // 0=低(0.75), 1=中(1.25), 2=高(2.0)
    private val sensitivityScales = floatArrayOf(0.75f, 1.25f, 2.0f)
    private val sensitivityLabels = arrayOf("感度: 低", "感度: 中", "感度: 高")

    private val padRect = RectF()
    private val sensBtnRect = RectF()
    private val leftBtnRect = RectF()
    private val rightBtnRect = RectF()

    private enum class PointerRole { PAD, LEFT_BTN, RIGHT_BTN, SENS_BTN }
    private data class PointerState(
        val role: PointerRole,
        val downX: Float,
        val downY: Float,
        var lastX: Float,
        var lastY: Float,
        val downTime: Long,
        var movedFar: Boolean
    )

    private val pointers = SparseArray<PointerState>()
    private var maxPadPointersDuringGesture = 0
    private var leftButtonPressed = false
    private var rightButtonPressed = false
    private var tapClickMask = 0
    private var fracX = 0f
    private var fracY = 0f

    private var activeCursorX = -1f
    private var activeCursorY = -1f

    private val bgPaint = Paint().apply { color = Color.parseColor("#101318") }
    private val padFillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.parseColor("#181D26") }
    private val padStrokePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = 2f
        color = Color.parseColor("#334155")
    }
    private val gridPaint = Paint().apply {
        color = Color.parseColor("#202734")
        strokeWidth = 1f
    }
    private val btnPaint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val btnStrokePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = 2f
    }
    private val textPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
        textAlign = Paint.Align.CENTER
        color = Color.WHITE
    }
    private val hintPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        textAlign = Paint.Align.LEFT
        color = Color.parseColor("#94A3B8")
    }
    private val ripplePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.argb(90, 59, 130, 246)
    }

    private fun dp(v: Float): Float = v * resources.displayMetrics.density

    override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
        super.onSizeChanged(w, h, oldw, oldh)
        val m = dp(10f)
        val topBarH = dp(30f)
        val btnH = (h * 0.22f).coerceIn(dp(44f), dp(68f))

        sensBtnRect.set(w - m - dp(84f), m * 0.5f, w - m, m * 0.5f + topBarH)
        padRect.set(m, m * 0.5f + topBarH + dp(4f), w - m, h - m - btnH - dp(8f))

        val halfW = (w - m * 2f - dp(8f)) * 0.5f
        val btnTop = padRect.bottom + dp(8f)
        leftBtnRect.set(m, btnTop, m + halfW, h - m)
        rightBtnRect.set(m + halfW + dp(8f), btnTop, w - m, h - m)
    }

    override fun onDraw(canvas: Canvas) {
        canvas.drawRect(0f, 0f, width.toFloat(), height.toFloat(), bgPaint)

        val lang = UiStrings.lang(context)
        val sensLabels = arrayOf(
            UiStrings.t(lang, "感度: 低", "Sens: Low", "灵敏度: 低"),
            UiStrings.t(lang, "感度: 中", "Sens: Med", "灵敏度: 中"),
            UiStrings.t(lang, "感度: 高", "Sens: High", "灵敏度: 高")
        )
        hintPaint.textSize = dp(11.5f)
        canvas.drawText(
            UiStrings.t(
                lang,
                "X68000 マウス タッチパッド (ドラッグ:移動 / タップ:左 / 2本指タップ:右)",
                "X68000 Mouse Touchpad (Drag: Move / Tap: Left / 2-Finger: Right)",
                "X68000 鼠标触控板 (拖动:移动 / 单击:左键 / 双指点击:右键)"
            ),
            dp(12f),
            sensBtnRect.centerY() + dp(4f),
            hintPaint
        )

        btnPaint.color = Color.parseColor("#1E293B")
        btnStrokePaint.color = Color.parseColor("#475569")
        canvas.drawRoundRect(sensBtnRect, dp(6f), dp(6f), btnPaint)
        canvas.drawRoundRect(sensBtnRect, dp(6f), dp(6f), btnStrokePaint)
        textPaint.textSize = dp(11f)
        canvas.drawText(sensLabels[sensitivityIndex], sensBtnRect.centerX(), sensBtnRect.centerY() + dp(4f), textPaint)

        val r = dp(10f)
        canvas.drawRoundRect(padRect, r, r, padFillPaint)
        canvas.save()
        canvas.clipRect(padRect)
        val step = dp(32f)
        var gx = padRect.left + step
        while (gx < padRect.right) {
            canvas.drawLine(gx, padRect.top, gx, padRect.bottom, gridPaint)
            gx += step
        }
        var gy = padRect.top + step
        while (gy < padRect.bottom) {
            canvas.drawLine(padRect.left, gy, padRect.right, gy, gridPaint)
            gy += step
        }
        if (activeCursorX >= 0f && activeCursorY >= 0f) {
            canvas.drawCircle(activeCursorX, activeCursorY, dp(22f), ripplePaint)
        }
        canvas.restore()
        canvas.drawRoundRect(padRect, r, r, padStrokePaint)

        drawMouseBtn(canvas, leftBtnRect, UiStrings.t(lang, "左クリック (LEFT)", "LEFT CLICK", "左键点击 (LEFT)"), leftButtonPressed || (tapClickMask and 1) != 0)
        drawMouseBtn(canvas, rightBtnRect, UiStrings.t(lang, "右クリック (RIGHT)", "RIGHT CLICK", "右键点击 (RIGHT)"), rightButtonPressed || (tapClickMask and 2) != 0)
    }

    private fun drawMouseBtn(canvas: Canvas, rect: RectF, label: String, pressed: Boolean) {
        val r = dp(8f)
        btnPaint.color = Color.parseColor(if (pressed) "#2563EB" else "#232A36")
        btnStrokePaint.color = Color.parseColor(if (pressed) "#93C5FD" else "#475569")
        canvas.drawRoundRect(rect, r, r, btnPaint)
        canvas.drawRoundRect(rect, r, r, btnStrokePaint)
        textPaint.textSize = dp(13.5f)
        val fm = textPaint.fontMetrics
        val cy = rect.centerY() - (fm.ascent + fm.descent) * 0.5f
        canvas.drawText(label, rect.centerX(), cy, textPaint)
    }

    private fun syncButtonsToNative() {
        var mask = tapClickMask
        if (leftButtonPressed) mask = mask or 1
        if (rightButtonPressed) mask = mask or 2
        EmulatorController.setTouchpadMouseButtons(mask)
        invalidate()
    }

    private fun updateHeldButtonStates() {
        var l = false
        var r = false
        for (i in 0 until pointers.size()) {
            when (pointers.valueAt(i).role) {
                PointerRole.LEFT_BTN -> l = true
                PointerRole.RIGHT_BTN -> r = true
                else -> {}
            }
        }
        if (l != leftButtonPressed || r != rightButtonPressed) {
            leftButtonPressed = l
            rightButtonPressed = r
            syncButtonsToNative()
        }
    }

    private fun countPadPointers(): Int {
        var c = 0
        for (i in 0 until pointers.size()) {
            if (pointers.valueAt(i).role == PointerRole.PAD) c++
        }
        return c
    }

    private fun triggerMomentaryClick(bit: Int) {
        tapClickMask = tapClickMask or bit
        syncButtonsToNative()
        handler.postDelayed({
            tapClickMask = tapClickMask and bit.inv()
            syncButtonsToNative()
        }, 95L)
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        val action = event.actionMasked
        val idx = event.actionIndex

        when (action) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                val pid = event.getPointerId(idx)
                val x = event.getX(idx)
                val y = event.getY(idx)
                val role = when {
                    sensBtnRect.contains(x, y) -> PointerRole.SENS_BTN
                    leftBtnRect.contains(x, y) -> PointerRole.LEFT_BTN
                    rightBtnRect.contains(x, y) -> PointerRole.RIGHT_BTN
                    else -> PointerRole.PAD
                }
                pointers.put(pid, PointerState(role, x, y, x, y, System.currentTimeMillis(), false))
                if (role == PointerRole.SENS_BTN) {
                    sensitivityIndex = (sensitivityIndex + 1) % sensitivityScales.size
                    invalidate()
                } else if (role == PointerRole.PAD) {
                    val c = countPadPointers()
                    if (c > maxPadPointersDuringGesture) maxPadPointersDuringGesture = c
                    activeCursorX = x
                    activeCursorY = y
                    invalidate()
                } else {
                    updateHeldButtonStates()
                }
                return true
            }

            MotionEvent.ACTION_MOVE -> {
                val scale = sensitivityScales[sensitivityIndex] / resources.displayMetrics.density * 1.4f
                for (i in 0 until event.pointerCount) {
                    val pid = event.getPointerId(i)
                    val st = pointers.get(pid) ?: continue
                    val x = event.getX(i)
                    val y = event.getY(i)
                    if (st.role == PointerRole.PAD) {
                        val dx = (x - st.lastX) * scale
                        val dy = (y - st.lastY) * scale
                        st.lastX = x
                        st.lastY = y
                        if (abs(x - st.downX) > dp(10f) || abs(y - st.downY) > dp(10f)) {
                            st.movedFar = true
                        }
                        fracX += dx
                        fracY += dy
                        val ix = fracX.roundToInt()
                        val iy = fracY.roundToInt()
                        if (ix != 0 || iy != 0) {
                            fracX -= ix
                            fracY -= iy
                            X68kCleanNative.nativeAddMouseDelta(ix, iy)
                        }
                        activeCursorX = x
                        activeCursorY = y
                    }
                }
                invalidate()
                return true
            }

            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> {
                val pid = event.getPointerId(idx)
                val st = pointers.get(pid)
                pointers.remove(pid)
                if (st != null) {
                    if (st.role == PointerRole.PAD) {
                        val elapsed = System.currentTimeMillis() - st.downTime
                        val remainingPad = countPadPointers()
                        if (!st.movedFar && elapsed < 220L && remainingPad == 0) {
                            if (maxPadPointersDuringGesture >= 2) {
                                triggerMomentaryClick(2)
                            } else {
                                triggerMomentaryClick(1)
                            }
                        }
                        if (remainingPad == 0) {
                            maxPadPointersDuringGesture = 0
                            activeCursorX = -1f
                            activeCursorY = -1f
                        }
                        invalidate()
                    } else {
                        updateHeldButtonStates()
                    }
                }
                return true
            }

            MotionEvent.ACTION_CANCEL -> {
                releaseAll()
                return true
            }
        }
        return super.onTouchEvent(event)
    }

    fun releaseAll() {
        pointers.clear()
        maxPadPointersDuringGesture = 0
        leftButtonPressed = false
        rightButtonPressed = false
        tapClickMask = 0
        activeCursorX = -1f
        activeCursorY = -1f
        EmulatorController.setTouchpadMouseButtons(0)
        invalidate()
    }
}
