// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
package com.x68kre.clean

import android.content.Context
import android.content.SharedPreferences

class AppPrefs(context: Context) {
    private val prefs: SharedPreferences =
        context.applicationContext.getSharedPreferences("x68kre_clean_prefs", Context.MODE_PRIVATE)

    init {
        val ver = prefs.getInt("prefs_version", 1)
        if (ver < 3) {
            val editor = prefs.edit()
            if (ver < 2) {
                editor.putInt("cpu_clock_mhz", 10)
                    .putInt("ram_size_mb", 12)
            }
            editor.putFloat("curvature_amount", 0.0f)
                .putBoolean("scanline_enabled", false)
                .putFloat("scanline_strength", 0.0f)
                .putFloat("scanline_height", 0f)
                .putInt("prefs_version", 3)
                .apply()
        }
    }

    var filterId: Int
        get() = prefs.getInt("filter_id", X68kCleanNative.FILTER_SUPER_XBR)
        set(v) = prefs.edit().putInt("filter_id", v).apply()

    var aspectMode: Int
        get() = prefs.getInt("aspect_mode", X68kCleanNative.ASPECT_4_3)
        set(v) = prefs.edit().putInt("aspect_mode", v).apply()

    var scanlineEnabled: Boolean
        get() = prefs.getBoolean("scanline_enabled", false)
        set(v) = prefs.edit().putBoolean("scanline_enabled", v).apply()

    var scanlineStrength: Float
        get() = prefs.getFloat("scanline_strength", 0.0f)
        set(v) = prefs.edit().putFloat("scanline_strength", v).apply()

    var vignetteStrength: Float
        get() = prefs.getFloat("vignette_strength", 0.08f)
        set(v) = prefs.edit().putFloat("vignette_strength", v).apply()

    var aberrationPx: Float
        get() = prefs.getFloat("aberration_px", 0.2f)
        set(v) = prefs.edit().putFloat("aberration_px", v).apply()

    var curvatureAmount: Float
        get() = prefs.getFloat("curvature_amount", 0.0f)
        set(v) = prefs.edit().putFloat("curvature_amount", v).apply()

    var sharpness: Float
        get() = prefs.getFloat("sharpness", 0.65f)
        set(v) = prefs.edit().putFloat("sharpness", v).apply()

    var maskStrength: Float
        get() = prefs.getFloat("mask_strength", 0.10f)
        set(v) = prefs.edit().putFloat("mask_strength", v).apply()

    var smoothstepEnabled: Boolean
        get() = prefs.getBoolean("smoothstep_enabled", true)
        set(v) = prefs.edit().putBoolean("smoothstep_enabled", v).apply()

    // 0f = auto match native height (256/512), > 0f = fixed line count (e.g. 256f)
    var scanlineNativeHeight: Float
        get() = prefs.getFloat("scanline_height", 0f)
        set(v) = prefs.edit().putFloat("scanline_height", v).apply()

    fun isCrtFilter(id: Int = filterId): Boolean =
        id == X68kCleanNative.FILTER_CRT_GAMMA ||
        id == X68kCleanNative.FILTER_CRT_LOTTES ||
        id == X68kCleanNative.FILTER_CRT_EASYMODE

    fun resetFilterParamsToDefault(id: Int = filterId) {
        scanlineEnabled = false
        scanlineStrength = 0.0f
        curvatureAmount = 0.0f
        sharpness = 0.65f
        smoothstepEnabled = true
        scanlineNativeHeight = 0f

        if (isCrtFilter(id)) {
            vignetteStrength = 0.12f
            aberrationPx = 0.4f
            maskStrength = 0.35f
        } else if (id == X68kCleanNative.FILTER_LCD_GRID) {
            vignetteStrength = 0.08f
            aberrationPx = 0.0f
            maskStrength = 0.50f
        } else {
            vignetteStrength = 0.08f
            aberrationPx = 0.2f
            maskStrength = 0.10f
        }
    }

    fun clearFilterEffects() {
        scanlineEnabled = false
        scanlineStrength = 0.0f
        vignetteStrength = 0.0f
        aberrationPx = 0.0f
        curvatureAmount = 0.0f
        sharpness = 0.65f
        maskStrength = 0.0f
        smoothstepEnabled = true
        scanlineNativeHeight = 0f
    }

    var cpuClockMhz: Int
        get() {
            val v = prefs.getInt("cpu_clock_mhz", 10)
            return when {
                v in setOf(10, 16, 25, 33) -> v
                v > 33 -> 33
                else -> 10
            }
        }
        set(v) = prefs.edit().putInt("cpu_clock_mhz", v.coerceIn(10, 33)).apply()

    var ramSizeMb: Int
        get() = prefs.getInt("ram_size_mb", 12).coerceIn(1, 12)
        set(v) = prefs.edit().putInt("ram_size_mb", v.coerceIn(1, 12)).apply()

    var cpuCore: Int
        get() = prefs.getInt("cpu_core", X68kCleanNative.CPU_C68K).coerceIn(0, 1)
        set(v) = prefs.edit().putInt("cpu_core", v.coerceIn(0, 1)).apply()

    var midiMode: Int
        get() = prefs.getInt("midi_mode", X68kCleanNative.MIDI_OFF).coerceIn(0, 3)
        set(v) = prefs.edit().putInt("midi_mode", v.coerceIn(0, 3)).apply()

    var adpcmLpf: Boolean
        get() = prefs.getBoolean("adpcm_lpf", true)
        set(v) = prefs.edit().putBoolean("adpcm_lpf", v).apply()

    var warmLpf: Boolean
        get() = prefs.getBoolean("warm_lpf", true)
        set(v) = prefs.edit().putBoolean("warm_lpf", v).apply()

    var monoAudio: Boolean
        get() = prefs.getBoolean("mono_audio", false)
        set(v) = prefs.edit().putBoolean("mono_audio", v).apply()

    var adjustFrameRates: Boolean
        get() = prefs.getBoolean("adjust_frame_rates", true)
        set(v) = prefs.edit().putBoolean("adjust_frame_rates", v).apply()

    var bgSpriteDefer: Boolean
        get() = prefs.getBoolean("bg_sprite_defer", true)
        set(v) = prefs.edit().putBoolean("bg_sprite_defer", v).apply()

    // 0 = JoyPad 2-Btn, 1 = JoyPad 6-Btn, 2 = Cyber Stick (CZ-8NJ2),
    // 3 = Numpad 8/2/4/6 + ZX, 4 = Cursor + Space/RET, 5 = Numpad + Space/RET,
    // 6 = Pad Mouse
    var gamepadMode: Int
        get() = prefs.getInt("gamepad_mode", 0).coerceIn(0, 6)
        set(v) = prefs.edit().putInt("gamepad_mode", v.coerceIn(0, 6)).apply()

    // false = R-Stick Flight(X/Y) + L-Stick Y Throttle (default)
    // true  = L-Stick Flight(X/Y) + R-Stick Y Throttle (swapped)
    var cyberStickSwapSticks: Boolean
        get() = prefs.getBoolean("cyber_stick_swap_sticks", false)
        set(v) = prefs.edit().putBoolean("cyber_stick_swap_sticks", v).apply()

    // Replace X68000 CGROM text glyphs live with SIL OFL 1.1 BIZ UDGothic overlay
    var useUdFont: Boolean
        get() = prefs.getBoolean("use_ud_font", false)
        set(v) = prefs.edit().putBoolean("use_ud_font", v).apply()

    var dualScreenEnabled: Boolean
        get() = prefs.getBoolean("dual_screen_enabled", true)
        set(v) = prefs.edit().putBoolean("dual_screen_enabled", v).apply()

    var swapDisplays: Boolean
        get() = prefs.getBoolean("swap_displays", false)
        set(v) = prefs.edit().putBoolean("swap_displays", v).apply()

    var hapticFeedback: Boolean
        get() = prefs.getBoolean("haptic_feedback", true)
        set(v) = prefs.edit().putBoolean("haptic_feedback", v).apply()

    var stickyModifiers: Boolean
        get() = prefs.getBoolean("sticky_modifiers", true)
        set(v) = prefs.edit().putBoolean("sticky_modifiers", v).apply()

    var singleScreenShowKeyboard: Boolean
        get() = prefs.getBoolean("single_show_kb", true)
        set(v) = prefs.edit().putBoolean("single_show_kb", v).apply()

    var bottomTab: Int
        get() = prefs.getInt("bottom_tab", 0).coerceIn(0, 2)
        set(v) = prefs.edit().putInt("bottom_tab", v.coerceIn(0, 2)).apply()

    var stateSaveTreeUri: String?
        get() = prefs.getString("state_save_tree_uri", null)
        set(v) {
            if (v.isNullOrEmpty()) prefs.edit().remove("state_save_tree_uri").apply()
            else prefs.edit().putString("state_save_tree_uri", v).apply()
        }

    var biosFolderTreeUri: String?
        get() = prefs.getString("bios_folder_tree_uri", null)
        set(v) {
            if (v.isNullOrEmpty()) prefs.edit().remove("bios_folder_tree_uri").apply()
            else prefs.edit().putString("bios_folder_tree_uri", v).apply()
        }

    var lastMediaFolderUri: String?
        get() = prefs.getString("last_media_folder_uri", null)
        set(v) {
            if (v.isNullOrEmpty()) prefs.edit().remove("last_media_folder_uri").apply()
            else prefs.edit().putString("last_media_folder_uri", v).apply()
        }

    var fdd1FolderUri: String?
        get() = prefs.getString("fdd1_folder_uri", null)
        set(v) {
            if (v.isNullOrEmpty()) prefs.edit().remove("fdd1_folder_uri").apply()
            else prefs.edit().putString("fdd1_folder_uri", v).apply()
        }

    // 0 = Japanese, 1 = English, 2 = Simplified Chinese
    var uiLanguage: Int
        get() = prefs.getInt("ui_language", 0).coerceIn(0, 2)
        set(v) = prefs.edit().putInt("ui_language", v.coerceIn(0, 2)).apply()

    val isEnglish: Boolean
        get() = uiLanguage == 1

    val isChinese: Boolean
        get() = uiLanguage == 2
}
