// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
package com.x68kre.clean

import android.app.Activity
import android.app.AlertDialog
import android.content.Context
import android.content.Intent
import android.media.AudioAttributes
import android.media.AudioFocusRequest
import android.media.AudioManager
import android.net.Uri
import android.os.Handler
import android.os.Looper
import android.provider.DocumentsContract
import android.provider.OpenableColumns
import android.util.Log
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.widget.Toast
import androidx.activity.result.contract.ActivityResultContract
import androidx.documentfile.provider.DocumentFile
import org.json.JSONObject
import java.io.File
import java.io.FileInputStream
import java.io.FileOutputStream
import java.util.Locale
import java.util.concurrent.CopyOnWriteArrayList
import java.util.zip.ZipInputStream
import kotlin.math.abs
import kotlin.math.roundToInt

object EmulatorController {

    data class FilterInfo(
        val id: Int,
        val name: String,
        val shortDesc: String
    )

    val FILTERS = listOf(
        FilterInfo(X68kCleanNative.FILTER_NEAREST, "Nearest (原寸ドット)", "補間なしのくっきりドット表示"),
        FilterInfo(X68kCleanNative.FILTER_SHARP_BILINEAR, "Sharp Bilinear", "整数プリスケールで滲み最小の鮮明表示"),
        FilterInfo(X68kCleanNative.FILTER_SUPER_XBR, "Super-xBR 2-Pass (高解像度化)", "2パス斜め補間+輪郭強調で滑らか高精細化"),
        FilterInfo(X68kCleanNative.FILTER_XBR_LV2, "xBR-lv2 (高解像度化)", "5x5近傍エッジ検出の高解像度スケーリング"),
        FilterInfo(X68kCleanNative.FILTER_SCALE2X, "Scale2x / EPX", "ドット絵向け2倍エッジ補間"),
        FilterInfo(X68kCleanNative.FILTER_JINC2_SHARPER, "Jinc2-Sharper", "高品質Windowed-Sinc補間 (文字・CG向け)"),
        FilterInfo(X68kCleanNative.FILTER_CRT_GAMMA, "X68K CRT (ガンマ補正)", "EOTF/OETFガンマ補正付きシャープCRT"),
        FilterInfo(X68kCleanNative.FILTER_CRT_LOTTES, "CRT-Lottes", "ガウシアン走査線+アパーチャグリル+湾曲"),
        FilterInfo(X68kCleanNative.FILTER_CRT_EASYMODE, "CRT-Easymode", "文字が読みやすいPCモニタ風シャープCRT"),
        FilterInfo(X68kCleanNative.FILTER_LCD_GRID, "LCD-Grid", "携帯機風RGBサブピクセル格子")
    )

    data class MediaInfo(
        val path: String? = null,
        val fileName: String = ""
    )

    interface StateListener {
        fun onEmulatorStateChanged()
    }

    data class OpenDocRequest(
        val mimeTypes: Array<String> = arrayOf("*/*"),
        val initialUri: Uri? = null
    )

    class OpenDocumentWithInitialUri : ActivityResultContract<OpenDocRequest, Uri?>() {
        override fun createIntent(context: Context, input: OpenDocRequest): Intent {
            val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
                addCategory(Intent.CATEGORY_OPENABLE)
                type = if (input.mimeTypes.size == 1) input.mimeTypes[0] else "*/*"
                if (input.mimeTypes.size > 1) {
                    putExtra(Intent.EXTRA_MIME_TYPES, input.mimeTypes)
                }
                if (input.initialUri != null) {
                    putExtra(DocumentsContract.EXTRA_INITIAL_URI, input.initialUri)
                }
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION)
            }
            return intent
        }

        override fun parseResult(resultCode: Int, intent: Intent?): Uri? {
            return if (resultCode == Activity.RESULT_OK) intent?.data else null
        }
    }

    private const val PATH_HINTS_FILE_NAME = "x68kre_clean_paths.json"

    private val listeners = CopyOnWriteArrayList<StateListener>()
    private var appContext: Context? = null
    private lateinit var prefs: AppPrefs

    @Volatile var isCoreInitialized: Boolean = false
        private set
    @Volatile var isPaused: Boolean = false
        private set
    @Volatile var speedMode: Int = X68kCleanNative.SPEED_NORMAL
        private set
    val isFf2xBgm: Boolean
        get() = speedMode == X68kCleanNative.SPEED_FF_2X_BGM
    val isSkipMax: Boolean
        get() = speedMode == X68kCleanNative.SPEED_SKIP_MAX
    val isFastForward: Boolean
        get() = speedMode != X68kCleanNative.SPEED_NORMAL
    @Volatile var lastError: String? = null
        private set

    @Volatile var isMainScreenActive: Boolean = false
        private set
    private val mainHandler = Handler(Looper.getMainLooper())
    private var audioFocusRequest: AudioFocusRequest? = null

    private val fddDrives = Array(2) { MediaInfo() }
    private val hddDrives = Array(2) { MediaInfo() }

    @Volatile var fdd1SourceUri: Uri? = null
    @Volatile var lastMediaSourceUri: Uri? = null
    @Volatile var pendingPickType: Int = 0 // 0=FDD, 1=HDD
    @Volatile var pendingPickSlot: Int = 0
    @Volatile var isMouseActive: Boolean = false
        private set

    private var cachedSlotCacheKey: String? = null
    private var cachedExistingSlots: Set<Int> = emptySet()

    // Gamepad state bits (RetroPad bit indices)
    private var padDirDpad = 0
    private var padDirAxis = 0
    private var padBtnMask = 0

    // Keyboard-mapped gamepad state
    private var gpUp = false
    private var gpDown = false
    private var gpLeft = false
    private var gpRight = false
    private var gpBtnA = false
    private var gpBtnB = false
    private var gpBtnX = false
    private var gpBtnY = false

    // Sharp CZ-8NJ2 Cyber Stick state (0..255 axes with 128 center, 10-bit button mask)
    private var cyberX = 128
    private var cyberY = 128
    private var cyberThrottle = 128
    private var cyberKeyBtns = 0
    private var cyberAxisBtns = 0

    // Unified mouse button & analog-stick cursor state
    private var touchpadMouseBtnMask = 0
    private var padMouseLeftMask = 0
    private var padMouseRightMask = 0
    private var mouseStickX = 0f
    private var mouseStickY = 0f
    private var mouseDpadUp = false
    private var mouseDpadDown = false
    private var mouseDpadLeft = false
    private var mouseDpadRight = false
    private var mouseSlowMask = 0
    private var mouseFastMask = 0
    private var mouseSlowAxis = false
    private var mouseFastAxis = false
    private var mouseStickFracX = 0f
    private var mouseStickFracY = 0f
    private var mouseStickTickRunning = false

    private val mouseStickRunnable = object : Runnable {
        override fun run() {
            if (!isCoreInitialized || !isMainScreenActive || isPaused) {
                mouseStickTickRunning = false
                mouseStickFracX = 0f
                mouseStickFracY = 0f
                return
            }

            fun curve(v: Float): Float {
                val a = abs(v)
                if (a <= 0.14f) return 0f
                val n = ((a - 0.14f) / 0.86f).coerceIn(0f, 1f)
                val s = 0.35f * n + 0.65f * n * n
                return if (v < 0f) -s else s
            }

            var vx = curve(mouseStickX)
            var vy = curve(mouseStickY)
            if (::prefs.isInitialized && prefs.gamepadMode == 6) {
                if (mouseDpadLeft) vx -= 0.70f
                if (mouseDpadRight) vx += 0.70f
                if (mouseDpadUp) vy -= 0.70f
                if (mouseDpadDown) vy += 0.70f
            }
            vx = vx.coerceIn(-1f, 1f)
            vy = vy.coerceIn(-1f, 1f)

            val isActive = (vx != 0f || vy != 0f)
            if (!isActive) {
                mouseStickTickRunning = false
                mouseStickFracX = 0f
                mouseStickFracY = 0f
                return
            }

            val slow = (mouseSlowMask != 0) || mouseSlowAxis
            val fast = (mouseFastMask != 0) || mouseFastAxis
            var speed = 7.5f
            if (slow && !fast) speed *= 0.45f
            else if (fast && !slow) speed *= 1.85f

            mouseStickFracX += vx * speed
            mouseStickFracY += vy * speed
            val ix = mouseStickFracX.roundToInt()
            val iy = mouseStickFracY.roundToInt()
            if (ix != 0 || iy != 0) {
                mouseStickFracX -= ix
                mouseStickFracY -= iy
                X68kCleanNative.nativeAddMouseDelta(ix, iy)
            }
            mainHandler.postDelayed(this, 16L)
        }
    }

    private fun syncMouseButtonsToNative() {
        var mask = touchpadMouseBtnMask
        if (padMouseLeftMask != 0) mask = mask or 1
        if (padMouseRightMask != 0) mask = mask or 2
        if (isCoreInitialized) {
            X68kCleanNative.nativeSetMouseButtons(mask)
        }
    }

    fun setTouchpadMouseButtons(mask: Int) {
        touchpadMouseBtnMask = mask and 0x03
        syncMouseButtonsToNative()
    }

    private fun isMouseStickActive(): Boolean {
        val dpadOn = ::prefs.isInitialized && prefs.gamepadMode == 6 &&
            (mouseDpadLeft || mouseDpadRight || mouseDpadUp || mouseDpadDown)
        return abs(mouseStickX) > 0.14f || abs(mouseStickY) > 0.14f || dpadOn
    }

    private fun updateMouseStickTicker() {
        if (isCoreInitialized && isMainScreenActive && !isPaused && isMouseStickActive()) {
            if (!mouseStickTickRunning) {
                mouseStickTickRunning = true
                mainHandler.post(mouseStickRunnable)
            }
        } else if (mouseStickTickRunning) {
            mainHandler.removeCallbacks(mouseStickRunnable)
            mouseStickTickRunning = false
            mouseStickFracX = 0f
            mouseStickFracY = 0f
        }
    }

    private fun clearPadMouseState() {
        mouseStickX = 0f
        mouseStickY = 0f
        mouseDpadUp = false
        mouseDpadDown = false
        mouseDpadLeft = false
        mouseDpadRight = false
        mouseSlowMask = 0
        mouseFastMask = 0
        mouseSlowAxis = false
        mouseFastAxis = false
        mouseStickFracX = 0f
        mouseStickFracY = 0f
        padMouseLeftMask = 0
        padMouseRightMask = 0
        if (mouseStickTickRunning) {
            mainHandler.removeCallbacks(mouseStickRunnable)
            mouseStickTickRunning = false
        }
        syncMouseButtonsToNative()
    }

    fun ensureInit(context: Context): Boolean {
        if (appContext == null) {
            appContext = context.applicationContext
            prefs = AppPrefs(appContext!!)
        }
        val ctx = appContext!!
        tryRestorePathHintsFromPersistedTrees(ctx)

        val romDir = getRomDir(ctx)
        val saveDir = getSavesDir(ctx)
        File(romDir, "x68000").mkdirs()
        File(romDir, "x68k_cz6bs1").mkdirs()

        val savedBiosTree = prefs.biosFolderTreeUri
        val scsiRomFile = File(File(romDir, "x68k_cz6bs1"), "scsiexrom.bin")
        if (!savedBiosTree.isNullOrEmpty() && (!hasRequiredRomFilesOnDisk(romDir) || !scsiRomFile.exists())) {
            try {
                importRomFolder(ctx, Uri.parse(savedBiosTree), silent = true)
            } catch (_: Exception) {
            }
        }

        X68kCleanNative.nativeSetRomDir(romDir.absolutePath)
        pushShaderParams()
        applyUdFontConfig(ctx)

        if (isCoreInitialized) {
            return true
        }

        applyMachineConfig()
        applyAudioConfig()
        requestGameAudioFocus(ctx)
        val ok = X68kCleanNative.nativeInit(romDir.absolutePath, saveDir.absolutePath)
        isCoreInitialized = ok
        if (ok) {
            lastError = null
            applyJoypadType()
        } else {
            lastError = UiStrings.t(
                prefs.uiLanguage,
                "X68K Cleanコアの初期化に失敗しました",
                "Failed to initialize X68K Clean core",
                "X68K Clean 核心初始化失败"
            )
        }
        notifyListeners()
        return ok
    }

    fun getPrefs(context: Context): AppPrefs {
        if (appContext == null) {
            appContext = context.applicationContext
            prefs = AppPrefs(appContext!!)
        }
        return prefs
    }

    fun getRomDir(context: Context): File {
        val ext = context.getExternalFilesDir("roms")
        val dir = ext ?: File(context.filesDir, "roms")
        if (!dir.exists()) dir.mkdirs()
        return dir
    }

    fun getDisksDir(context: Context): File {
        val ext = context.getExternalFilesDir("disks")
        val dir = ext ?: File(context.filesDir, "disks")
        if (!dir.exists()) dir.mkdirs()
        return dir
    }

    fun getSavesDir(context: Context): File {
        val ext = context.getExternalFilesDir("saves")
        val dir = ext ?: File(context.filesDir, "saves")
        if (!dir.exists()) dir.mkdirs()
        return dir
    }

    fun getSnapshotsDir(context: Context): File {
        val ext = context.getExternalFilesDir("snapshots")
        val dir = ext ?: File(context.filesDir, "snapshots")
        if (!dir.exists()) dir.mkdirs()
        return dir
    }

    fun getRomStatusMask(): Int {
        return X68kCleanNative.nativeGetRomStatus()
    }

    fun hasRequiredRoms(): Boolean {
        val m = getRomStatusMask()
        return (m and X68kCleanNative.ROM_IPL) != 0 && (m and X68kCleanNative.ROM_CG) != 0
    }

    private fun hasRequiredRomFilesOnDisk(romRoot: File): Boolean {
        val x68Dir = File(romRoot, "x68000")
        val files = x68Dir.listFiles() ?: return false
        val names = files.filter { it.isFile && it.length() > 0L }.map { it.name.lowercase() }.toSet()
        val hasIpl = names.any { it in setOf("iplrom.dat", "iplrom30.dat", "iplromco.dat", "iplromxv.dat", "rh-ix0897cezz.ic12") }
        val hasCg = names.any { it in setOf("cgrom.dat", "cgrom.tmp") }
        return hasIpl && hasCg
    }

    fun onMainActivityStarted(context: Context) {
        ensureInit(context)
        isMainScreenActive = true
        requestGameAudioFocus(context)
        if (isCoreInitialized && !isPaused) {
            X68kCleanNative.nativeSetPaused(false)
            X68kCleanNative.nativeEnsureAudioActive()
        }
    }

    fun onMainActivityStopped() {
        isMainScreenActive = false
        clearPadMouseState()
        if (isCoreInitialized) {
            X68kCleanNative.nativeSetPaused(true)
            X68kCleanNative.nativeClearKeys(X68kCleanNative.KEY_SRC_TOUCH)
            X68kCleanNative.nativeClearKeys(X68kCleanNative.KEY_SRC_HARDWARE)
        }
    }

    fun onKeyboardActivityStarted(context: Context) {
        ensureInit(context)
        ensureAudioRunning(context)
    }

    fun onKeyboardActivityStopped(context: Context) {
        if (isCoreInitialized) {
            X68kCleanNative.nativeClearKeys(X68kCleanNative.KEY_SRC_TOUCH)
        }
        setTouchpadMouseActive(false)
        onSecondaryClosed(context)
    }

    fun onSecondaryClosed(context: Context) {
        val appCtx = context.applicationContext
        if (isMainScreenActive && isCoreInitialized && !isPaused) {
            ensureAudioRunning(appCtx)
            mainHandler.postDelayed({ ensureAudioRunning(appCtx) }, 120L)
            mainHandler.postDelayed({ ensureAudioRunning(appCtx) }, 400L)
        }
    }

    fun ensureAudioRunning(context: Context) {
        if (!isMainScreenActive || !isCoreInitialized || isPaused) return
        requestGameAudioFocus(context)
        X68kCleanNative.nativeEnsureAudioActive()
    }

    fun reopenAudioAfterSwap(context: Context) {
        if (!isCoreInitialized || isPaused) return
        val appCtx = context.applicationContext
        try {
            val am = appCtx.getSystemService(Context.AUDIO_SERVICE) as AudioManager
            audioFocusRequest?.let {
                am.abandonAudioFocusRequest(it)
            }
            audioFocusRequest = null
        } catch (_: Exception) {
        }
        mainHandler.postDelayed({
            if (!isCoreInitialized || isPaused) return@postDelayed
            requestGameAudioFocus(appCtx)
            X68kCleanNative.nativeReopenAudio()
            try {
                val am = appCtx.getSystemService(Context.AUDIO_SERVICE) as AudioManager
                val vol = am.getStreamVolume(AudioManager.STREAM_MUSIC)
                val maxVol = am.getStreamMaxVolume(AudioManager.STREAM_MUSIC)
                Log.e("X68KCleanDiag", "Audio reopened after swap: swap=${if (::prefs.isInitialized) prefs.swapDisplays else false} musicVol=$vol/$maxVol")
            } catch (_: Exception) {
            }
        }, 80L)
    }

    private fun requestGameAudioFocus(context: Context, forceRefresh: Boolean = false) {
        try {
            val am = context.applicationContext.getSystemService(Context.AUDIO_SERVICE) as AudioManager
            if (audioFocusRequest == null) {
                val attrs = AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_GAME)
                    .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                    .build()
                audioFocusRequest = AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                    .setAudioAttributes(attrs)
                    .setWillPauseWhenDucked(false)
                    .setAcceptsDelayedFocusGain(true)
                    .setOnAudioFocusChangeListener { focusChange ->
                        Log.e("X68KCleanDiag", "AudioFocus change=$focusChange")
                        if (focusChange == AudioManager.AUDIOFOCUS_GAIN) {
                            if (isMainScreenActive && isCoreInitialized && !isPaused) {
                                mainHandler.post {
                                    appContext?.let { ctx ->
                                        audioFocusRequest?.let { req ->
                                            val audioMgr = ctx.getSystemService(Context.AUDIO_SERVICE) as AudioManager
                                            audioMgr.requestAudioFocus(req)
                                        }
                                    }
                                    X68kCleanNative.nativeEnsureAudioActive()
                                }
                            }
                        } else if (focusChange == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT_CAN_DUCK) {
                            if (isMainScreenActive && isCoreInitialized && !isPaused) {
                                mainHandler.post {
                                    appContext?.let { ctx ->
                                        audioFocusRequest?.let { req ->
                                            val audioMgr = ctx.getSystemService(Context.AUDIO_SERVICE) as AudioManager
                                            audioMgr.requestAudioFocus(req)
                                        }
                                    }
                                    X68kCleanNative.nativeReopenAudio()
                                }
                            }
                        }
                    }
                    .build()
            }
            audioFocusRequest?.let {
                am.requestAudioFocus(it)
            }
        } catch (_: Exception) {
        }
    }

    fun setTouchpadMouseActive(active: Boolean) {
        if (isMouseActive != active) {
            isMouseActive = active
            if (isCoreInitialized) {
                X68kCleanNative.nativeSetMouseEnabled(active)
            }
        }
    }

    fun shutdown() {
        if (isCoreInitialized) {
            X68kCleanNative.nativeShutdown()
            isCoreInitialized = false
        }
    }

    fun reset() {
        if (isCoreInitialized) {
            X68kCleanNative.nativeReset()
            notifyListeners()
        }
    }

    fun togglePause(): Boolean {
        isPaused = !isPaused
        if (isCoreInitialized) {
            X68kCleanNative.nativeSetPaused(isPaused)
        }
        notifyListeners()
        return isPaused
    }

    fun setSpeedMode(mode: Int) {
        val next = when (mode) {
            X68kCleanNative.SPEED_FF_2X_BGM, X68kCleanNative.SPEED_SKIP_MAX -> mode
            else -> X68kCleanNative.SPEED_NORMAL
        }
        speedMode = next
        if (isCoreInitialized) {
            X68kCleanNative.nativeSetSpeedMode(next)
        }
        notifyListeners()
    }

    fun toggleFf2xBgm(): Boolean {
        val next = if (speedMode == X68kCleanNative.SPEED_FF_2X_BGM) X68kCleanNative.SPEED_NORMAL else X68kCleanNative.SPEED_FF_2X_BGM
        setSpeedMode(next)
        return isFf2xBgm
    }

    fun toggleSkipMax(): Boolean {
        val next = if (speedMode == X68kCleanNative.SPEED_SKIP_MAX) X68kCleanNative.SPEED_NORMAL else X68kCleanNative.SPEED_SKIP_MAX
        setSpeedMode(next)
        return isSkipMax
    }

    fun toggleFastForward(): Boolean {
        return toggleFf2xBgm()
    }

    fun getActualSpeedLabel(): String {
        return when (speedMode) {
            X68kCleanNative.SPEED_FF_2X_BGM -> {
                val x100 = if (isCoreInitialized) X68kCleanNative.nativeGetActualSpeedX100() else 200
                String.format(Locale.US, "FF %.1fx", x100 / 100.0)
            }
            X68kCleanNative.SPEED_SKIP_MAX -> {
                val x100 = if (isCoreInitialized) X68kCleanNative.nativeGetActualSpeedX100() else 0
                String.format(Locale.US, "SKIP %.1fx", x100 / 100.0)
            }
            else -> ""
        }
    }

    fun applyMachineConfig() {
        if (!::prefs.isInitialized) return
        X68kCleanNative.nativeSetMachineConfig(
            prefs.cpuClockMhz,
            prefs.ramSizeMb,
            prefs.cpuCore,
            prefs.midiMode,
            prefs.adpcmLpf,
            prefs.adjustFrameRates,
            prefs.bgSpriteDefer
        )
        notifyListeners()
    }

    fun applyAudioConfig() {
        if (!::prefs.isInitialized) return
        X68kCleanNative.nativeSetAudioConfig(prefs.warmLpf, prefs.monoAudio)
        notifyListeners()
    }

    private fun ensureUdFontExtracted(context: Context): File? {
        val outFile = File(getSavesDir(context), "x68k_bizud_cgrom_v1.bin")
        val expectedSize = 0xC0000 + 0x3000 // 786432 + 12288 = 798720 bytes
        if (outFile.exists() && outFile.length() == expectedSize.toLong()) {
            return outFile
        }
        return try {
            context.assets.open("fonts/x68k_bizud_cgrom.zbin").use { raw ->
                val hdr = ByteArray(16)
                var read = 0
                while (read < 16) {
                    val n = raw.read(hdr, read, 16 - read)
                    if (n <= 0) return null
                    read += n
                }
                val magic = String(hdr, 0, 8, Charsets.US_ASCII)
                if (magic != "X68KUD01") {
                    Log.e("X68KCleanDiag", "UD font asset bad magic: '$magic'")
                    return null
                }
                val dataLen = (hdr[8].toInt() and 0xFF) or
                    ((hdr[9].toInt() and 0xFF) shl 8) or
                    ((hdr[10].toInt() and 0xFF) shl 16) or
                    ((hdr[11].toInt() and 0xFF) shl 24)
                val maskLen = (hdr[12].toInt() and 0xFF) or
                    ((hdr[13].toInt() and 0xFF) shl 8) or
                    ((hdr[14].toInt() and 0xFF) shl 16) or
                    ((hdr[15].toInt() and 0xFF) shl 24)
                if (dataLen != 0xC0000 || maskLen != 0x3000) {
                    Log.e("X68KCleanDiag", "UD font asset unexpected sizes: data=$dataLen mask=$maskLen")
                    return null
                }
                val tmp = File(outFile.parentFile, outFile.name + ".tmp")
                java.util.zip.InflaterInputStream(raw).use { zin ->
                    FileOutputStream(tmp).use { out ->
                        zin.copyTo(out)
                        out.flush()
                    }
                }
                if (tmp.length() != expectedSize.toLong()) {
                    Log.e("X68KCleanDiag", "UD font extracted size mismatch: ${tmp.length()} != $expectedSize")
                    tmp.delete()
                    return null
                }
                if (outFile.exists()) outFile.delete()
                if (!tmp.renameTo(outFile)) {
                    tmp.copyTo(outFile, overwrite = true)
                    tmp.delete()
                }
                Log.e("X68KCleanDiag", "UD font extracted OK: ${outFile.absolutePath} (${outFile.length()} bytes)")
                outFile
            }
        } catch (e: Exception) {
            Log.e("X68KCleanDiag", "UD font extract failed: ${e.message}")
            null
        }
    }

    fun applyUdFontConfig(context: Context) {
        if (!::prefs.isInitialized) return
        if (prefs.useUdFont) {
            val f = ensureUdFontExtracted(context)
            if (f != null) {
                X68kCleanNative.nativeSetUdFontConfig(true, f.absolutePath)
            } else {
                prefs.useUdFont = false
                X68kCleanNative.nativeSetUdFontConfig(false, "")
            }
        } else {
            X68kCleanNative.nativeSetUdFontConfig(false, "")
        }
        notifyListeners()
    }

    fun applyJoypadType() {
        if (!::prefs.isInitialized || !isCoreInitialized) return
        padDirDpad = 0
        padDirAxis = 0
        padBtnMask = 0
        gpUp = false
        gpDown = false
        gpLeft = false
        gpRight = false
        gpBtnA = false
        gpBtnB = false
        gpBtnX = false
        gpBtnY = false
        cyberX = 128
        cyberY = 128
        cyberThrottle = 128
        cyberKeyBtns = 0
        cyberAxisBtns = 0
        clearPadMouseState()

        val type = when (prefs.gamepadMode) {
            1 -> X68kCleanNative.JOYPAD_6BTN
            2 -> X68kCleanNative.JOYPAD_CYBERSTICK
            else -> X68kCleanNative.JOYPAD_2BTN
        }
        X68kCleanNative.nativeSetJoypadType(type)
        X68kCleanNative.nativeSetCyberStickState(128, 128, 128, 0)
        X68kCleanNative.nativeSetPadMask(0)
        X68kCleanNative.nativeClearKeys(X68kCleanNative.KEY_SRC_HARDWARE)
    }

    fun pushShaderParams() {
        if (!::prefs.isInitialized) return
        val effectiveScanline = if (prefs.scanlineEnabled) prefs.scanlineStrength else 0.0f
        X68kCleanNative.nativeSetShaderParams(
            prefs.filterId,
            prefs.aspectMode,
            effectiveScanline,
            prefs.vignetteStrength,
            prefs.aberrationPx,
            prefs.curvatureAmount,
            prefs.sharpness,
            prefs.maskStrength,
            prefs.smoothstepEnabled,
            prefs.scanlineNativeHeight
        )
    }

    fun getFddInfo(drive: Int): MediaInfo = fddDrives.getOrElse(drive) { MediaInfo() }
    fun getHddInfo(slot: Int): MediaInfo = hddDrives.getOrElse(slot) { MediaInfo() }

    fun mountFdd(drive: Int, path: String, readOnly: Boolean = false): Boolean {
        if (!isCoreInitialized || drive !in 0..1) return false
        val ok = X68kCleanNative.nativeMountFdd(drive, path, readOnly)
        if (ok) {
            fddDrives[drive] = MediaInfo(path = path, fileName = File(path).name)
            invalidateSnapshotSlotCache()
            notifyListeners()
        } else {
            appContext?.let { ctx ->
                val lang = getPrefs(ctx).uiLanguage
                mainHandler.post {
                    Toast.makeText(
                        ctx,
                        UiStrings.t(
                            lang,
                            "ディスクの読み込みに失敗しました（未対応形式または破損）",
                            "Failed to load disk image (unsupported or corrupted)",
                            "磁盘镜像读取失败（不支持的格式或文件已损坏）"
                        ),
                        Toast.LENGTH_LONG
                    ).show()
                }
            }
        }
        return ok
    }

    fun unmountFdd(drive: Int) {
        if (drive !in 0..1) return
        if (isCoreInitialized) {
            X68kCleanNative.nativeUnmountFdd(drive)
        }
        fddDrives[drive] = MediaInfo()
        invalidateSnapshotSlotCache()
        notifyListeners()
    }

    fun mountHdd(slot: Int, path: String): Boolean {
        if (!isCoreInitialized || slot !in 0..1) return false
        val ok = X68kCleanNative.nativeMountHdd(slot, path)
        if (ok) {
            hddDrives[slot] = MediaInfo(path = path, fileName = File(path).name)
            invalidateSnapshotSlotCache()
            notifyListeners()
        }
        return ok
    }

    fun unmountHdd(slot: Int) {
        if (slot !in 0..1) return
        if (isCoreInitialized) {
            X68kCleanNative.nativeUnmountHdd(slot)
        }
        hddDrives[slot] = MediaInfo()
        invalidateSnapshotSlotCache()
        notifyListeners()
    }

    // --- Per-ROM Savestates (<ROM>_slot1..6.pxs) & SAF Folder ---

    fun invalidateSnapshotSlotCache() {
        cachedSlotCacheKey = null
        cachedExistingSlots = emptySet()
    }

    private fun findActiveMediaBaseName(): String? {
        val candidates = listOf(hddDrives[0], fddDrives[0], hddDrives[1], fddDrives[1])
        for (m in candidates) {
            if (m.path != null && m.fileName.isNotBlank()) {
                val base = m.fileName.substringBeforeLast('.')
                return if (base.isNotBlank()) base else m.fileName
            }
        }
        return null
    }

    fun getActiveRomDisplayName(): String {
        val lang = if (::prefs.isInitialized) prefs.uiLanguage else UiStrings.LANG_JA
        return findActiveMediaBaseName() ?: UiStrings.t(lang, "(ROM未読込・標準)", "(None / Default)", "(未加载ROM / 默认)")
    }

    fun getActiveRomKey(): String {
        val base = findActiveMediaBaseName() ?: return "default"
        val sanitized = base
            .replace(Regex("[\\\\/:*?\"<>|\\u0000-\\u001F]"), "_")
            .trim()
            .trimEnd('.')
            .take(64)
        return if (sanitized.isNotEmpty()) sanitized else "default"
    }

    fun getSnapshotFileName(slot: Int, romKey: String = getActiveRomKey()): String {
        return "${romKey}_slot${slot}.pxs"
    }

    fun getPerRomSnapshotsDir(context: Context, romKey: String = getActiveRomKey()): File {
        val dir = File(getSnapshotsDir(context), romKey)
        if (!dir.exists()) dir.mkdirs()
        return dir
    }

    fun setStateSaveFolder(context: Context, treeUri: Uri): Boolean {
        return try {
            try {
                context.contentResolver.takePersistableUriPermission(
                    treeUri,
                    Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_WRITE_URI_PERMISSION
                )
            } catch (_: SecurityException) {
            }
            val docDir = DocumentFile.fromTreeUri(context, treeUri)
            if (docDir == null || !docDir.canWrite()) {
                return false
            }
            getPrefs(context).stateSaveTreeUri = treeUri.toString()
            persistPathHintsToExternal(context)
            invalidateSnapshotSlotCache()
            notifyListeners()
            true
        } catch (e: Exception) {
            e.printStackTrace()
            false
        }
    }

    fun clearStateSaveFolder(context: Context) {
        getPrefs(context).stateSaveTreeUri = null
        invalidateSnapshotSlotCache()
        notifyListeners()
    }

    fun hasCustomStateSaveFolder(context: Context): Boolean {
        return !getPrefs(context).stateSaveTreeUri.isNullOrEmpty()
    }

    fun getStateSaveLocationDisplay(context: Context): String {
        val uriStr = getPrefs(context).stateSaveTreeUri
        if (!uriStr.isNullOrEmpty()) {
            return describeTreeUri(context, Uri.parse(uriStr))
        }
        return getPerRomSnapshotsDir(context).absolutePath
    }

    fun saveSnapshotSlot(context: Context, slot: Int): Boolean {
        if (!isCoreInitialized) return false
        val romKey = getActiveRomKey()
        val fileName = getSnapshotFileName(slot, romKey)
        val localFile = File(getPerRomSnapshotsDir(context, romKey), fileName)
        val ok = X68kCleanNative.nativeSaveSnapshot(localFile.absolutePath)
        if (!ok) return false

        val treeUriStr = getPrefs(context).stateSaveTreeUri
        if (!treeUriStr.isNullOrEmpty()) {
            val safOk = try {
                val docDir = DocumentFile.fromTreeUri(context, Uri.parse(treeUriStr))
                if (docDir == null || !docDir.canWrite()) {
                    false
                } else {
                    val existing = docDir.listFiles().firstOrNull {
                        it.isFile && it.name.equals(fileName, ignoreCase = true)
                    }
                    var written = false
                    if (existing != null) {
                        try {
                            context.contentResolver.openOutputStream(existing.uri, "wt")?.use { out ->
                                FileInputStream(localFile).use { input -> input.copyTo(out) }
                                out.flush()
                                written = true
                            }
                        } catch (_: Exception) {
                            written = false
                        }
                        if (!written) existing.delete()
                    }
                    if (!written) {
                        val created = docDir.createFile("application/octet-stream", fileName)
                        if (created != null) {
                            context.contentResolver.openOutputStream(created.uri)?.use { out ->
                                FileInputStream(localFile).use { input -> input.copyTo(out) }
                                out.flush()
                                written = true
                            }
                        }
                    }
                    written
                }
            } catch (e: Exception) {
                e.printStackTrace()
                false
            }
            if (!safOk) {
                invalidateSnapshotSlotCache()
                notifyListeners()
                return false
            }
        }

        invalidateSnapshotSlotCache()
        notifyListeners()
        return true
    }

    fun loadSnapshotSlot(context: Context, slot: Int): Boolean {
        if (!isCoreInitialized) return false
        val romKey = getActiveRomKey()
        val fileName = getSnapshotFileName(slot, romKey)
        val localFile = File(getPerRomSnapshotsDir(context, romKey), fileName)

        val treeUriStr = getPrefs(context).stateSaveTreeUri
        if (!treeUriStr.isNullOrEmpty()) {
            try {
                val docDir = DocumentFile.fromTreeUri(context, Uri.parse(treeUriStr))
                val remote = docDir?.listFiles()?.firstOrNull {
                    it.isFile && it.name.equals(fileName, ignoreCase = true) && it.length() > 0L
                }
                if (remote != null) {
                    context.contentResolver.openInputStream(remote.uri)?.use { input ->
                        FileOutputStream(localFile).use { output ->
                            input.copyTo(output)
                        }
                    }
                }
            } catch (e: Exception) {
                e.printStackTrace()
            }
        }

        if (!localFile.exists() || localFile.length() <= 0L) return false
        val ok = X68kCleanNative.nativeLoadSnapshot(localFile.absolutePath)
        if (ok) {
            invalidateSnapshotSlotCache()
            notifyListeners()
        }
        return ok
    }

    fun hasSnapshotSlot(context: Context, slot: Int): Boolean {
        val romKey = getActiveRomKey()
        val treeUriStr = getPrefs(context).stateSaveTreeUri ?: ""
        val cacheKey = "$treeUriStr|$romKey"
        if (cachedSlotCacheKey != cacheKey) {
            val found = HashSet<Int>()
            val perRomDir = getPerRomSnapshotsDir(context, romKey)
            for (s in 1..6) {
                val f = File(perRomDir, getSnapshotFileName(s, romKey))
                if (f.exists() && f.length() > 0L) {
                    found.add(s)
                }
            }
            if (treeUriStr.isNotEmpty()) {
                try {
                    val docDir = DocumentFile.fromTreeUri(context, Uri.parse(treeUriStr))
                    val children = docDir?.listFiles()
                    if (children != null) {
                        for (s in 1..6) {
                            if (found.contains(s)) continue
                            val target = getSnapshotFileName(s, romKey)
                            if (children.any { it.isFile && it.name.equals(target, ignoreCase = true) && it.length() > 0L }) {
                                found.add(s)
                            }
                        }
                    }
                } catch (_: Exception) {
                }
            }
            cachedExistingSlots = found
            cachedSlotCacheKey = cacheKey
        }
        return cachedExistingSlots.contains(slot)
    }

    // --- Path Hints Persistence (x68kre_clean_paths.json) ---

    private fun persistPathHintsToExternal(context: Context) {
        val p = getPrefs(context)
        val json = try {
            JSONObject().apply {
                p.biosFolderTreeUri?.let { put("biosFolderTreeUri", it) }
                p.stateSaveTreeUri?.let { put("stateSaveTreeUri", it) }
                p.lastMediaFolderUri?.let { put("lastMediaFolderUri", it) }
                p.fdd1FolderUri?.let { put("fdd1FolderUri", it) }
            }.toString()
        } catch (_: Exception) {
            return
        }

        val trees = listOfNotNull(p.stateSaveTreeUri, p.biosFolderTreeUri).distinct()
        for (treeStr in trees) {
            try {
                val docDir = DocumentFile.fromTreeUri(context, Uri.parse(treeStr)) ?: continue
                if (!docDir.canWrite()) continue
                val existing = docDir.listFiles().firstOrNull {
                    it.isFile && it.name.equals(PATH_HINTS_FILE_NAME, ignoreCase = true)
                }
                val target = existing ?: docDir.createFile("application/json", PATH_HINTS_FILE_NAME) ?: continue
                context.contentResolver.openOutputStream(target.uri, "wt")?.use { out ->
                    out.write(json.toByteArray(Charsets.UTF_8))
                    out.flush()
                }
            } catch (_: Exception) {
            }
        }
    }

    private fun tryRestorePathHintsFromPersistedTrees(context: Context) {
        val p = getPrefs(context)
        val trees = listOfNotNull(p.stateSaveTreeUri, p.biosFolderTreeUri).distinct()
        for (treeStr in trees) {
            try {
                val docDir = DocumentFile.fromTreeUri(context, Uri.parse(treeStr)) ?: continue
                val file = docDir.listFiles().firstOrNull {
                    it.isFile && it.name.equals(PATH_HINTS_FILE_NAME, ignoreCase = true)
                } ?: continue
                val raw = context.contentResolver.openInputStream(file.uri)?.use {
                    it.bufferedReader(Charsets.UTF_8).readText()
                } ?: continue
                val obj = JSONObject(raw)
                if (p.biosFolderTreeUri.isNullOrEmpty()) {
                    obj.optString("biosFolderTreeUri").takeIf { it.isNotEmpty() }?.let { p.biosFolderTreeUri = it }
                }
                if (p.stateSaveTreeUri.isNullOrEmpty()) {
                    obj.optString("stateSaveTreeUri").takeIf { it.isNotEmpty() }?.let { p.stateSaveTreeUri = it }
                }
                if (p.lastMediaFolderUri.isNullOrEmpty()) {
                    obj.optString("lastMediaFolderUri").takeIf { it.isNotEmpty() }?.let { p.lastMediaFolderUri = it }
                }
                if (p.fdd1FolderUri.isNullOrEmpty()) {
                    obj.optString("fdd1FolderUri").takeIf { it.isNotEmpty() }?.let { p.fdd1FolderUri = it }
                }
            } catch (_: Exception) {
            }
        }
    }

    private fun toInitialDocumentUri(uri: Uri?): Uri? {
        val target = uri ?: return null
        return try {
            if (DocumentsContract.isTreeUri(target)) {
                val treeDocId = DocumentsContract.getTreeDocumentId(target)
                DocumentsContract.buildDocumentUri(target.authority, treeDocId)
            } else {
                target
            }
        } catch (_: Exception) {
            target
        }
    }

    private fun resolveParentFolderUri(uri: Uri?): Uri? {
        val target = uri ?: return null
        val ctx = appContext ?: return target
        return try {
            if (target.authority == "com.android.externalstorage.documents" && DocumentsContract.isDocumentUri(ctx, target)) {
                val docId = DocumentsContract.getDocumentId(target)
                val parentDocId = when {
                    docId.contains('/') -> docId.substringBeforeLast('/')
                    docId.contains(':') -> docId.substringBefore(':') + ":"
                    else -> docId
                }
                DocumentsContract.buildDocumentUri(target.authority, parentDocId)
            } else {
                target
            }
        } catch (_: Exception) {
            target
        }
    }

    fun recordPickedMediaUri(context: Context, uri: Uri, isFdd0: Boolean) {
        lastMediaSourceUri = uri
        if (isFdd0) {
            fdd1SourceUri = uri
        }
        try {
            context.contentResolver.takePersistableUriPermission(
                uri,
                Intent.FLAG_GRANT_READ_URI_PERMISSION
            )
        } catch (_: SecurityException) {
        }
        val parent = resolveParentFolderUri(uri)?.toString()
        if (!parent.isNullOrEmpty()) {
            val p = getPrefs(context)
            p.lastMediaFolderUri = parent
            if (isFdd0) {
                p.fdd1FolderUri = parent
            }
            persistPathHintsToExternal(context)
        }
    }

    fun getStateFolderInitialUri(context: Context? = appContext): Uri? {
        val p = context?.let { getPrefs(it) }
        val raw = resolveParentFolderUri(lastMediaSourceUri ?: fdd1SourceUri)
            ?: p?.stateSaveTreeUri?.let { Uri.parse(it) }
            ?: p?.lastMediaFolderUri?.let { Uri.parse(it) }
            ?: p?.fdd1FolderUri?.let { Uri.parse(it) }
        return toInitialDocumentUri(raw)
    }

    fun getBiosFolderInitialUri(context: Context? = appContext): Uri? {
        val p = context?.let { getPrefs(it) }
        val raw = p?.biosFolderTreeUri?.let { Uri.parse(it) }
            ?: p?.lastMediaFolderUri?.let { Uri.parse(it) }
            ?: resolveParentFolderUri(lastMediaSourceUri ?: fdd1SourceUri)
        return toInitialDocumentUri(raw)
    }

    fun getLastRomFolderInitialUri(context: Context? = appContext): Uri? {
        val p = context?.let { getPrefs(it) }
        val raw = resolveParentFolderUri(lastMediaSourceUri ?: fdd1SourceUri)
            ?: p?.lastMediaFolderUri?.let { Uri.parse(it) }
            ?: p?.fdd1FolderUri?.let { Uri.parse(it) }
            ?: p?.stateSaveTreeUri?.let { Uri.parse(it) }
            ?: p?.biosFolderTreeUri?.let { Uri.parse(it) }
        return toInitialDocumentUri(raw)
    }

    fun getFdd1InitialFolderUri(context: Context? = appContext): Uri? {
        val p = context?.let { getPrefs(it) }
        val raw = resolveParentFolderUri(fdd1SourceUri)
            ?: p?.fdd1FolderUri?.let { Uri.parse(it) }
            ?: p?.lastMediaFolderUri?.let { Uri.parse(it) }
        return toInitialDocumentUri(raw)
    }

    fun getBiosFolderDisplay(context: Context): String {
        val uriStr = getPrefs(context).biosFolderTreeUri
        if (!uriStr.isNullOrEmpty()) {
            return describeTreeUri(context, Uri.parse(uriStr))
        }
        return getRomDir(context).absolutePath
    }

    // --- ROM Folder Import ---

    private fun classifyRomDestination(romRoot: File, fileName: String, parentFolderName: String?): File? {
        val lower = fileName.lowercase()
        return when {
            lower == "cgrom.tmp" -> {
                val x68Dir = File(romRoot, "x68000")
                val datFile = File(x68Dir, "cgrom.dat")
                if (!datFile.exists() || datFile.length() == 0L) datFile else File(x68Dir, lower)
            }
            lower in setOf("scsiexrom.dat", "scsiexrom.bin") -> {
                File(File(romRoot, "x68k_cz6bs1"), "scsiexrom.bin")
            }
            lower in setOf("iplrom.dat", "iplrom30.dat", "iplromco.dat", "iplromxv.dat", "cgrom.dat",
                "scsiinrom.dat", "rh-ix0897cezz.ic12", "rh-ix0898cezz.ic11") -> {
                File(File(romRoot, "x68000"), lower)
            }
            else -> null
        }
    }

    private fun copyDocTreeRoms(
        context: Context,
        dir: DocumentFile,
        romRoot: File,
        parentFolderName: String?,
        depth: Int
    ): Int {
        if (depth > 2) return 0
        var copied = 0
        for (doc in dir.listFiles()) {
            val name = doc.name ?: continue
            if (doc.isDirectory) {
                copied += copyDocTreeRoms(context, doc, romRoot, name, depth + 1)
                continue
            }
            if (!doc.isFile) continue
            val outFile = classifyRomDestination(romRoot, name, parentFolderName) ?: continue
            outFile.parentFile?.mkdirs()
            try {
                context.contentResolver.openInputStream(doc.uri)?.use { input ->
                    FileOutputStream(outFile).use { output ->
                        input.copyTo(output)
                        copied++
                    }
                }
            } catch (e: Exception) {
                e.printStackTrace()
            }
        }
        return copied
    }

    fun importRomFolderAsync(context: Context, treeUri: Uri, onDone: ((Int) -> Unit)? = null) {
        val appCtx = context.applicationContext
        Thread({
            val copied = importRomFolder(appCtx, treeUri, silent = false)
            mainHandler.post { onDone?.invoke(copied) }
        }, "PX68kRomImport").start()
    }

    fun importRomFolder(context: Context, treeUri: Uri, silent: Boolean = false): Int {
        if (!silent) {
            try {
                context.contentResolver.takePersistableUriPermission(
                    treeUri,
                    Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_WRITE_URI_PERMISSION
                )
            } catch (_: SecurityException) {
                try {
                    context.contentResolver.takePersistableUriPermission(
                        treeUri,
                        Intent.FLAG_GRANT_READ_URI_PERMISSION
                    )
                } catch (_: SecurityException) {
                }
            }
            getPrefs(context).biosFolderTreeUri = treeUri.toString()
            persistPathHintsToExternal(context)
        }
        val docDir = DocumentFile.fromTreeUri(context, treeUri) ?: return 0
        val destRoot = getRomDir(context)
        File(destRoot, "x68000").mkdirs()
        val copied = copyDocTreeRoms(context, docDir, destRoot, docDir.name, 0)

        val lang = getPrefs(context).uiLanguage
        if (copied > 0) {
            X68kCleanNative.nativeSetRomDir(destRoot.absolutePath)
            if (!silent && isCoreInitialized) {
                X68kCleanNative.nativeReloadRomsAndReset()
            }
            if (!silent) {
                mainHandler.post {
                    Toast.makeText(
                        context,
                        UiStrings.t(
                            lang,
                            "${copied}個のROMファイルを読み込み再起動しました",
                            "Loaded $copied ROM file(s) and rebooted",
                            "已加载 $copied 个 ROM 文件并重启"
                        ),
                        Toast.LENGTH_SHORT
                    ).show()
                }
            }
            notifyListeners()
        } else if (!silent) {
            mainHandler.post {
                Toast.makeText(
                    context,
                    UiStrings.t(
                        lang,
                        "対象のROM (iplrom.dat / cgrom.dat等) が見つかりませんでした",
                        "No matching X68000 ROM files (iplrom.dat / cgrom.dat) found",
                        "未找到对应的 ROM 文件 (iplrom.dat / cgrom.dat 等)"
                    ),
                    Toast.LENGTH_LONG
                ).show()
            }
        }
        return copied
    }

    // --- USERDISK Creation (Formatted 2HD .xdf) ---

    /**
     * Build a Human68k-compatible formatted 2HD XDF disk image (1,261,568 bytes):
     * 77 cylinders x 2 heads x 8 sectors/track x 1024 bytes/sector, FAT12 with 0xFE media byte.
     */
    fun buildFormatted2hdXdfBytes(): ByteArray {
        val numTracks = 154
        val sectorsPerTrack = 8
        val sectorSize = 1024
        val totalSize = numTracks * sectorsPerTrack * sectorSize
        val data = ByteArray(totalSize)

        data[0] = 0x60
        data[1] = 0x1C
        val oem = "X68K2HD ".toByteArray(Charsets.US_ASCII)
        System.arraycopy(oem, 0, data, 3, oem.size)
        data[11] = 0x00
        data[12] = 0x04
        data[13] = 0x01
        data[14] = 0x01
        data[15] = 0x00
        data[16] = 0x02
        data[17] = 0xC0.toByte()
        data[18] = 0x00
        data[19] = 0xD0.toByte()
        data[20] = 0x04
        data[21] = 0xFE.toByte()
        data[22] = 0x02
        data[23] = 0x00
        data[24] = 0x08
        data[25] = 0x00
        data[26] = 0x02
        data[27] = 0x00
        data[0x1E] = 0x60
        data[0x1F] = 0xFE.toByte()

        for (fatSec in intArrayOf(1, 3)) {
            val off = fatSec * sectorSize
            data[off + 0] = 0xFE.toByte()
            data[off + 1] = 0xFF.toByte()
            data[off + 2] = 0xFF.toByte()
        }

        return data
    }

    fun findNextAvailableUserDiskName(docDir: DocumentFile): Pair<String, String> {
        val existing = HashSet<String>()
        for (child in docDir.listFiles()) {
            child.name?.lowercase()?.let { existing.add(it) }
        }
        var n = 1
        while (true) {
            val fileName = "USERDISK$n.xdf"
            val diskTitle = "USERDISK$n"
            if (!existing.contains(fileName.lowercase()) && !existing.contains(diskTitle.lowercase())) {
                return fileName to diskTitle
            }
            n++
        }
    }

    fun createFormatted2hdUserDiskInTree(
        context: Context,
        treeUri: Uri,
        fileName: String
    ): DocumentFile? {
        val docDir = DocumentFile.fromTreeUri(context, treeUri) ?: return null
        if (docDir.listFiles().any { it.name.equals(fileName, ignoreCase = true) }) {
            return null
        }
        return try {
            val created = docDir.createFile("application/octet-stream", fileName) ?: return null
            val bytes = buildFormatted2hdXdfBytes()
            context.contentResolver.openOutputStream(created.uri)?.use { out ->
                out.write(bytes)
                out.flush()
            } ?: return null
            created
        } catch (e: Exception) {
            e.printStackTrace()
            null
        }
    }

    fun describeTreeUri(context: Context, treeUri: Uri): String {
        return try {
            val lang = getPrefs(context).uiLanguage
            val docId = DocumentsContract.getTreeDocumentId(treeUri)
            if (docId.startsWith("primary:")) {
                UiStrings.t(lang, "内部ストレージ/", "Internal Storage/", "内部存储/") + docId.removePrefix("primary:")
            } else {
                docId
            }
        } catch (_: Exception) {
            DocumentFile.fromTreeUri(context, treeUri)?.name ?: treeUri.toString()
        }
    }

    fun handleUserDiskFolderPicked(context: Context, treeUri: Uri) {
        val lang = getPrefs(context).uiLanguage
        val docDir = DocumentFile.fromTreeUri(context, treeUri)
        if (docDir == null || !docDir.canWrite()) {
            Toast.makeText(
                context,
                UiStrings.t(lang, "このフォルダには書き込み権限がありません", "No write permission for this folder", "没有该文件夹的写入权限"),
                Toast.LENGTH_SHORT
            ).show()
            return
        }
        val (fileName, diskTitle) = findNextAvailableUserDiskName(docDir)
        val folderDesc = describeTreeUri(context, treeUri)

        AlertDialog.Builder(context)
            .setTitle(UiStrings.t(lang, "USERDISK作成の確認", "Create USERDISK", "确认创建 USERDISK"))
            .setMessage(
                UiStrings.t(
                    lang,
                    "このフォルダに${diskTitle}を作成します。よろしいですか？\n\n保存先: $folderDesc\nファイル名: $fileName\n形式: 2HD XDF フォーマット済 (1.2MB)",
                    "Create ${diskTitle} in this folder?\n\nDestination: $folderDesc\nFile name: $fileName\nFormat: Formatted 2HD XDF (1.2MB)",
                    "确定要在此文件夹创建 ${diskTitle} 吗？\n\n保存位置: $folderDesc\n文件名: $fileName\n格式: 已格式化 2HD XDF (1.2MB)"
                )
            )
            .setPositiveButton("Yes") { _, _ ->
                val created = createFormatted2hdUserDiskInTree(context, treeUri, fileName)
                if (created != null) {
                    Toast.makeText(
                        context,
                        UiStrings.t(lang, "$fileName を作成しました", "Created $fileName", "已创建 $fileName"),
                        Toast.LENGTH_SHORT
                    ).show()
                } else {
                    Toast.makeText(
                        context,
                        UiStrings.t(
                            lang,
                            "作成に失敗しました（同名ファイルが存在するか書込不可です）",
                            "Failed to create disk image (exists or read-only)",
                            "创建失败（同名文件已存在或无法写入）"
                        ),
                        Toast.LENGTH_LONG
                    ).show()
                }
            }
            .setNegativeButton("No", null)
            .show()
    }

    // --- Asynchronous Media Import & Mount (ANR Prevention) ---

    fun importAndMountMediaAsync(context: Context, uri: Uri, pickType: Int, pickSlot: Int) {
        val appCtx = context.applicationContext
        recordPickedMediaUri(appCtx, uri, pickType == 0 && pickSlot == 0)
        val lang = getPrefs(appCtx).uiLanguage
        Thread({
            val file = importFileToDisks(appCtx, uri, isHdd = (pickType == 1))
            if (file != null) {
                val isScsiHeader = if (pickType == 1 && file.length() >= 8L) {
                    try {
                        val hdr = ByteArray(8)
                        FileInputStream(file).use { it.read(hdr) }
                        String(hdr, Charsets.US_ASCII) == "X68SCSI1"
                    } catch (_: Exception) {
                        false
                    }
                } else false
                val hasScsiRom = File(File(getRomDir(appCtx), "x68k_cz6bs1"), "scsiexrom.bin").exists()

                val ok = when (pickType) {
                    0 -> isCoreInitialized && pickSlot in 0..1 &&
                        X68kCleanNative.nativeMountFdd(pickSlot, file.absolutePath, false)
                    1 -> isCoreInitialized && pickSlot in 0..1 &&
                        X68kCleanNative.nativeMountHdd(pickSlot, file.absolutePath)
                    else -> false
                }
                mainHandler.post {
                    if (pickType == 1 && isScsiHeader && !hasScsiRom) {
                        Toast.makeText(
                            appCtx,
                            UiStrings.t(
                                lang,
                                "SCSI形式(X68SCSI1)のイメージです。BIOSフォルダに scsiexrom.dat を入れると起動できます",
                                "SCSI (X68SCSI1) image detected. Place scsiexrom.dat in your BIOS folder to boot.",
                                "检测到 SCSI 格式 (X68SCSI1) 镜像。请在 BIOS 文件夹中放入 scsiexrom.dat 后启动。"
                            ),
                            Toast.LENGTH_LONG
                        ).show()
                    }
                    if (ok) {
                        if (pickType == 0) {
                            fddDrives[pickSlot] = MediaInfo(path = file.absolutePath, fileName = file.name)
                        } else if (pickType == 1) {
                            hddDrives[pickSlot] = MediaInfo(path = file.absolutePath, fileName = file.name)
                        }
                        invalidateSnapshotSlotCache()
                        notifyListeners()
                    } else {
                        Toast.makeText(
                            appCtx,
                            UiStrings.t(
                                lang,
                                "ディスクの読み込みに失敗しました（未対応形式または破損）",
                                "Failed to load disk image (unsupported or corrupted)",
                                "磁盘镜像读取失败（不支持的格式或文件已损坏）"
                            ),
                            Toast.LENGTH_LONG
                        ).show()
                    }
                }
            } else {
                mainHandler.post {
                    Toast.makeText(
                        appCtx,
                        UiStrings.t(lang, "ファイルの読み込みに失敗しました", "Failed to load media file", "文件读取失败"),
                        Toast.LENGTH_LONG
                    ).show()
                }
            }
        }, "PX68kMediaImport").start()
    }

    fun importFileToDisks(context: Context, uri: Uri, isHdd: Boolean = false): File? {
        val name = queryFileName(context, uri) ?: "disk_${System.currentTimeMillis()}.${if (isHdd) "hdf" else "xdf"}"
        val outFile = File(getDisksDir(context), name)
        return try {
            context.contentResolver.openInputStream(uri)?.use { input ->
                FileOutputStream(outFile).use { output ->
                    input.copyTo(output)
                }
            }
            if (name.lowercase().endsWith(".zip")) {
                extractFirstDiskFromZip(outFile, getDisksDir(context), isHdd) ?: outFile
            } else {
                outFile
            }
        } catch (e: Exception) {
            e.printStackTrace()
            null
        }
    }

    private fun extractFirstDiskFromZip(zipFile: File, destDir: File, isHdd: Boolean): File? {
        val exts = if (isHdd) {
            setOf("hdf", "hds")
        } else {
            setOf("dim", "xdf", "d88", "88d", "dup", "hdm", "2hd", "img")
        }
        return try {
            ZipInputStream(FileInputStream(zipFile)).use { zis ->
                var entry = zis.nextEntry
                while (entry != null) {
                    if (!entry.isDirectory) {
                        val entryName = File(entry.name).name
                        val ext = entryName.substringAfterLast('.', "").lowercase()
                        if (ext in exts) {
                            val extracted = File(destDir, entryName)
                            FileOutputStream(extracted).use { out ->
                                zis.copyTo(out)
                            }
                            return extracted
                        }
                    }
                    entry = zis.nextEntry
                }
            }
            null
        } catch (e: Exception) {
            e.printStackTrace()
            null
        }
    }

    private fun queryFileName(context: Context, uri: Uri): String? {
        context.contentResolver.query(uri, null, null, null, null)?.use { cursor ->
            val idx = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME)
            if (idx >= 0 && cursor.moveToFirst()) {
                return cursor.getString(idx)
            }
        }
        return uri.lastPathSegment?.substringAfterLast('/')
    }

    fun addListener(listener: StateListener) {
        listeners.addIfAbsent(listener)
    }

    fun removeListener(listener: StateListener) {
        listeners.remove(listener)
    }

    fun notifyListeners() {
        for (l in listeners) {
            l.onEmulatorStateChanged()
        }
    }

    // Physical Gamepad + USB/Bluetooth Keyboard handling shared across MainActivity & KeyboardActivity
    fun handleKeyEvent(event: KeyEvent): Boolean {
        if (!isCoreInitialized) return false
        val pressed = (event.action == KeyEvent.ACTION_DOWN)
        if (event.action != KeyEvent.ACTION_DOWN && event.action != KeyEvent.ACTION_UP) {
            return false
        }
        if (event.repeatCount > 0 && pressed) {
            return isGamepadOrMappedKey(event.keyCode)
        }

        when (event.keyCode) {
            KeyEvent.KEYCODE_DPAD_UP,
            KeyEvent.KEYCODE_DPAD_DOWN,
            KeyEvent.KEYCODE_DPAD_LEFT,
            KeyEvent.KEYCODE_DPAD_RIGHT,
            KeyEvent.KEYCODE_BUTTON_A,
            KeyEvent.KEYCODE_BUTTON_B,
            KeyEvent.KEYCODE_BUTTON_X,
            KeyEvent.KEYCODE_BUTTON_Y,
            KeyEvent.KEYCODE_BUTTON_L1,
            KeyEvent.KEYCODE_BUTTON_R1,
            KeyEvent.KEYCODE_BUTTON_L2,
            KeyEvent.KEYCODE_BUTTON_R2,
            KeyEvent.KEYCODE_BUTTON_THUMBL,
            KeyEvent.KEYCODE_BUTTON_THUMBR,
            KeyEvent.KEYCODE_BUTTON_START,
            KeyEvent.KEYCODE_BUTTON_SELECT -> {
                return handleGamepadKey(event.keyCode, pressed)
            }
        }

        val mapped = X68kKeyMatrix.mapAndroidKeyCode(event.keyCode)
        if (mapped != null) {
            if (mapped.isToggle) {
                if (pressed) {
                    X68kCleanNative.nativeToggleLockKey(mapped.scancode)
                    notifyListeners()
                }
            } else {
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, mapped.scancode, pressed)
            }
            return true
        }
        return false
    }

    private fun isGamepadOrMappedKey(keyCode: Int): Boolean {
        return when (keyCode) {
            KeyEvent.KEYCODE_DPAD_UP,
            KeyEvent.KEYCODE_DPAD_DOWN,
            KeyEvent.KEYCODE_DPAD_LEFT,
            KeyEvent.KEYCODE_DPAD_RIGHT,
            KeyEvent.KEYCODE_BUTTON_A,
            KeyEvent.KEYCODE_BUTTON_B,
            KeyEvent.KEYCODE_BUTTON_X,
            KeyEvent.KEYCODE_BUTTON_Y,
            KeyEvent.KEYCODE_BUTTON_L1,
            KeyEvent.KEYCODE_BUTTON_R1,
            KeyEvent.KEYCODE_BUTTON_L2,
            KeyEvent.KEYCODE_BUTTON_R2,
            KeyEvent.KEYCODE_BUTTON_THUMBL,
            KeyEvent.KEYCODE_BUTTON_THUMBR,
            KeyEvent.KEYCODE_BUTTON_START,
            KeyEvent.KEYCODE_BUTTON_SELECT -> true
            else -> X68kKeyMatrix.mapAndroidKeyCode(keyCode) != null
        }
    }

    private fun axisToCyberByte(v: Float): Int {
        val dz = 0.06f
        if (kotlin.math.abs(v) <= dz) return 128
        val norm = if (v > 0f) (v - dz) / (1f - dz) else (v + dz) / (1f - dz)
        return (128f + norm.coerceIn(-1f, 1f) * 127f).toInt().coerceIn(0, 255)
    }

    private fun pushCyberStickToNative() {
        X68kCleanNative.nativeSetCyberStickState(
            cyberX,
            cyberY,
            cyberThrottle,
            cyberKeyBtns or cyberAxisBtns
        )
    }

    fun handleMotionEvent(event: MotionEvent): Boolean {
        if (!isCoreInitialized) return false
        if ((event.source and InputDevice.SOURCE_JOYSTICK) != InputDevice.SOURCE_JOYSTICK &&
            (event.source and InputDevice.SOURCE_GAMEPAD) != InputDevice.SOURCE_GAMEPAD
        ) {
            return false
        }
        if (event.action != MotionEvent.ACTION_MOVE) return false

        val mode = if (::prefs.isInitialized) prefs.gamepadMode else 0
        val z = event.getAxisValue(MotionEvent.AXIS_Z)
        val rz = event.getAxisValue(MotionEvent.AXIS_RZ)
        val rx = event.getAxisValue(MotionEvent.AXIS_RX)
        val ry = event.getAxisValue(MotionEvent.AXIS_RY)
        val rightX = if (abs(z) >= abs(rx)) z else rx
        val rightY = if (abs(rz) >= abs(ry)) rz else ry
        val leftX = event.getAxisValue(MotionEvent.AXIS_X)
        val leftY = event.getAxisValue(MotionEvent.AXIS_Y)
        val hatX = event.getAxisValue(MotionEvent.AXIS_HAT_X)
        val hatY = event.getAxisValue(MotionEvent.AXIS_HAT_Y)
        val rTrig = maxOf(
            event.getAxisValue(MotionEvent.AXIS_RTRIGGER),
            event.getAxisValue(MotionEvent.AXIS_GAS),
            event.getAxisValue(MotionEvent.AXIS_THROTTLE)
        )
        val lTrig = maxOf(
            event.getAxisValue(MotionEvent.AXIS_LTRIGGER),
            event.getAxisValue(MotionEvent.AXIS_BRAKE)
        )

        if (mode == 2) {
            // Sharp CZ-8NJ2 Cyber Stick mapping:
            //   Default: R-Stick (X/Y) -> Flight Stick (Ch1 X / Ch0 Y), L-Stick Y -> Throttle (Ch2 Z)
            //   Swapped: L-Stick (X/Y) -> Flight Stick (Ch1 X / Ch0 Y), R-Stick Y -> Throttle (Ch2 Z)
            //   L2 / R2 triggers -> Throttle Button C / D
            mouseStickX = 0f
            mouseStickY = 0f
            updateMouseStickTicker()

            val swapSticks = ::prefs.isInitialized && prefs.cyberStickSwapSticks
            if (swapSticks) {
                cyberX = axisToCyberByte(leftX)
                cyberY = axisToCyberByte(leftY)
                cyberThrottle = axisToCyberByte(rightY)
            } else {
                cyberX = axisToCyberByte(rightX)
                cyberY = axisToCyberByte(rightY)
                cyberThrottle = axisToCyberByte(leftY)
            }

            var ab = 0
            if (lTrig > 0.35f) ab = ab or (1 shl 2)  // L2 -> C
            if (rTrig > 0.35f) ab = ab or (1 shl 3)  // R2 -> D
            if (hatY < -0.45f) ab = ab or (1 shl 6)  // Hat Up -> E1
            if (hatY > 0.45f)  ab = ab or (1 shl 7)  // Hat Down -> E2
            cyberAxisBtns = ab
            pushCyberStickToNative()
            return true
        }

        if (mode == 6) {
            // Dedicated Pad Mouse mode:
            //   Either Analog Stick (whichever is deflected more) or D-Pad/Hat moves cursor
            val rMag = abs(rightX) + abs(rightY)
            val lMag = abs(leftX) + abs(leftY)
            if (rMag >= lMag) {
                mouseStickX = rightX
                mouseStickY = rightY
            } else {
                mouseStickX = leftX
                mouseStickY = leftY
            }
            mouseDpadLeft = hatX < -0.45f
            mouseDpadRight = hatX > 0.45f
            mouseDpadUp = hatY < -0.45f
            mouseDpadDown = hatY > 0.45f
            mouseSlowAxis = rTrig > 0.35f
            mouseFastAxis = lTrig > 0.35f
            updateMouseStickTicker()
            return true
        }

        // Standard / Keyboard modes: Left Stick + Hat drive digital input, Right Stick nudges X68000 mouse
        mouseStickX = rightX
        mouseStickY = rightY
        updateMouseStickTicker()

        val ax = if (abs(hatX) > 0.4f) hatX else leftX
        val ay = if (abs(hatY) > 0.4f) hatY else leftY

        val up = ay < -0.45f
        val down = ay > 0.45f
        val left = ax < -0.45f
        val right = ax > 0.45f

        var dir = 0
        if (up) dir = dir or (1 shl X68kCleanNative.RPAD_UP)
        if (down) dir = dir or (1 shl X68kCleanNative.RPAD_DOWN)
        if (left) dir = dir or (1 shl X68kCleanNative.RPAD_LEFT)
        if (right) dir = dir or (1 shl X68kCleanNative.RPAD_RIGHT)

        padDirAxis = dir
        syncPadOrMappedKeys(up, down, left, right)
        return true
    }

    private fun setPadBit(bit: Int, pressed: Boolean, isDpad: Boolean) {
        val flag = 1 shl bit
        if (isDpad) {
            padDirDpad = if (pressed) (padDirDpad or flag) else (padDirDpad and flag.inv())
        } else {
            padBtnMask = if (pressed) (padBtnMask or flag) else (padBtnMask and flag.inv())
        }
    }

    private fun setCyberBtnBit(bit: Int, pressed: Boolean) {
        val flag = 1 shl bit
        cyberKeyBtns = if (pressed) (cyberKeyBtns or flag) else (cyberKeyBtns and flag.inv())
    }

    private fun handleGamepadKey(keyCode: Int, pressed: Boolean): Boolean {
        val mode = if (::prefs.isInitialized) prefs.gamepadMode else 0
        if (mode == 2) {
            // Sharp CZ-8NJ2 Cyber Stick button mapping:
            //   L1 / R1 -> Stick Trigger A / B
            //   L2 / R2 -> Throttle Button C / D
            //   ○(A) / ×(B) / △(X) / □(Y) -> Base Buttons A' / B' / C / D
            //   START / SELECT -> Cyber Stick START / SELECT
            //   D-Pad Up/L3 -> E1, D-Pad Down/R3 -> E2
            when (keyCode) {
                KeyEvent.KEYCODE_BUTTON_L1 -> setCyberBtnBit(0, pressed)
                KeyEvent.KEYCODE_BUTTON_R1 -> setCyberBtnBit(1, pressed)
                KeyEvent.KEYCODE_BUTTON_L2 -> setCyberBtnBit(2, pressed)
                KeyEvent.KEYCODE_BUTTON_R2 -> setCyberBtnBit(3, pressed)
                KeyEvent.KEYCODE_BUTTON_A -> setCyberBtnBit(4, pressed)
                KeyEvent.KEYCODE_BUTTON_B -> setCyberBtnBit(5, pressed)
                KeyEvent.KEYCODE_BUTTON_X -> setCyberBtnBit(2, pressed)
                KeyEvent.KEYCODE_BUTTON_Y -> setCyberBtnBit(3, pressed)
                KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_BUTTON_THUMBL -> setCyberBtnBit(6, pressed)
                KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_BUTTON_THUMBR -> setCyberBtnBit(7, pressed)
                KeyEvent.KEYCODE_BUTTON_START -> setCyberBtnBit(8, pressed)
                KeyEvent.KEYCODE_BUTTON_SELECT -> setCyberBtnBit(9, pressed)
                KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_DPAD_RIGHT -> return true
                else -> return false
            }
            pushCyberStickToNative()
            return true
        }

        if (mode == 6) {
            // Dedicated Pad Mouse button mapping:
            //   D-Pad             -> Cursor Move
            //   A / R1 / R3       -> Left Mouse Click
            //   B / L1 / L3       -> Right Mouse Click
            //   X / R2            -> Slow precision cursor
            //   Y / L2            -> Fast cursor
            //   START / SELECT    -> RETURN / ESC
            fun setBit(cur: Int, bit: Int, on: Boolean): Int {
                val f = 1 shl bit
                return if (on) (cur or f) else (cur and f.inv())
            }
            when (keyCode) {
                KeyEvent.KEYCODE_DPAD_UP -> {
                    mouseDpadUp = pressed
                    updateMouseStickTicker()
                    return true
                }
                KeyEvent.KEYCODE_DPAD_DOWN -> {
                    mouseDpadDown = pressed
                    updateMouseStickTicker()
                    return true
                }
                KeyEvent.KEYCODE_DPAD_LEFT -> {
                    mouseDpadLeft = pressed
                    updateMouseStickTicker()
                    return true
                }
                KeyEvent.KEYCODE_DPAD_RIGHT -> {
                    mouseDpadRight = pressed
                    updateMouseStickTicker()
                    return true
                }
                KeyEvent.KEYCODE_BUTTON_A -> padMouseLeftMask = setBit(padMouseLeftMask, 0, pressed)
                KeyEvent.KEYCODE_BUTTON_R1 -> padMouseLeftMask = setBit(padMouseLeftMask, 1, pressed)
                KeyEvent.KEYCODE_BUTTON_THUMBR -> padMouseLeftMask = setBit(padMouseLeftMask, 2, pressed)
                KeyEvent.KEYCODE_BUTTON_B -> padMouseRightMask = setBit(padMouseRightMask, 0, pressed)
                KeyEvent.KEYCODE_BUTTON_L1 -> padMouseRightMask = setBit(padMouseRightMask, 1, pressed)
                KeyEvent.KEYCODE_BUTTON_THUMBL -> padMouseRightMask = setBit(padMouseRightMask, 2, pressed)
                KeyEvent.KEYCODE_BUTTON_X -> {
                    mouseSlowMask = setBit(mouseSlowMask, 0, pressed)
                    return true
                }
                KeyEvent.KEYCODE_BUTTON_R2 -> {
                    mouseSlowMask = setBit(mouseSlowMask, 1, pressed)
                    return true
                }
                KeyEvent.KEYCODE_BUTTON_Y -> {
                    mouseFastMask = setBit(mouseFastMask, 0, pressed)
                    return true
                }
                KeyEvent.KEYCODE_BUTTON_L2 -> {
                    mouseFastMask = setBit(mouseFastMask, 1, pressed)
                    return true
                }
                KeyEvent.KEYCODE_BUTTON_START -> {
                    X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x1D, pressed) // RETURN
                    return true
                }
                KeyEvent.KEYCODE_BUTTON_SELECT -> {
                    X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x01, pressed) // ESC
                    return true
                }
                else -> return false
            }
            syncMouseButtonsToNative()
            return true
        }

        val isSixButton = (mode == 1)

        when (keyCode) {
            KeyEvent.KEYCODE_DPAD_UP -> {
                setPadBit(X68kCleanNative.RPAD_UP, pressed, true)
                gpUp = pressed
            }
            KeyEvent.KEYCODE_DPAD_DOWN -> {
                setPadBit(X68kCleanNative.RPAD_DOWN, pressed, true)
                gpDown = pressed
            }
            KeyEvent.KEYCODE_DPAD_LEFT -> {
                setPadBit(X68kCleanNative.RPAD_LEFT, pressed, true)
                gpLeft = pressed
            }
            KeyEvent.KEYCODE_DPAD_RIGHT -> {
                setPadBit(X68kCleanNative.RPAD_RIGHT, pressed, true)
                gpRight = pressed
            }
            KeyEvent.KEYCODE_BUTTON_A -> {
                setPadBit(X68kCleanNative.RPAD_A, pressed, false)
                gpBtnA = pressed
            }
            KeyEvent.KEYCODE_BUTTON_B -> {
                setPadBit(X68kCleanNative.RPAD_B, pressed, false)
                gpBtnB = pressed
            }
            KeyEvent.KEYCODE_BUTTON_X -> {
                setPadBit(X68kCleanNative.RPAD_X, pressed, false)
                gpBtnX = pressed
            }
            KeyEvent.KEYCODE_BUTTON_Y -> {
                setPadBit(X68kCleanNative.RPAD_Y, pressed, false)
                gpBtnY = pressed
            }
            KeyEvent.KEYCODE_BUTTON_L1 -> {
                if (isSixButton) {
                    setPadBit(X68kCleanNative.RPAD_L, pressed, false)
                } else {
                    if (pressed) toggleFastForward()
                    return true
                }
            }
            KeyEvent.KEYCODE_BUTTON_R1 -> {
                if (isSixButton) {
                    setPadBit(X68kCleanNative.RPAD_R, pressed, false)
                } else {
                    X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x70, pressed) // SHIFT
                    return true
                }
            }
            KeyEvent.KEYCODE_BUTTON_START -> {
                if (mode <= 2) {
                    setPadBit(X68kCleanNative.RPAD_START, pressed, false)
                    if (mode == 0) {
                        X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x1D, pressed) // RETURN
                    }
                } else {
                    X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x1D, pressed) // RETURN
                    return true
                }
            }
            KeyEvent.KEYCODE_BUTTON_SELECT -> {
                if (mode <= 2) {
                    setPadBit(X68kCleanNative.RPAD_SELECT, pressed, false)
                    if (mode == 0) {
                        X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x01, pressed) // ESC
                    }
                } else {
                    X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x01, pressed) // ESC
                    return true
                }
            }
            KeyEvent.KEYCODE_BUTTON_L2,
            KeyEvent.KEYCODE_BUTTON_R2 -> return true
            KeyEvent.KEYCODE_BUTTON_THUMBR -> {
                val f = 1 shl 2
                padMouseLeftMask = if (pressed) (padMouseLeftMask or f) else (padMouseLeftMask and f.inv())
                syncMouseButtonsToNative()
                return true
            }
            KeyEvent.KEYCODE_BUTTON_THUMBL -> {
                val f = 1 shl 2
                padMouseRightMask = if (pressed) (padMouseRightMask or f) else (padMouseRightMask and f.inv())
                syncMouseButtonsToNative()
                return true
            }
            else -> return false
        }

        if (mode <= 2) {
            X68kCleanNative.nativeSetPadMask(padDirDpad or padDirAxis or padBtnMask)
        } else {
            syncMappedKeysFromState()
        }
        return true
    }

    private fun syncPadOrMappedKeys(axisUp: Boolean, axisDown: Boolean, axisLeft: Boolean, axisRight: Boolean) {
        val mode = if (::prefs.isInitialized) prefs.gamepadMode else 0
        if (mode <= 2) {
            X68kCleanNative.nativeSetPadMask(padDirDpad or padDirAxis or padBtnMask)
        } else {
            syncMappedKeysFromState(axisUp, axisDown, axisLeft, axisRight)
        }
    }

    private fun syncMappedKeysFromState(
        axisUp: Boolean = (padDirAxis and (1 shl X68kCleanNative.RPAD_UP)) != 0,
        axisDown: Boolean = (padDirAxis and (1 shl X68kCleanNative.RPAD_DOWN)) != 0,
        axisLeft: Boolean = (padDirAxis and (1 shl X68kCleanNative.RPAD_LEFT)) != 0,
        axisRight: Boolean = (padDirAxis and (1 shl X68kCleanNative.RPAD_RIGHT)) != 0
    ) {
        val mode = if (::prefs.isInitialized) prefs.gamepadMode else 0
        val u = gpUp || axisUp
        val d = gpDown || axisDown
        val l = gpLeft || axisLeft
        val r = gpRight || axisRight

        when (mode) {
            3 -> {
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x44, u) // KP_8
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x4C, d) // KP_2
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x47, l) // KP_4
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x49, r) // KP_6
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x2A, gpBtnA) // Z
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x2B, gpBtnB) // X
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x35, gpBtnX) // SPACE
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x1D, gpBtnY) // RETURN
            }
            4 -> {
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x3C, u) // Up
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x3E, d) // Down
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x3B, l) // Left
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x3D, r) // Right
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x35, gpBtnA) // SPACE
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x1D, gpBtnB) // RETURN
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x01, gpBtnX) // ESC
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x70, gpBtnY) // SHIFT
            }
            else -> {
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x44, u) // KP_8
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x4C, d) // KP_2
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x47, l) // KP_4
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x49, r) // KP_6
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x35, gpBtnA) // SPACE
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x1D, gpBtnB) // RETURN
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x2A, gpBtnX) // Z
                X68kCleanNative.nativeSetKey(X68kCleanNative.KEY_SRC_HARDWARE, 0x2B, gpBtnY) // X
            }
        }
    }
}
