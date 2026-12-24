// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
package com.x68kre.clean

import android.graphics.Color
import android.graphics.drawable.GradientDrawable
import android.widget.Button

/**
 * Unified 5-category button color palette shared across Retro-reing series
 * (X68K | Re, NP2 KAI | Re, PC-8801).
 *
 * Categories:
 *   1. EXCLUSIVE   — Mutually exclusive live options (no reboot required)
 *   2. REBOOT      — Changes that require confirmation & reboot (or Reset action)
 *   3. ACTION      — Frequent per-session actions (FDD/HDD/Save/Load/Swap)
 *      ACTION_WARN — Active state alert overrides (Pause / FF / SKIP)
 *      ACTION_SUB  — Low-emphasis secondary action (Eject)
 *   4. SETUP       — Rarely changed environment/config buttons (BIOS, folders, licenses)
 *   5. DUAL_TOGGLE — Two-press mode switch / sub-mode toggle (thick 2dp border)
 */
object ButtonTheme {

    enum class Role {
        EXCLUSIVE,
        REBOOT,
        ACTION,
        ACTION_WARN,
        ACTION_SUB,
        SETUP,
        DUAL_TOGGLE
    }

    fun apply(
        btn: Button,
        role: Role,
        active: Boolean,
        density: Float,
        customActiveBg: String? = null,
        customActiveStroke: String? = null
    ) {
        val radius = 6f * density
        val dp1 = (1f * density).toInt().coerceAtLeast(1)
        val dp2 = (2f * density).toInt().coerceAtLeast(2)

        val bgHex: String
        val strokeHex: String
        val strokeWidth: Int

        when (role) {
            Role.EXCLUSIVE -> {
                bgHex = if (active) (customActiveBg ?: "#2563EB") else "#242B38"
                strokeHex = if (active) (customActiveStroke ?: "#60A5FA") else "#3B465B"
                strokeWidth = dp1
            }
            Role.REBOOT -> {
                bgHex = if (active) (customActiveBg ?: "#DC2626") else "#2D2224"
                strokeHex = if (active) (customActiveStroke ?: "#F87171") else "#643A3E"
                strokeWidth = dp1
            }
            Role.ACTION -> {
                bgHex = if (active) (customActiveBg ?: "#0D9488") else "#1E2A2A"
                strokeHex = if (active) (customActiveStroke ?: "#5EEAD4") else "#355050"
                strokeWidth = dp1
            }
            Role.ACTION_WARN -> {
                bgHex = if (active) (customActiveBg ?: "#DC2626") else "#1E2A2A"
                strokeHex = if (active) (customActiveStroke ?: "#FCA5A5") else "#355050"
                strokeWidth = dp1
            }
            Role.ACTION_SUB -> {
                bgHex = if (active) (customActiveBg ?: "#334155") else "#262D3B"
                strokeHex = if (active) (customActiveStroke ?: "#64748B") else "#3B465B"
                strokeWidth = dp1
            }
            Role.SETUP -> {
                bgHex = if (active) (customActiveBg ?: "#475569") else "#1D222E"
                strokeHex = if (active) (customActiveStroke ?: "#94A3B8") else "#334155"
                strokeWidth = dp1
            }
            Role.DUAL_TOGGLE -> {
                bgHex = if (active) (customActiveBg ?: "#7C3AED") else "#282236"
                strokeHex = if (active) (customActiveStroke ?: "#C4B5FD") else "#4A3E66"
                strokeWidth = dp2
            }
        }

        btn.background = GradientDrawable().apply {
            setColor(Color.parseColor(bgHex))
            cornerRadius = radius
            setStroke(strokeWidth, Color.parseColor(strokeHex))
        }
    }
}
