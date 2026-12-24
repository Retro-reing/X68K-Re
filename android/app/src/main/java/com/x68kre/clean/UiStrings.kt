// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
package com.x68kre.clean

import android.content.Context

object UiStrings {
    const val LANG_JA = 0
    const val LANG_EN = 1
    const val LANG_ZH = 2

    fun lang(context: Context): Int = EmulatorController.getPrefs(context).uiLanguage

    fun isEn(context: Context): Boolean = EmulatorController.getPrefs(context).isEnglish

    fun t(lang: Int, ja: String, enText: String, zhText: String): String = when (lang) {
        LANG_EN -> enText
        LANG_ZH -> zhText
        else -> ja
    }

    fun t(en: Boolean, ja: String, enText: String): String = if (en) enText else ja

    fun filterName(info: EmulatorController.FilterInfo, lang: Int): String {
        if (lang == LANG_JA) return info.name
        if (lang == LANG_ZH) {
            return when (info.id) {
                X68kCleanNative.FILTER_NEAREST -> "Nearest (原始像素)"
                X68kCleanNative.FILTER_SHARP_BILINEAR -> "Sharp Bilinear"
                X68kCleanNative.FILTER_SUPER_XBR -> "Super-xBR 2-Pass (超分辨率)"
                X68kCleanNative.FILTER_XBR_LV2 -> "xBR-lv2 (超分辨率)"
                X68kCleanNative.FILTER_SCALE2X -> "Scale2x / EPX"
                X68kCleanNative.FILTER_JINC2_SHARPER -> "Jinc2-Sharper"
                X68kCleanNative.FILTER_CRT_GAMMA -> "X68K CRT (伽马校正)"
                X68kCleanNative.FILTER_CRT_LOTTES -> "CRT-Lottes"
                X68kCleanNative.FILTER_CRT_EASYMODE -> "CRT-Easymode"
                X68kCleanNative.FILTER_LCD_GRID -> "LCD-Grid"
                else -> info.name
            }
        }
        return when (info.id) {
            X68kCleanNative.FILTER_NEAREST -> "Nearest (Pixel)"
            X68kCleanNative.FILTER_SHARP_BILINEAR -> "Sharp Bilinear"
            X68kCleanNative.FILTER_SUPER_XBR -> "Super-xBR 2-Pass (Hi-Res)"
            X68kCleanNative.FILTER_XBR_LV2 -> "xBR-lv2 (Hi-Res)"
            X68kCleanNative.FILTER_SCALE2X -> "Scale2x / EPX"
            X68kCleanNative.FILTER_JINC2_SHARPER -> "Jinc2-Sharper"
            X68kCleanNative.FILTER_CRT_GAMMA -> "X68K CRT (Gamma)"
            X68kCleanNative.FILTER_CRT_LOTTES -> "CRT-Lottes"
            X68kCleanNative.FILTER_CRT_EASYMODE -> "CRT-Easymode"
            X68kCleanNative.FILTER_LCD_GRID -> "LCD-Grid"
            else -> info.name
        }
    }

    fun filterName(info: EmulatorController.FilterInfo, en: Boolean): String =
        filterName(info, if (en) LANG_EN else LANG_JA)

    fun filterDesc(info: EmulatorController.FilterInfo, lang: Int): String {
        if (lang == LANG_JA) return info.shortDesc
        if (lang == LANG_ZH) {
            return when (info.id) {
                X68kCleanNative.FILTER_NEAREST -> "无插值锐利像素显示"
                X68kCleanNative.FILTER_SHARP_BILINEAR -> "整数预缩放，极低模糊清晰显示"
                X68kCleanNative.FILTER_SUPER_XBR -> "双通道斜向插值与边缘增强"
                X68kCleanNative.FILTER_XBR_LV2 -> "5x5 邻域边缘检测高清缩放"
                X68kCleanNative.FILTER_SCALE2X -> "面向像素画的2倍边缘插值"
                X68kCleanNative.FILTER_JINC2_SHARPER -> "高质量窗函数Sinc插值 (文字/CG)"
                X68kCleanNative.FILTER_CRT_GAMMA -> "带 EOTF/OETF 伽马校正的锐利 CRT"
                X68kCleanNative.FILTER_CRT_LOTTES -> "高斯扫描线与光栅曲面效果"
                X68kCleanNative.FILTER_CRT_EASYMODE -> "文字清晰的 PC 显示器风格 CRT"
                X68kCleanNative.FILTER_LCD_GRID -> "掌机风格 RGB 子像素网格"
                else -> info.shortDesc
            }
        }
        return when (info.id) {
            X68kCleanNative.FILTER_NEAREST -> "Crisp integer-free raw pixels"
            X68kCleanNative.FILTER_SHARP_BILINEAR -> "Integer prescale with minimal blur"
            X68kCleanNative.FILTER_SUPER_XBR -> "2-pass diagonal & edge enhancement"
            X68kCleanNative.FILTER_XBR_LV2 -> "5x5 edge-directed hi-res scaling"
            X68kCleanNative.FILTER_SCALE2X -> "2x pixel-art edge interpolation"
            X68kCleanNative.FILTER_JINC2_SHARPER -> "Windowed-Sinc upscale (Text/CG)"
            X68kCleanNative.FILTER_CRT_GAMMA -> "Sharp CRT with EOTF/OETF gamma"
            X68kCleanNative.FILTER_CRT_LOTTES -> "Gaussian scanlines & aperture grille"
            X68kCleanNative.FILTER_CRT_EASYMODE -> "Readable sharp PC-monitor CRT"
            X68kCleanNative.FILTER_LCD_GRID -> "Handheld-style RGB subpixel grid"
            else -> info.shortDesc
        }
    }

    fun filterDesc(info: EmulatorController.FilterInfo, en: Boolean): String =
        filterDesc(info, if (en) LANG_EN else LANG_JA)
}
