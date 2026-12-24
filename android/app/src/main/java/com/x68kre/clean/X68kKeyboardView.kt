// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
package com.x68kre.clean

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Typeface
import android.util.AttributeSet
import android.util.SparseArray
import android.view.HapticFeedbackConstants
import android.view.MotionEvent
import android.view.View

class X68kKeyboardView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : View(context, attrs) {

    private data class KeyBox(
        val def: X68kKeyMatrix.KeyDef,
        val rect: RectF
    )

    var hapticEnabled: Boolean = true
    var stickyModifiersEnabled: Boolean = true

    private val keyBoxes = ArrayList<KeyBox>()
    private val activePointers = SparseArray<X68kKeyMatrix.KeyDef>()
    private val pressedCountByScan = HashMap<Int, Int>()
    private val stickyLatched = HashMap<Int, X68kKeyMatrix.KeyDef>()

    private var capsLedOn = false
    private var kanaLedOn = false

    private val bgPaint = Paint().apply { color = Color.parseColor("#14171D") }
    private val keyBasePaint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val keyShadowPaint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val keyStrokePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = 2f
    }
    private val primaryTextPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD)
        textAlign = Paint.Align.CENTER
    }
    private val subTextPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.NORMAL)
        textAlign = Paint.Align.LEFT
    }
    private val kanaTextPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        typeface = Typeface.create(Typeface.SANS_SERIF, Typeface.NORMAL)
        textAlign = Paint.Align.RIGHT
    }
    private val ledPaint = Paint(Paint.ANTI_ALIAS_FLAG)

    fun updateLockLeds(caps: Boolean, kana: Boolean) {
        if (capsLedOn != caps || kanaLedOn != kana) {
            capsLedOn = caps
            kanaLedOn = kana
            invalidate()
        }
    }

    override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
        super.onSizeChanged(w, h, oldw, oldh)
        rebuildKeyBoxes()
    }

    private fun rebuildKeyBoxes() {
        keyBoxes.clear()
        val w = width.toFloat()
        val h = height.toFloat()
        if (w <= 0f || h <= 0f) return

        val rows = X68kKeyMatrix.FULL_ROWS

        val padX = (w * 0.012f).coerceAtLeast(6f)
        val padY = (h * 0.02f).coerceAtLeast(6f)
        val gapX = (w * 0.005f).coerceAtLeast(3f)
        val gapY = (h * 0.015f).coerceAtLeast(4f)

        val usableW = w - padX * 2f
        val usableH = h - padY * 2f
        val rowCount = rows.size
        val rowH = (usableH - gapY * (rowCount - 1)) / rowCount

        for ((rIdx, row) in rows.withIndex()) {
            val totalWeight = row.sumOf { it.widthWeight.toDouble() }.toFloat()
            val rowUsableW = usableW - gapX * (row.size - 1)
            val top = padY + rIdx * (rowH + gapY)
            var x = padX

            val actualRowH = if (rIdx == 0) rowH * 0.88f else rowH
            val rowTop = if (rIdx == 0) top + (rowH - actualRowH) * 0.5f else top

            for (def in row) {
                val kw = rowUsableW * (def.widthWeight / totalWeight)
                keyBoxes.add(KeyBox(def, RectF(x, rowTop, x + kw, rowTop + actualRowH)))
                x += kw + gapX
            }
        }
    }

    override fun onDraw(canvas: Canvas) {
        canvas.drawRect(0f, 0f, width.toFloat(), height.toFloat(), bgPaint)

        for (box in keyBoxes) {
            val def = box.def
            val r = box.rect
            val sc = def.scancode
            val isPressed = (pressedCountByScan[sc] ?: 0) > 0
            val isSticky = stickyLatched.containsKey(sc)
            val isLockActive = (sc == 0x5D && capsLedOn) || (sc == 0x5A && kanaLedOn)

            val corner = (r.height() * 0.16f).coerceIn(5f, 14f)

            val fillColor: Int
            val textColor: Int
            val strokeColor: Int
            when {
                isPressed -> {
                    fillColor = Color.parseColor("#3B82F6")
                    textColor = Color.WHITE
                    strokeColor = Color.parseColor("#93C5FD")
                }
                isSticky -> {
                    fillColor = Color.parseColor("#D97706")
                    textColor = Color.WHITE
                    strokeColor = Color.parseColor("#FCD34D")
                }
                def.style == X68kKeyMatrix.KeyStyle.ACTION -> {
                    fillColor = Color.parseColor("#1D4ED8")
                    textColor = Color.parseColor("#F8FAFC")
                    strokeColor = Color.parseColor("#3B82F6")
                }
                def.style == X68kKeyMatrix.KeyStyle.FUNCTION -> {
                    fillColor = Color.parseColor("#334155")
                    textColor = Color.parseColor("#93C5FD")
                    strokeColor = Color.parseColor("#475569")
                }
                def.style == X68kKeyMatrix.KeyStyle.MODIFIER ||
                def.style == X68kKeyMatrix.KeyStyle.TOGGLE -> {
                    fillColor = Color.parseColor("#2A303C")
                    textColor = Color.parseColor("#E2E8F0")
                    strokeColor = Color.parseColor("#475569")
                }
                else -> {
                    fillColor = Color.parseColor("#E5E7EB")
                    textColor = Color.parseColor("#111827")
                    strokeColor = Color.parseColor("#9CA3AF")
                }
            }

            keyShadowPaint.color = Color.parseColor("#090B0E")
            canvas.drawRoundRect(r.left, r.top + 3f, r.right, r.bottom + 3f, corner, corner, keyShadowPaint)

            keyBasePaint.color = fillColor
            val pressOffset = if (isPressed) 2f else 0f
            val capRect = RectF(r.left, r.top + pressOffset, r.right, r.bottom + pressOffset)
            canvas.drawRoundRect(capRect, corner, corner, keyBasePaint)

            keyStrokePaint.color = strokeColor
            canvas.drawRoundRect(capRect, corner, corner, keyStrokePaint)

            if (def.isToggle) {
                val cx = capRect.right - corner * 0.8f
                val cy = capRect.top + corner * 0.8f
                if (isLockActive) {
                    ledPaint.color = Color.argb(110, 239, 68, 68)
                    canvas.drawCircle(cx, cy, 7.5f, ledPaint)
                    ledPaint.color = Color.parseColor("#EF4444")
                } else {
                    ledPaint.color = Color.parseColor("#4B5563")
                }
                canvas.drawCircle(cx, cy, 4.5f, ledPaint)
            }

            val hasSub = (def.shift != null || def.kana != null)
            primaryTextPaint.color = textColor
            val baseSize = (capRect.height() * (if (def.primary.length > 2) 0.26f else 0.36f))
                .coerceIn(12f, 34f)
            primaryTextPaint.textSize = baseSize

            if (hasSub) {
                val subSize = (capRect.height() * 0.21f).coerceIn(10f, 19f)
                if (def.shift != null) {
                    subTextPaint.textSize = subSize
                    subTextPaint.color = if (isPressed) Color.WHITE else Color.parseColor("#374151")
                    canvas.drawText(def.shift, capRect.left + 6f, capRect.top + subSize + 3f, subTextPaint)
                }
                if (def.kana != null) {
                    kanaTextPaint.textSize = subSize
                    kanaTextPaint.color = if (isPressed) Color.WHITE else Color.parseColor("#1E40AF")
                    canvas.drawText(def.kana, capRect.right - 6f, capRect.bottom - 5f, kanaTextPaint)
                }
                canvas.drawText(
                    def.primary,
                    capRect.centerX() - (if (def.kana != null) 4f else 0f),
                    capRect.centerY() + baseSize * 0.26f,
                    primaryTextPaint
                )
            } else {
                val fm = primaryTextPaint.fontMetrics
                val textY = capRect.centerY() - (fm.ascent + fm.descent) * 0.5f
                canvas.drawText(def.primary, capRect.centerX(), textY, primaryTextPaint)
            }
        }
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        val action = event.actionMasked
        val index = event.actionIndex

        when (action) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                val pointerId = event.getPointerId(index)
                val key = findKeyAt(event.getX(index), event.getY(index))
                if (key != null) {
                    handlePointerDown(pointerId, key)
                }
                return true
            }

            MotionEvent.ACTION_MOVE -> {
                for (i in 0 until event.pointerCount) {
                    val pointerId = event.getPointerId(i)
                    val prevKey = activePointers.get(pointerId)
                    val newKey = findKeyAt(event.getX(i), event.getY(i))
                    if (prevKey?.id != newKey?.id) {
                        if (prevKey != null) {
                            handlePointerUp(pointerId, prevKey, isSlideOff = true)
                        }
                        if (newKey != null) {
                            handlePointerDown(pointerId, newKey)
                        }
                    }
                }
                return true
            }

            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> {
                val pointerId = event.getPointerId(index)
                val key = activePointers.get(pointerId)
                if (key != null) {
                    handlePointerUp(pointerId, key, isSlideOff = false)
                }
                return true
            }

            MotionEvent.ACTION_CANCEL -> {
                releaseAllTouchKeys()
                return true
            }
        }
        return super.onTouchEvent(event)
    }

    private fun findKeyAt(x: Float, y: Float): X68kKeyMatrix.KeyDef? {
        for (box in keyBoxes) {
            if (box.rect.contains(x, y)) {
                return box.def
            }
        }
        return null
    }

    private fun handlePointerDown(pointerId: Int, key: X68kKeyMatrix.KeyDef) {
        activePointers.put(pointerId, key)
        if (hapticEnabled) {
            performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP)
        }

        if (key.isToggle) {
            val nowOn = X68kCleanNative.nativeToggleLockKey(key.scancode)
            if (key.scancode == 0x5D) capsLedOn = nowOn
            if (key.scancode == 0x5A) kanaLedOn = nowOn
            invalidate()
            return
        }

        val sc = key.scancode
        val count = (pressedCountByScan[sc] ?: 0) + 1
        pressedCountByScan[sc] = count
        if (count == 1) {
            X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_TOUCH, sc, true)
        }
        invalidate()
    }

    private fun handlePointerUp(pointerId: Int, key: X68kKeyMatrix.KeyDef, isSlideOff: Boolean) {
        activePointers.remove(pointerId)
        if (key.isToggle) return

        val sc = key.scancode
        val count = ((pressedCountByScan[sc] ?: 1) - 1).coerceAtLeast(0)
        if (count == 0) {
            pressedCountByScan.remove(sc)
            if (stickyModifiersEnabled && key.isStickyModifier && !isSlideOff) {
                if (stickyLatched.containsKey(sc)) {
                    stickyLatched.remove(sc)
                    X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_TOUCH, sc, false)
                } else {
                    stickyLatched[sc] = key
                    X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_TOUCH, sc, true)
                }
            } else {
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_TOUCH, sc, false)
                if (!key.isStickyModifier && stickyLatched.isNotEmpty() && !isSlideOff) {
                    val toRelease = stickyLatched.values.toList()
                    stickyLatched.clear()
                    for (mod in toRelease) {
                        if ((pressedCountByScan[mod.scancode] ?: 0) == 0) {
                            X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_TOUCH, mod.scancode, false)
                        }
                    }
                }
            }
        } else {
            pressedCountByScan[sc] = count
        }
        invalidate()
    }

    fun releaseAllTouchKeys() {
        activePointers.clear()
        pressedCountByScan.clear()
        stickyLatched.clear()
        X68kCleanNative.nativeClearKeys(X68kCleanNative.KEY_SRC_TOUCH)
        invalidate()
    }
}
