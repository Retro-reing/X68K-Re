// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
package com.x68kre.clean

import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.media.AudioManager
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.Gravity
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.widget.Button
import android.widget.FrameLayout
import android.widget.ImageButton
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.TextView
import android.widget.Toast
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AppCompatActivity

class MainActivity : AppCompatActivity(), EmulatorController.StateListener {

    private lateinit var prefs: AppPrefs
    private lateinit var glView: X68kCleanGLView
    private lateinit var rootLayout: LinearLayout
    private lateinit var screenContainer: FrameLayout
    private lateinit var bottomPane: LinearLayout
    private lateinit var romNoticeOverlay: TextView

    // Single-screen fallback UI
    private var singleKeyboardView: X68kKeyboardView? = null
    private var singleTouchpadView: X68kTouchpadView? = null
    private var singleControlDeck: ControlDeckView? = null
    private val singleTabButtons = ArrayList<Button>()
    private lateinit var hudBar: LinearLayout
    private lateinit var speedHudBadge: TextView
    private lateinit var toggleBottomBtn: ImageButton
    private lateinit var driveLampView: DriveLampView

    private var launchedDualDisplayId: Int? = null
    private val uiHandler = Handler(Looper.getMainLooper())

    private val romFolderPicker = registerForActivityResult(ActivityResultContracts.OpenDocumentTree()) { uri ->
        if (uri != null) {
            EmulatorController.importRomFolderAsync(this, uri) {
                singleControlDeck?.refreshState()
                refreshRomNotice()
            }
        }
    }

    private val mediaPicker = registerForActivityResult(EmulatorController.OpenDocumentWithInitialUri()) { uri ->
        if (uri != null) {
            EmulatorController.importAndMountMediaAsync(
                this,
                uri,
                EmulatorController.pendingPickType,
                EmulatorController.pendingPickSlot
            )
        }
    }

    private val userDiskFolderPicker = registerForActivityResult(ActivityResultContracts.OpenDocumentTree()) { uri ->
        if (uri != null) {
            EmulatorController.handleUserDiskFolderPicked(this, uri)
        }
    }

    private val stateSaveFolderPicker = registerForActivityResult(ActivityResultContracts.OpenDocumentTree()) { uri ->
        if (uri != null) {
            val ok = EmulatorController.setStateSaveFolder(this, uri)
            val lang = prefs.uiLanguage
            Toast.makeText(
                this,
                if (ok) UiStrings.t(lang, "ステート保存先フォルダを設定しました", "State save folder updated", "已设置即时存档文件夹")
                else UiStrings.t(lang, "このフォルダへの書込権限を取得できませんでした", "Failed to get write permission for folder", "无法获取该文件夹的写入权限"),
                Toast.LENGTH_SHORT
            ).show()
            singleControlDeck?.refreshState()
        }
    }

    private val statusPoller = object : Runnable {
        override fun run() {
            if (EmulatorController.isCoreInitialized) {
                val st = X68kCleanNative.nativeGetStatusFlags()
                val caps = (st and X68kCleanNative.STATUS_CAPS_LED) != 0
                val kana = (st and X68kCleanNative.STATUS_KANA_LED) != 0
                singleKeyboardView?.updateLockLeds(caps, kana)
                driveLampView.updateFromStatusFlags(st)
                val speedLabel = EmulatorController.getActualSpeedLabel()
                if (speedLabel.isNotEmpty()) {
                    speedHudBadge.text = speedLabel
                    speedHudBadge.setTextColor(
                        Color.parseColor(if (EmulatorController.isSkipMax) "#FCA5A5" else "#FCD34D")
                    )
                    speedHudBadge.visibility = View.VISIBLE
                } else {
                    speedHudBadge.visibility = View.GONE
                }
            }
            uiHandler.postDelayed(this, 100L)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        volumeControlStream = AudioManager.STREAM_MUSIC
        prefs = EmulatorController.getPrefs(this)
        EmulatorController.ensureInit(this)

        buildLayout()
        enableImmersiveMode()
        refreshRomNotice()

        DualDisplayManager.registerListener(this) {
            uiHandler.post { updateDisplayTopology() }
        }
        updateDisplayTopology()
    }

    private fun dp(v: Int): Int = (v * resources.displayMetrics.density).toInt()

    private fun buildLayout() {
        rootLayout = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(Color.BLACK)
        }

        screenContainer = FrameLayout(this)
        glView = X68kCleanGLView(this)
        screenContainer.addView(
            glView,
            FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT)
        )

        romNoticeOverlay = TextView(this).apply {
            textSize = 14f
            setTextColor(Color.parseColor("#E2E8F0"))
            gravity = Gravity.CENTER
            setPadding(dp(20), dp(16), dp(20), dp(16))
            background = GradientDrawable().apply {
                setColor(Color.argb(210, 15, 23, 42))
                cornerRadius = dp(12).toFloat()
                setStroke(1, Color.parseColor("#3B82F6"))
            }
            visibility = View.GONE
        }
        screenContainer.addView(
            romNoticeOverlay,
            FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.WRAP_CONTENT,
                FrameLayout.LayoutParams.WRAP_CONTENT,
                Gravity.CENTER
            ).apply {
                marginStart = dp(24)
                marginEnd = dp(24)
            }
        )

        // Compact floating HUD overlay (top-right): speed badge + FDD0/1 + HDD lamps + keyboard icon button
        hudBar = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setPadding(dp(6), dp(4), dp(6), dp(4))
            background = GradientDrawable().apply {
                setColor(Color.argb(175, 16, 20, 28))
                cornerRadius = dp(8).toFloat()
            }
        }
        speedHudBadge = TextView(this).apply {
            text = ""
            textSize = 11f
            setTypeface(Typeface.DEFAULT_BOLD)
            setTextColor(Color.parseColor("#FCD34D"))
            visibility = View.GONE
            setPadding(dp(2), 0, dp(6), 0)
        }
        driveLampView = DriveLampView(this)
        toggleBottomBtn = ImageButton(this).apply {
            setImageResource(R.drawable.ic_keyboard)
            scaleType = ImageView.ScaleType.CENTER_INSIDE
            contentDescription = "Keyboard"
            setPadding(dp(6), dp(4), dp(6), dp(4))
            background = GradientDrawable().apply {
                setColor(Color.parseColor("#2563EB"))
                cornerRadius = dp(6).toFloat()
            }
            setOnClickListener {
                val secId = DualDisplayManager.getSecondaryDisplayId(this@MainActivity)
                if (secId != null && prefs.dualScreenEnabled) {
                    DualDisplayManager.launchKeyboardOnDisplay(this@MainActivity, secId)
                } else {
                    prefs.singleScreenShowKeyboard = !prefs.singleScreenShowKeyboard
                    updateDisplayTopology()
                }
            }
        }
        hudBar.addView(speedHudBadge)
        hudBar.addView(driveLampView, LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT).apply {
            marginEnd = dp(8)
        })
        hudBar.addView(toggleBottomBtn, LinearLayout.LayoutParams(dp(34), dp(28)))

        val hudLp = FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.WRAP_CONTENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.TOP or Gravity.END
        ).apply {
            topMargin = dp(6)
            marginEnd = dp(8)
        }
        screenContainer.addView(hudBar, hudLp)

        // Bottom pane (only shown on single-screen devices or when dual-screen is off)
        bottomPane = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(Color.parseColor("#14171D"))
            visibility = View.GONE
        }

        rootLayout.addView(
            screenContainer,
            LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f)
        )
        rootLayout.addView(
            bottomPane,
            LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f)
        )

        setContentView(rootLayout)
    }

    private fun refreshRomNotice() {
        val lang = prefs.uiLanguage
        romNoticeOverlay.text = UiStrings.t(
            lang,
            "X68000 BIOS ROM が未設定です\n\n" +
                "下画面の「DISK・設定」タブ → 「BIOS / ROMフォルダを選択」から\n" +
                "iplrom.dat（または iplromxv.dat / iplrom30.dat）と cgrom.dat が入った\n" +
                "フォルダを選択すると自動的に起動します。",
            "X68000 BIOS ROMs are not configured.\n\n" +
                "Go to \"DISK / Settings\" -> \"Select BIOS / ROM Folder\" and choose a folder\n" +
                "containing iplrom.dat (or iplromxv.dat / iplrom30.dat) and cgrom.dat\n" +
                "to boot automatically.",
            "尚未设置 X68000 BIOS ROM\n\n" +
                "请在下屏的“磁盘 / 设置”选项卡 → “选择 BIOS / ROM 文件夹”中\n" +
                "选择包含 iplrom.dat（或 iplromxv.dat / iplrom30.dat）与 cgrom.dat\n" +
                "的文件夹，系统将自动启动。"
        )
        val ready = EmulatorController.hasRequiredRoms()
        romNoticeOverlay.visibility = if (ready) View.GONE else View.VISIBLE
    }

    private fun ensureSingleBottomContent() {
        if (singleKeyboardView != null) return

        val tabStrip = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            setBackgroundColor(Color.parseColor("#0F1218"))
            setPadding(dp(6), dp(3), dp(6), dp(3))
        }

        val kbView = X68kKeyboardView(this).apply {
            hapticEnabled = prefs.hapticFeedback
            stickyModifiersEnabled = prefs.stickyModifiers
        }
        val tpView = X68kTouchpadView(this)
        val deck = ControlDeckView(this).apply {
            callbacks = object : ControlDeckView.HostCallbacks {
                override fun onPickRomFolder() = romFolderPicker.launch(EmulatorController.getBiosFolderInitialUri(this@MainActivity))
                override fun onPickFddFile(drive: Int) {
                    EmulatorController.pendingPickType = 0
                    EmulatorController.pendingPickSlot = drive
                    mediaPicker.launch(EmulatorController.OpenDocRequest(arrayOf("*/*"), EmulatorController.getLastRomFolderInitialUri(this@MainActivity)))
                }
                override fun onPickHddFile(slot: Int) {
                    EmulatorController.pendingPickType = 1
                    EmulatorController.pendingPickSlot = slot
                    mediaPicker.launch(EmulatorController.OpenDocRequest(arrayOf("*/*"), EmulatorController.getLastRomFolderInitialUri(this@MainActivity)))
                }
                override fun onCreateUserDisk() {
                    userDiskFolderPicker.launch(EmulatorController.getFdd1InitialFolderUri(this@MainActivity))
                }
                override fun onPickStateSaveFolder() {
                    stateSaveFolderPicker.launch(EmulatorController.getStateFolderInitialUri(this@MainActivity))
                }
                override fun onSwapDisplays() {
                    prefs.swapDisplays = !prefs.swapDisplays
                    DualDisplayManager.relaunchForSwap(this@MainActivity, prefs.swapDisplays)
                }
            }
        }
        singleKeyboardView = kbView
        singleTouchpadView = tpView
        singleControlDeck = deck

        fun selectTab(tab: Int) {
            prefs.bottomTab = tab
            when (tab) {
                0 -> {
                    kbView.visibility = View.VISIBLE
                    tpView.visibility = View.GONE
                    deck.visibility = View.GONE
                    EmulatorController.setTouchpadMouseActive(false)
                }
                1 -> {
                    kbView.visibility = View.GONE
                    tpView.visibility = View.VISIBLE
                    deck.visibility = View.GONE
                    EmulatorController.setTouchpadMouseActive(true)
                }
                else -> {
                    kbView.visibility = View.GONE
                    tpView.visibility = View.GONE
                    deck.visibility = View.VISIBLE
                    EmulatorController.setTouchpadMouseActive(false)
                    deck.refreshState()
                }
            }
        }

        singleTabButtons.clear()
        val lang = prefs.uiLanguage
        val tabs = listOf(
            0 to UiStrings.t(lang, "キーボード", "Keyboard", "键盘"),
            1 to UiStrings.t(lang, "タッチパッド", "Touchpad", "触控板"),
            2 to UiStrings.t(lang, "DISK・設定", "DISK / Settings", "磁盘 / 设置")
        )
        for ((idx, label) in tabs) {
            val b = Button(this).apply {
                text = label
                textSize = 11f
                isAllCaps = false
                setTextColor(Color.WHITE)
                setBackgroundColor(Color.parseColor("#1E293B"))
                minHeight = dp(30)
                minimumHeight = dp(30)
                setPadding(dp(8), dp(2), dp(8), dp(2))
                setOnClickListener { selectTab(idx) }
            }
            singleTabButtons.add(b)
            tabStrip.addView(b, LinearLayout.LayoutParams(0, dp(30), 1f).apply { marginEnd = dp(4) })
        }

        bottomPane.addView(tabStrip, LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(36)))
        val contentFrame = FrameLayout(this)
        contentFrame.addView(kbView, FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT))
        contentFrame.addView(tpView, FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT))
        contentFrame.addView(deck, FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT))
        bottomPane.addView(contentFrame, LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f))

        selectTab(prefs.bottomTab)
    }

    private fun updateDisplayTopology() {
        val secId = DualDisplayManager.getSecondaryDisplayId(this)
        if (secId != null && prefs.dualScreenEnabled) {
            bottomPane.visibility = View.GONE
            (screenContainer.layoutParams as LinearLayout.LayoutParams).weight = 1f
            screenContainer.requestLayout()

            if (DualDisplayManager.isSwappingDisplays) {
                launchedDualDisplayId = secId
            } else if (launchedDualDisplayId != secId || DualDisplayManager.keyboardAutoHiddenByMain) {
                launchedDualDisplayId = secId
                DualDisplayManager.launchKeyboardOnDisplay(this, secId)
            }
        } else {
            launchedDualDisplayId = null
            if (prefs.singleScreenShowKeyboard) {
                ensureSingleBottomContent()
                bottomPane.visibility = View.VISIBLE
                (screenContainer.layoutParams as LinearLayout.LayoutParams).weight = 1.15f
                (bottomPane.layoutParams as LinearLayout.LayoutParams).weight = 1.0f
            } else {
                bottomPane.visibility = View.GONE
                (screenContainer.layoutParams as LinearLayout.LayoutParams).weight = 1f
            }
            rootLayout.requestLayout()
        }
    }

    override fun onEmulatorStateChanged() {
        uiHandler.post {
            val lang = prefs.uiLanguage
            if (singleTabButtons.size >= 3) {
                singleTabButtons[0].text = UiStrings.t(lang, "キーボード", "Keyboard", "键盘")
                singleTabButtons[1].text = UiStrings.t(lang, "タッチパッド", "Touchpad", "触控板")
                singleTabButtons[2].text = UiStrings.t(lang, "DISK・設定", "DISK / Settings", "磁盘 / 设置")
            }
            singleTouchpadView?.invalidate()
            singleControlDeck?.refreshState()
            refreshRomNotice()
        }
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) {
            enableImmersiveMode()
            EmulatorController.ensureAudioRunning(this)
        }
    }

    override fun onStart() {
        super.onStart()
        EmulatorController.addListener(this)
        EmulatorController.onMainActivityStarted(this)
        glView.onResume()
        uiHandler.post(statusPoller)
        updateDisplayTopology()
        singleControlDeck?.refreshState()
        refreshRomNotice()
    }

    override fun onResume() {
        super.onResume()
        enableImmersiveMode()
        EmulatorController.ensureAudioRunning(this)
    }

    override fun onStop() {
        uiHandler.removeCallbacks(statusPoller)
        glView.onPause()
        EmulatorController.removeListener(this)
        if (!isChangingConfigurations && !DualDisplayManager.isSwappingDisplays) {
            EmulatorController.onMainActivityStopped()
            DualDisplayManager.moveKeyboardToBackgroundIfVisible()
        }
        super.onStop()
    }

    override fun onDestroy() {
        DualDisplayManager.unregisterListener()
        super.onDestroy()
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (EmulatorController.handleKeyEvent(event)) return true
        return super.dispatchKeyEvent(event)
    }

    override fun dispatchGenericMotionEvent(ev: MotionEvent): Boolean {
        if (EmulatorController.handleMotionEvent(ev)) return true
        return super.dispatchGenericMotionEvent(ev)
    }

    private fun enableImmersiveMode() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            window.setDecorFitsSystemWindows(false)
            window.insetsController?.let { ctrl ->
                ctrl.hide(WindowInsets.Type.statusBars() or WindowInsets.Type.navigationBars())
                ctrl.systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            }
        } else {
            @Suppress("DEPRECATION")
            window.decorView.systemUiVisibility = (
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY or
                View.SYSTEM_UI_FLAG_FULLSCREEN or
                View.SYSTEM_UI_FLAG_HIDE_NAVIGATION or
                View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN or
                View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION or
                View.SYSTEM_UI_FLAG_LAYOUT_STABLE
            )
        }
    }
}
