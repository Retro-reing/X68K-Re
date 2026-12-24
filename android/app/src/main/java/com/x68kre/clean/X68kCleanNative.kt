// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
package com.x68kre.clean

object X68kCleanNative {
    init {
        System.loadLibrary("x68kreclean")
    }

    // Filter IDs (match GLRenderer::FilterId)
    const val FILTER_NEAREST = 0
    const val FILTER_SHARP_BILINEAR = 1
    const val FILTER_SUPER_XBR = 2
    const val FILTER_XBR_LV2 = 3
    const val FILTER_SCALE2X = 4
    const val FILTER_JINC2_SHARPER = 5
    const val FILTER_CRT_GAMMA = 6
    const val FILTER_CRT_LOTTES = 7
    const val FILTER_CRT_EASYMODE = 8
    const val FILTER_LCD_GRID = 9

    // Aspect modes
    const val ASPECT_4_3 = 0
    const val ASPECT_16_9 = 1
    const val ASPECT_1_1 = 1 // Legacy alias
    const val ASPECT_INTEGER = 2
    const val ASPECT_STRETCH = 3

    // CPU Emulation Core
    const val CPU_C68K = 0
    const val CPU_MUSASHI = 1

    // Internal MIDI Module
    const val MIDI_OFF = 0
    const val MIDI_SC55 = 1
    const val MIDI_MT32 = 2
    const val MIDI_CM32L = 3

    // Joypad hardware types
    const val JOYPAD_2BTN = 0
    const val JOYPAD_6BTN = 1
    const val JOYPAD_CYBERSTICK = 2
    const val JOYPAD_CPSF_MD = 1
    const val JOYPAD_CPSF_SFC = 1

    // RetroPad bit indices (match libretro.h RETRO_DEVICE_ID_JOYPAD_*)
    const val RPAD_B = 0
    const val RPAD_Y = 1
    const val RPAD_SELECT = 2
    const val RPAD_START = 3
    const val RPAD_UP = 4
    const val RPAD_DOWN = 5
    const val RPAD_LEFT = 6
    const val RPAD_RIGHT = 7
    const val RPAD_A = 8
    const val RPAD_X = 9
    const val RPAD_L = 10
    const val RPAD_R = 11

    // Key sources
    const val KEY_SRC_TOUCH = 0
    const val KEY_SRC_HARDWARE = 1

    // ROM mask bits
    const val ROM_IPL = 1 shl 0
    const val ROM_CG = 1 shl 1
    const val ROM_SC55 = 1 shl 2
    const val ROM_MT32 = 1 shl 3
    const val ROM_CM32L = 1 shl 4

    // Status mask bits
    const val STATUS_FD1_ACTIVE = 1 shl 0
    const val STATUS_FD2_ACTIVE = 1 shl 1
    const val STATUS_HDD_ACTIVE = 1 shl 2
    const val STATUS_FD1_MOUNTED = 1 shl 3
    const val STATUS_FD2_MOUNTED = 1 shl 4
    const val STATUS_HDD_MOUNTED = 1 shl 5
    const val STATUS_CAPS_LED = 1 shl 6
    const val STATUS_KANA_LED = 1 shl 7
    const val STATUS_PAUSED = 1 shl 8
    const val STATUS_FAST_FORWARD = 1 shl 9
    const val STATUS_CORE_BOOTED = 1 shl 10
    const val STATUS_SKIP_MODE = 1 shl 11

    // Speed modes
    const val SPEED_NORMAL = 0
    const val SPEED_FF_2X_BGM = 1
    const val SPEED_SKIP_MAX = 2

    @JvmStatic external fun nativeInit(romDir: String, saveDir: String): Boolean
    @JvmStatic external fun nativeSetRomDir(romDir: String)
    @JvmStatic external fun nativeReloadRomsAndReset()
    @JvmStatic external fun nativeShutdown()
    @JvmStatic external fun nativeReset()
    @JvmStatic external fun nativeSetPaused(paused: Boolean)
    @JvmStatic external fun nativeSetFastForward(ff: Boolean)
    @JvmStatic external fun nativeSetSpeedMode(mode: Int)
    @JvmStatic external fun nativeGetActualSpeedX100(): Int

    @JvmStatic external fun nativeMountFdd(drive: Int, path: String, readOnly: Boolean): Boolean
    @JvmStatic external fun nativeUnmountFdd(drive: Int): Boolean
    @JvmStatic external fun nativeMountHdd(slot: Int, path: String): Boolean
    @JvmStatic external fun nativeUnmountHdd(slot: Int): Boolean

    @JvmStatic external fun nativeSaveSnapshot(path: String): Boolean
    @JvmStatic external fun nativeLoadSnapshot(path: String): Boolean

    @JvmStatic external fun nativeSetMachineConfig(
        cpuClockMhz: Int,
        ramSizeMb: Int,
        cpuCore: Int,
        midiMode: Int,
        adpcmLpf: Boolean,
        adjustFrameRates: Boolean,
        bgSpriteDefer: Boolean
    )
    @JvmStatic external fun nativeSetAudioConfig(warmLpf: Boolean, monoOutput: Boolean)
    @JvmStatic external fun nativeSetUdFontConfig(enabled: Boolean, fontPath: String)

    @JvmStatic external fun nativeSetKey(source: Int, scancode: Int, pressed: Boolean)
    @JvmStatic external fun nativeToggleLockKey(scancode: Int): Boolean
    @JvmStatic external fun nativeClearKeys(source: Int)
    @JvmStatic external fun nativeSetPadMask(mask: Int)
    @JvmStatic external fun nativeSetJoypadType(type: Int)
    @JvmStatic external fun nativeSetCyberStickState(stickX: Int, stickY: Int, throttle: Int, buttons: Int)
    @JvmStatic external fun nativeSetMouseEnabled(enabled: Boolean)
    @JvmStatic external fun nativeAddMouseDelta(dx: Int, dy: Int)
    @JvmStatic external fun nativeSetMouseButtons(btnMask: Int)
    @JvmStatic external fun nativeEnsureAudioActive()
    @JvmStatic external fun nativeReopenAudio()

    @JvmStatic external fun nativeGetStatusFlags(): Int
    @JvmStatic external fun nativeGetRomStatus(): Int

    @JvmStatic external fun nativeGlSurfaceCreated()
    @JvmStatic external fun nativeGlSurfaceChanged(width: Int, height: Int)
    @JvmStatic external fun nativeGlDrawFrame()
    @JvmStatic external fun nativeSetShaderParams(
        filterId: Int,
        aspectMode: Int,
        scanlineStrength: Float,
        vignetteStrength: Float,
        aberrationPx: Float,
        curvatureAmount: Float,
        sharpness: Float,
        maskStrength: Float,
        smoothstepEnabled: Boolean,
        scanlineNativeHeight: Float
    )
}
