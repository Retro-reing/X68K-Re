// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
package com.x68kre.clean

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.util.AttributeSet
import android.view.View

/**
 * Compact rectangular FDD0, FDD1, and HDD access lamps.
 * - FDD unmounted: off (unlit)
 * - FDD mounted (idle): lit green
 * - FDD active (accessing): lit red
 * - HDD active (accessing): lit red
 */
class DriveLampView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : View(context, attrs) {

    private var fd1Active = false
    private var fd2Active = false
    private var hddActive = false
    private var fd1Mounted = false
    private var fd2Mounted = false
    private var hddMounted = false

    private val bezelPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#181C24")
        style = Paint.Style.FILL
    }
    private val borderPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#3B4252")
        style = Paint.Style.STROKE
        strokeWidth = 1.5f
    }
    private val ledPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.FILL
    }
    private val glowPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.FILL
    }

    private val lampW = dp(18f)
    private val lampH = dp(10f)
    private val gap = dp(5f)
    private val pad = dp(2f)

    private fun dp(v: Float): Float = v * resources.displayMetrics.density

    override fun onMeasure(widthMeasureSpec: Int, heightMeasureSpec: Int) {
        val w = (lampW * 3f + gap * 2f + pad * 2f).toInt()
        val h = (lampH + pad * 2f).toInt()
        setMeasuredDimension(
            resolveSize(w, widthMeasureSpec),
            resolveSize(h, heightMeasureSpec)
        )
    }

    fun updateFromStatusFlags(flags: Int) {
        val a1 = (flags and X68kCleanNative.STATUS_FD1_ACTIVE) != 0
        val a2 = (flags and X68kCleanNative.STATUS_FD2_ACTIVE) != 0
        val ah = (flags and X68kCleanNative.STATUS_HDD_ACTIVE) != 0
        val m1 = (flags and X68kCleanNative.STATUS_FD1_MOUNTED) != 0
        val m2 = (flags and X68kCleanNative.STATUS_FD2_MOUNTED) != 0
        val mh = (flags and X68kCleanNative.STATUS_HDD_MOUNTED) != 0

        if (a1 != fd1Active || a2 != fd2Active || ah != hddActive ||
            m1 != fd1Mounted || m2 != fd2Mounted || mh != hddMounted
        ) {
            fd1Active = a1
            fd2Active = a2
            hddActive = ah
            fd1Mounted = m1
            fd2Mounted = m2
            hddMounted = mh
            invalidate()
        }
    }

    private fun drawLamp(canvas: Canvas, left: Float, top: Float, mounted: Boolean, isHdd: Boolean, active: Boolean) {
        val outer = RectF(left, top, left + lampW, top + lampH)
        val corner = dp(2.5f)
        canvas.drawRoundRect(outer, corner, corner, bezelPaint)
        canvas.drawRoundRect(outer, corner, corner, borderPaint)

        val inset = dp(1.5f)
        val inner = RectF(left + inset, top + inset, left + lampW - inset, top + lampH - inset)

        val color = when {
            mounted && active -> Color.parseColor("#EF4444")         // FDD / HDD accessing: lit red
            mounted && !isHdd -> Color.parseColor("#22C55E")         // FDD disk inserted (idle): lit green
            mounted && isHdd  -> Color.parseColor("#232A38")         // HDD mounted (idle): unlit standby
            else              -> Color.parseColor("#141820")         // Unmounted: off (unlit)
        }

        if (mounted && active) {
            glowPaint.color = Color.argb(120, 239, 68, 68)
            val glowRect = RectF(left - inset, top - inset, left + lampW + inset, top + lampH + inset)
            canvas.drawRoundRect(glowRect, corner + inset, corner + inset, glowPaint)
        } else if (mounted && !isHdd) {
            glowPaint.color = Color.argb(65, 34, 197, 94)
            val glowRect = RectF(left - inset, top - inset, left + lampW + inset, top + lampH + inset)
            canvas.drawRoundRect(glowRect, corner + inset, corner + inset, glowPaint)
        }

        ledPaint.color = color
        canvas.drawRoundRect(inner, dp(1.5f), dp(1.5f), ledPaint)
    }

    override fun onDraw(canvas: Canvas) {
        val top = (height - lampH) * 0.5f
        val startX = (width - (lampW * 3f + gap * 2f)) * 0.5f
        drawLamp(canvas, startX, top, fd1Mounted, false, fd1Active)
        drawLamp(canvas, startX + lampW + gap, top, fd2Mounted, false, fd2Active)
        drawLamp(canvas, startX + (lampW + gap) * 2f, top, hddMounted, true, hddActive)
    }
}
