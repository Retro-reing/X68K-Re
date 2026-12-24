// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
package com.x68kre.clean

import android.app.AlertDialog
import android.content.Context
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.util.AttributeSet
import android.view.Gravity
import android.view.View
import android.widget.Button
import android.widget.CheckBox
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.SeekBar
import android.widget.TextView
import android.widget.Toast
import kotlin.math.roundToInt

class ControlDeckView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : ScrollView(context, attrs) {

    interface HostCallbacks {
        fun onPickRomFolder()
        fun onPickFddFile(drive: Int)
        fun onPickHddFile(slot: Int)
        fun onCreateUserDisk()
        fun onPickStateSaveFolder()
        fun onSwapDisplays()
    }

    var callbacks: HostCallbacks? = null

    private val prefs = EmulatorController.getPrefs(context)
    private val container = LinearLayout(context).apply {
        orientation = LinearLayout.VERTICAL
        setPadding(dp(12), dp(8), dp(12), dp(16))
    }

    private val filterButtons = ArrayList<Button>()
    private val aspectButtons = ArrayList<Button>()
    private val clockButtons = ArrayList<Button>()
    private val ramButtons = ArrayList<Button>()
    private val gamepadButtons = ArrayList<Button>()
    private val languageButtons = ArrayList<Button>()
    private val saveButtons = ArrayList<Button>()
    private val loadButtons = ArrayList<Button>()
    private val slotLampViews = HashMap<Int, View>()

    private lateinit var stateSaveInfoText: TextView
    private lateinit var stateFolderResetBtn: Button
    private lateinit var biosLoadedBadgeText: TextView
    private lateinit var romStatusText: TextView
    private lateinit var cyberHintText: TextView
    private lateinit var fdd1StatusText: TextView
    private lateinit var fdd2StatusText: TextView
    private lateinit var hdd1StatusText: TextView
    private lateinit var hdd2StatusText: TextView
    private lateinit var pauseBtn: Button
    private lateinit var ffBtn: Button
    private lateinit var skipBtn: Button
    private lateinit var monoBtn: Button
    private lateinit var warmLpfBtn: Button
    private lateinit var udFontBtn: Button

    // Collapsible filter detail controls
    private lateinit var detailToggleBtn: Button
    private lateinit var detailPanel: LinearLayout
    private var detailExpanded = false
    private var builtLang = -1

    private lateinit var seekScanline: SeekBar
    private lateinit var seekMask: SeekBar
    private lateinit var seekSharpness: SeekBar
    private lateinit var seekCurvature: SeekBar
    private lateinit var seekVignette: SeekBar
    private lateinit var seekAberration: SeekBar
    private lateinit var smoothCb: CheckBox
    private lateinit var scan256Cb: CheckBox
    private var isSyncingUi = false

    init {
        setBackgroundColor(Color.parseColor("#11141B"))
        addView(container, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT))
        buildUi()
        refreshState()
    }

    private fun dp(v: Int): Int = (v * resources.displayMetrics.density).toInt()

    private fun t(ja: String, enText: String, zhText: String): String =
        UiStrings.t(prefs.uiLanguage, ja, enText, zhText)

    private fun makeCard(title: String): LinearLayout {
        val card = LinearLayout(context).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(10), dp(8), dp(10), dp(10))
            background = GradientDrawable().apply {
                setColor(Color.parseColor("#1A1F29"))
                cornerRadius = dp(8).toFloat()
                setStroke(1, Color.parseColor("#2E3748"))
            }
        }
        val lp = LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT,
            LinearLayout.LayoutParams.WRAP_CONTENT
        ).apply { bottomMargin = dp(8) }
        container.addView(card, lp)

        val hdr = TextView(context).apply {
            text = title
            textSize = 13f
            setTypeface(Typeface.DEFAULT_BOLD)
            setTextColor(Color.parseColor("#93C5FD"))
            setPadding(0, 0, 0, dp(6))
        }
        card.addView(hdr)
        return card
    }

    private fun makeCardWithWarning(title: String, warning: String): LinearLayout {
        val card = LinearLayout(context).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(10), dp(8), dp(10), dp(10))
            background = GradientDrawable().apply {
                setColor(Color.parseColor("#1A1F29"))
                cornerRadius = dp(8).toFloat()
                setStroke(1, Color.parseColor("#2E3748"))
            }
        }
        val lp = LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT,
            LinearLayout.LayoutParams.WRAP_CONTENT
        ).apply { bottomMargin = dp(8) }
        container.addView(card, lp)

        val hdrRow = LinearLayout(context).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setPadding(0, 0, 0, dp(6))
        }
        val hdr = TextView(context).apply {
            text = title
            textSize = 13f
            setTypeface(Typeface.DEFAULT_BOLD)
            setTextColor(Color.parseColor("#93C5FD"))
        }
        val warn = TextView(context).apply {
            text = warning
            textSize = 11f
            setTypeface(Typeface.DEFAULT_BOLD)
            setTextColor(Color.parseColor("#F87171"))
            setPadding(dp(8), 0, 0, 0)
        }
        hdrRow.addView(hdr)
        hdrRow.addView(warn)
        card.addView(hdrRow)
        return card
    }

    private fun makeRow(parent: LinearLayout): LinearLayout {
        val row = LinearLayout(context).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }
        val lp = LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT,
            LinearLayout.LayoutParams.WRAP_CONTENT
        ).apply { bottomMargin = dp(6) }
        parent.addView(row, lp)
        return row
    }

    private fun makeChipButton(label: String, onClick: () -> Unit): Button {
        return Button(context).apply {
            text = label
            textSize = 11f
            isAllCaps = false
            setTextColor(Color.WHITE)
            setPadding(dp(8), dp(4), dp(8), dp(4))
            minHeight = dp(34)
            minimumHeight = dp(34)
            setOnClickListener { onClick() }
        }
    }

    private fun styleChip(btn: Button, selected: Boolean, accentHex: String = "#2563EB") {
        btn.background = GradientDrawable().apply {
            setColor(Color.parseColor(if (selected) accentHex else "#262D3B"))
            cornerRadius = dp(6).toFloat()
            setStroke(1, Color.parseColor(if (selected) "#60A5FA" else "#3B465B"))
        }
    }

    private fun styleRole(
        btn: Button,
        role: ButtonTheme.Role,
        active: Boolean,
        customBg: String? = null,
        customStroke: String? = null
    ) {
        ButtonTheme.apply(btn, role, active, resources.displayMetrics.density, customBg, customStroke)
    }

    private fun styleSlotLamp(lamp: View, hasData: Boolean) {
        lamp.background = GradientDrawable().apply {
            shape = GradientDrawable.OVAL
            setColor(Color.parseColor(if (hasData) "#22C55E" else "#334155"))
            setStroke(dp(1), Color.parseColor(if (hasData) "#BBF7D0" else "#1E293B"))
        }
    }

    private fun addSlider(
        parent: LinearLayout,
        label: String,
        maxSteps: Int,
        initialStep: Int,
        formatValue: (Int) -> String,
        onChanged: (Int) -> Unit
    ): SeekBar {
        val row = makeRow(parent)
        val lbl = TextView(context).apply {
            text = "$label: ${formatValue(initialStep)}"
            textSize = 11f
            setTextColor(Color.parseColor("#E2E8F0"))
            width = dp(165)
        }
        val seek = SeekBar(context).apply {
            max = maxSteps
            progress = initialStep.coerceIn(0, maxSteps)
            setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                override fun onProgressChanged(sb: SeekBar?, p: Int, fromUser: Boolean) {
                    lbl.text = "$label: ${formatValue(p)}"
                    if (fromUser) onChanged(p)
                }
                override fun onStartTrackingTouch(sb: SeekBar?) {}
                override fun onStopTrackingTouch(sb: SeekBar?) {}
            })
        }
        row.addView(lbl)
        row.addView(seek, LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f))
        return seek
    }

    private fun confirmSave(slot: Int) {
        AlertDialog.Builder(context)
            .setMessage(t("Save${slot}にセーブしますか？", "Save state to Save${slot}?", "确定要保存到 Save${slot} 吗？"))
            .setPositiveButton("Yes") { _, _ ->
                val ok = EmulatorController.saveSnapshotSlot(context, slot)
                Toast.makeText(
                    context,
                    if (ok) t("Save${slot}にステート保存しました", "Saved state to Save${slot}", "已保存到 Save${slot}")
                    else t("Save${slot}の保存に失敗しました（ROM未起動等）", "Failed to save state to Save${slot}", "保存 Save${slot} 失败（ROM未启动等）"),
                    Toast.LENGTH_SHORT
                ).show()
                refreshState()
            }
            .setNegativeButton("No", null)
            .show()
    }

    private fun confirmLoad(slot: Int) {
        AlertDialog.Builder(context)
            .setMessage(t("Save${slot}をロードしますか？", "Load state from Save${slot}?", "确定要读取 Save${slot} 吗？"))
            .setPositiveButton("Yes") { _, _ ->
                val msg = if (!EmulatorController.hasSnapshotSlot(context, slot)) {
                    t("Save${slot}にセーブデータがありません", "No saved data in Save${slot}", "Save${slot} 没有存档数据")
                } else if (EmulatorController.loadSnapshotSlot(context, slot)) {
                    t("Save${slot}をロードしました", "Loaded state from Save${slot}", "已读取 Save${slot}")
                } else {
                    t("Save${slot}のロードに失敗しました", "Failed to load state from Save${slot}", "读取 Save${slot} 失败")
                }
                Toast.makeText(context, msg, Toast.LENGTH_SHORT).show()
                refreshState()
            }
            .setNegativeButton("No", null)
            .show()
    }

    private fun confirmHardwareReboot(onConfirm: () -> Unit, onCancel: () -> Unit = {}) {
        AlertDialog.Builder(context)
            .setTitle(t("再起動の確認", "Reboot Confirmation", "重启确认"))
            .setMessage(
                t(
                    "本体設定を変更すると強制的に再起動します。よろしいですか？",
                    "Changing hardware settings will force a reboot. Continue?",
                    "更改主机设置将强制重启，是否继续？"
                )
            )
            .setPositiveButton("Yes") { _, _ ->
                onConfirm()
                EmulatorController.applyMachineConfig()
                refreshState()
            }
            .setNegativeButton("No") { _, _ ->
                onCancel()
            }
            .setOnCancelListener {
                onCancel()
            }
            .show()
    }

    private fun showLicensesDialog() {
        val text = try {
            context.assets.open("licenses/THIRD_PARTY_LICENSES.txt").bufferedReader().use { it.readText() }
        } catch (e: Exception) {
            t(
                "ライセンス文書の読み込みに失敗しました: ${e.message}",
                "Failed to load license notices: ${e.message}",
                "读取许可证文件失败: ${e.message}"
            )
        }

        val scroll = ScrollView(context)
        val tv = TextView(context).apply {
            this.text = text
            textSize = 11f
            typeface = Typeface.MONOSPACE
            setTextColor(Color.parseColor("#E2E8F0"))
            setBackgroundColor(Color.parseColor("#0F1218"))
            setPadding(dp(12), dp(10), dp(12), dp(10))
            setTextIsSelectable(true)
        }
        scroll.addView(tv)

        AlertDialog.Builder(context)
            .setTitle(t("ライセンス（LICENSE）/クレジット（CREDIT）", "Licenses / Credits", "许可证 (LICENSE) / 致谢 (CREDIT)"))
            .setView(scroll)
            .setPositiveButton("OK", null)
            .show()
    }

    private fun syncSlidersFromPrefs() {
        isSyncingUi = true
        seekScanline.progress = if (prefs.scanlineEnabled) {
            (prefs.scanlineStrength * 100f).roundToInt().coerceIn(0, 100)
        } else {
            0
        }
        seekMask.progress = (prefs.maskStrength * 100f).roundToInt().coerceIn(0, 100)
        seekSharpness.progress = (prefs.sharpness * 100f).roundToInt().coerceIn(0, 100)
        seekCurvature.progress = (prefs.curvatureAmount * 100f).roundToInt().coerceIn(0, 30)
        seekVignette.progress = (prefs.vignetteStrength * 100f).roundToInt().coerceIn(0, 100)
        seekAberration.progress = (prefs.aberrationPx * 10f).roundToInt().coerceIn(0, 40)
        smoothCb.isChecked = prefs.smoothstepEnabled
        scan256Cb.isChecked = prefs.scanlineEnabled
        isSyncingUi = false
    }

    private fun rebuildForLanguage() {
        val savedScrollY = scrollY
        container.removeAllViews()
        filterButtons.clear()
        aspectButtons.clear()
        clockButtons.clear()
        ramButtons.clear()
        gamepadButtons.clear()
        languageButtons.clear()
        saveButtons.clear()
        loadButtons.clear()
        slotLampViews.clear()
        buildUi()
        if (detailExpanded) {
            detailPanel.visibility = View.VISIBLE
            detailToggleBtn.text = t("画像の詳細設定 ▲", "Display Details ▲", "画面详细设置 ▲")
        }
        refreshState()
        post { scrollTo(0, savedScrollY) }
    }

    private fun buildUi() {
        val lang = prefs.uiLanguage
        builtLang = lang

        // 1. Quick Actions & Per-ROM Snapshot Slots 1..6
        val actCard = makeCard(t("クイック操作 / ステートセーブ", "Quick Actions / State Save", "快捷操作 / 即时存档"))
        val actRow1 = makeRow(actCard)
        pauseBtn = makeChipButton(t("一時停止", "Pause", "暂停")) {
            EmulatorController.togglePause()
            refreshState()
        }
        ffBtn = makeChipButton("FF") {
            EmulatorController.toggleFf2xBgm()
            refreshState()
        }
        skipBtn = makeChipButton("SKIP") {
            EmulatorController.toggleSkipMax()
            refreshState()
        }
        val resetBtn = makeChipButton(t("↻ リセット", "↻ Reset", "↻ 重置")) { EmulatorController.reset() }
        val swapBtn = makeChipButton(t("上下画面入替", "Swap Screens", "上下屏互换")) { callbacks?.onSwapDisplays() }
        val actionWeights = listOf(
            Triple(pauseBtn, 1.0f, ButtonTheme.Role.ACTION_WARN),
            Triple(ffBtn, 0.72f, ButtonTheme.Role.ACTION_WARN),
            Triple(skipBtn, 0.82f, ButtonTheme.Role.ACTION_WARN),
            Triple(resetBtn, 1.05f, ButtonTheme.Role.REBOOT),
            Triple(swapBtn, 1.15f, ButtonTheme.Role.ACTION)
        )
        for ((idx, triple) in actionWeights.withIndex()) {
            val (b, w, role) = triple
            b.textSize = 10.2f
            b.maxLines = 1
            b.setPadding(dp(2), dp(2), dp(2), dp(2))
            styleRole(b, role, false)
            actRow1.addView(
                b,
                LinearLayout.LayoutParams(0, dp(36), w).apply {
                    if (idx != actionWeights.lastIndex) marginEnd = dp(4)
                }
            )
        }

        val speedHint = TextView(context).apply {
            text = t(
                "FF: BGM等速 2倍速 / SKIP: 無音 最速スキップ",
                "FF: 2x Speed (1x BGM) / SKIP: Silent Max Speed",
                "FF: 2倍速 (BGM原速) / SKIP: 静音最高速跳过"
            )
            textSize = 10f
            setTextColor(Color.parseColor("#94A3B8"))
            setPadding(0, 0, 0, dp(4))
        }
        actCard.addView(speedHint)

        // Live Audio Quick Toggles: Real X68000 Mono Speaker + Analog Warm Low-Pass Filter
        val audioRow = makeRow(actCard)
        monoBtn = makeChipButton(t("モノラル (実機SP)", "Mono (X68K SP)", "单声道 (实机扬声器)")) {
            prefs.monoAudio = !prefs.monoAudio
            EmulatorController.applyAudioConfig()
            refreshState()
        }.apply {
            textSize = 10.5f
            maxLines = 1
        }
        warmLpfBtn = makeChipButton(t("サウンド・ウォーム", "Warm Sound", "暖色调音效")) {
            prefs.warmLpf = !prefs.warmLpf
            EmulatorController.applyAudioConfig()
            refreshState()
        }.apply {
            textSize = 10.5f
            maxLines = 1
        }
        styleRole(monoBtn, ButtonTheme.Role.EXCLUSIVE, prefs.monoAudio)
        styleRole(warmLpfBtn, ButtonTheme.Role.EXCLUSIVE, prefs.warmLpf)
        audioRow.addView(monoBtn, LinearLayout.LayoutParams(0, dp(34), 1f).apply { marginEnd = dp(4) })
        audioRow.addView(warmLpfBtn, LinearLayout.LayoutParams(0, dp(34), 1.15f))

        for (rowRange in listOf(1..3, 4..6)) {
            val snapRow = makeRow(actCard)
            for (slot in rowRange) {
                val slotBox = LinearLayout(context).apply {
                    orientation = LinearLayout.HORIZONTAL
                    gravity = Gravity.CENTER_VERTICAL
                    setPadding(dp(4), dp(3), dp(4), dp(3))
                    background = GradientDrawable().apply {
                        setColor(Color.parseColor("#131822"))
                        cornerRadius = dp(6).toFloat()
                        setStroke(1, Color.parseColor("#2E3748"))
                    }
                }
                val lamp = View(context)
                styleSlotLamp(lamp, false)
                slotLampViews[slot] = lamp
                slotBox.addView(
                    lamp,
                    LinearLayout.LayoutParams(dp(10), dp(10)).apply { marginEnd = dp(4) }
                )

                val saveB = makeChipButton("Save$slot") { confirmSave(slot) }.apply {
                    textSize = 10f
                    maxLines = 1
                    setPadding(dp(2), dp(2), dp(2), dp(2))
                }
                val loadB = makeChipButton("Load$slot") { confirmLoad(slot) }.apply {
                    textSize = 10f
                    maxLines = 1
                    setPadding(dp(2), dp(2), dp(2), dp(2))
                }
                saveB.tag = slot
                loadB.tag = slot
                saveButtons.add(saveB)
                loadButtons.add(loadB)
                styleRole(saveB, ButtonTheme.Role.ACTION, false)
                styleRole(loadB, ButtonTheme.Role.ACTION, false)
                slotBox.addView(saveB, LinearLayout.LayoutParams(0, dp(32), 1f).apply { marginEnd = dp(3) })
                slotBox.addView(loadB, LinearLayout.LayoutParams(0, dp(32), 1f))

                snapRow.addView(
                    slotBox,
                    LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f).apply {
                        if (slot != rowRange.last) marginEnd = dp(4)
                    }
                )
            }
        }

        stateSaveInfoText = TextView(context).apply {
            textSize = 10.5f
            setTextColor(Color.parseColor("#CBD5E1"))
            setPadding(0, dp(3), 0, dp(4))
        }
        actCard.addView(stateSaveInfoText)

        val stateFolderRow = makeRow(actCard)
        val stateFolderBtn = makeChipButton(
            t(
                "ステート保存フォルダ選択 (ROMフォルダ指定可)",
                "Select State Save Folder (ROM Folder OK)",
                "选择即时存档文件夹 (可指定ROM目录)"
            )
        ) {
            callbacks?.onPickStateSaveFolder()
        }.apply {
            textSize = 10.5f
        }
        stateFolderResetBtn = makeChipButton(t("標準に戻す", "Default", "恢复默认")) {
            EmulatorController.clearStateSaveFolder(context)
            Toast.makeText(
                context,
                t(
                    "ステート保存先をアプリ標準フォルダに戻しました",
                    "Restored default app state folder",
                    "已将即时存档目录恢复为默认"
                ),
                Toast.LENGTH_SHORT
            ).show()
            refreshState()
        }.apply {
            textSize = 10.5f
        }
        styleRole(stateFolderBtn, ButtonTheme.Role.SETUP, true)
        styleRole(stateFolderResetBtn, ButtonTheme.Role.SETUP, false)
        stateFolderRow.addView(stateFolderBtn, LinearLayout.LayoutParams(0, dp(34), 2.5f).apply { marginEnd = dp(4) })
        stateFolderRow.addView(stateFolderResetBtn, LinearLayout.LayoutParams(0, dp(34), 1f))

        // 2. Drives: FDD 0/1, SASI HDD 0/1
        val diskCard = makeCard(t("ドライブ (FDD / SASI HDD)", "Drives (FDD / SASI HDD)", "驱动器 (FDD / SASI HDD)"))

        fdd1StatusText = TextView(context).apply { textSize = 11f; setTextColor(Color.parseColor("#E2E8F0")) }
        diskCard.addView(fdd1StatusText)
        val f1Row = makeRow(diskCard)
        val f1Mount = makeChipButton(
            t(
                "FDD 0 選択 (.dim/.xdf/.d88/.88d/.dup/.hdm/.2hd/.img/.zip)",
                "Select FDD 0 (.dim/.xdf/.d88/.88d/.dup/.hdm/.2hd/.img/.zip)",
                "选择 FDD 0 (.dim/.xdf/.d88/.88d/.dup/.hdm/.2hd/.img/.zip)"
            )
        ) { callbacks?.onPickFddFile(0) }
        f1Mount.textSize = 10f
        val f1Eject = makeChipButton(t("取出し", "Eject", "弹出")) { EmulatorController.unmountFdd(0) }
        styleRole(f1Mount, ButtonTheme.Role.ACTION, true)
        styleRole(f1Eject, ButtonTheme.Role.ACTION_SUB, false)
        f1Row.addView(f1Mount, LinearLayout.LayoutParams(0, dp(36), 2.6f).apply { marginEnd = dp(4) })
        f1Row.addView(f1Eject, LinearLayout.LayoutParams(0, dp(36), 1f))

        fdd2StatusText = TextView(context).apply { textSize = 11f; setTextColor(Color.parseColor("#E2E8F0")) }
        diskCard.addView(fdd2StatusText)
        val f2Row = makeRow(diskCard)
        val f2Mount = makeChipButton(
            t(
                "FDD 1 選択 (.dim/.xdf/.d88/.88d/.dup/.hdm/.2hd/.img/.zip)",
                "Select FDD 1 (.dim/.xdf/.d88/.88d/.dup/.hdm/.2hd/.img/.zip)",
                "选择 FDD 1 (.dim/.xdf/.d88/.88d/.dup/.hdm/.2hd/.img/.zip)"
            )
        ) { callbacks?.onPickFddFile(1) }
        f2Mount.textSize = 10f
        val f2Eject = makeChipButton(t("取出し", "Eject", "弹出")) { EmulatorController.unmountFdd(1) }
        styleRole(f2Mount, ButtonTheme.Role.ACTION, true)
        styleRole(f2Eject, ButtonTheme.Role.ACTION_SUB, false)
        f2Row.addView(f2Mount, LinearLayout.LayoutParams(0, dp(36), 2.6f).apply { marginEnd = dp(4) })
        f2Row.addView(f2Eject, LinearLayout.LayoutParams(0, dp(36), 1f))

        hdd1StatusText = TextView(context).apply { textSize = 11f; setTextColor(Color.parseColor("#99F6E4")) }
        diskCard.addView(hdd1StatusText)
        val h1Row = makeRow(diskCard)
        val h1Mount = makeChipButton(
            t(
                "HDD 0 選択 (SASI .hdf/.hds/.zip)",
                "Select HDD 0 (SASI .hdf/.hds/.zip)",
                "选择 HDD 0 (SASI .hdf/.hds/.zip)"
            )
        ) { callbacks?.onPickHddFile(0) }
        val h1Eject = makeChipButton(t("取出し", "Eject", "弹出")) { EmulatorController.unmountHdd(0) }
        styleRole(h1Mount, ButtonTheme.Role.ACTION, true)
        styleRole(h1Eject, ButtonTheme.Role.ACTION_SUB, false)
        h1Row.addView(h1Mount, LinearLayout.LayoutParams(0, dp(34), 2.6f).apply { marginEnd = dp(4) })
        h1Row.addView(h1Eject, LinearLayout.LayoutParams(0, dp(34), 1f))

        hdd2StatusText = TextView(context).apply { textSize = 11f; setTextColor(Color.parseColor("#99F6E4")) }
        diskCard.addView(hdd2StatusText)
        val h2Row = makeRow(diskCard)
        val h2Mount = makeChipButton(
            t(
                "HDD 1 選択 (SASI .hdf/.hds/.zip)",
                "Select HDD 1 (SASI .hdf/.hds/.zip)",
                "选择 HDD 1 (SASI .hdf/.hds/.zip)"
            )
        ) { callbacks?.onPickHddFile(1) }
        val h2Eject = makeChipButton(t("取出し", "Eject", "弹出")) { EmulatorController.unmountHdd(1) }
        styleRole(h2Mount, ButtonTheme.Role.ACTION, true)
        styleRole(h2Eject, ButtonTheme.Role.ACTION_SUB, false)
        h2Row.addView(h2Mount, LinearLayout.LayoutParams(0, dp(34), 2.6f).apply { marginEnd = dp(4) })
        h2Row.addView(h2Eject, LinearLayout.LayoutParams(0, dp(34), 1f))

        val userDiskBtn = makeChipButton(
            t(
                "USERDISK作成 (2HD .xdf フォーマット済)",
                "Create USERDISK (Formatted 2HD .xdf)",
                "创建 USERDISK (已格式化 2HD .xdf)"
            )
        ) {
            callbacks?.onCreateUserDisk()
        }
        styleRole(userDiskBtn, ButtonTheme.Role.ACTION, true)
        diskCard.addView(
            userDiskBtn,
            LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(36)).apply { topMargin = dp(2) }
        )

        // 3. High-Res / Shader Filter Section
        val filterCard = makeCard(t("高解像度化/シェーダーフィルタ", "Upscaling / Shader Filters", "超分辨率 / 着色器滤镜"))
        val filterGrid = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL }
        filterCard.addView(filterGrid)

        for (pair in EmulatorController.FILTERS.chunked(2)) {
            val row = makeRow(filterGrid)
            for (info in pair) {
                val fName = UiStrings.filterName(info, lang)
                val fDesc = UiStrings.filterDesc(info, lang)
                val btn = makeChipButton("$fName\n$fDesc") {
                    prefs.filterId = info.id
                    if (prefs.isCrtFilter(info.id) && prefs.maskStrength == 0f) {
                        prefs.resetFilterParamsToDefault(info.id)
                        syncSlidersFromPrefs()
                    } else if (info.id == X68kCleanNative.FILTER_LCD_GRID && prefs.maskStrength == 0f) {
                        prefs.maskStrength = 0.50f
                        syncSlidersFromPrefs()
                    }
                    EmulatorController.pushShaderParams()
                    EmulatorController.notifyListeners()
                    refreshState()
                }
                btn.tag = info.id
                btn.gravity = Gravity.START or Gravity.CENTER_VERTICAL
                btn.textSize = 10.5f
                filterButtons.add(btn)
                row.addView(btn, LinearLayout.LayoutParams(0, dp(46), 1f).apply { marginEnd = dp(4) })
            }
            if (pair.size == 1) {
                row.addView(View(context), LinearLayout.LayoutParams(0, dp(46), 1f))
            }
        }

        val aspectRow = makeRow(filterCard)
        val aspects = listOf(
            X68kCleanNative.ASPECT_4_3 to t("4:3 (実機CRT)", "4:3 (CRT)", "4:3 (实机CRT)"),
            X68kCleanNative.ASPECT_16_9 to "16:9",
            X68kCleanNative.ASPECT_INTEGER to t("整数倍", "Integer", "整数倍"),
            X68kCleanNative.ASPECT_STRETCH to t("全画面", "Stretch", "拉伸全屏")
        )
        for ((mode, title) in aspects) {
            val btn = makeChipButton(title) {
                prefs.aspectMode = mode
                EmulatorController.pushShaderParams()
                refreshState()
            }
            btn.tag = mode
            aspectButtons.add(btn)
            aspectRow.addView(btn, LinearLayout.LayoutParams(0, dp(34), 1f).apply { marginEnd = dp(4) })
        }

        detailToggleBtn = makeChipButton(t("画像の詳細設定 ▼", "Display Details ▼", "画面详细设置 ▼")) {
            detailExpanded = !detailExpanded
            detailPanel.visibility = if (detailExpanded) View.VISIBLE else View.GONE
            detailToggleBtn.text = if (detailExpanded) {
                t("画像の詳細設定 ▲", "Display Details ▲", "画面详细设置 ▲")
            } else {
                t("画像の詳細設定 ▼", "Display Details ▼", "画面详细设置 ▼")
            }
        }
        styleRole(detailToggleBtn, ButtonTheme.Role.SETUP, false)
        filterCard.addView(
            detailToggleBtn,
            LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(34)).apply { bottomMargin = dp(4) }
        )

        detailPanel = LinearLayout(context).apply {
            orientation = LinearLayout.VERTICAL
            visibility = View.GONE
            setPadding(dp(4), dp(4), dp(4), dp(2))
        }
        filterCard.addView(detailPanel)

        val liveNote = TextView(context).apply {
            text = t(
                "※スライダー変更はリアルタイムに上画面へ反映されます",
                "* Slider changes apply live to the display",
                "* 滑块更改将实时反映到画面"
            )
            textSize = 10.5f
            setTextColor(Color.parseColor("#93C5FD"))
            setPadding(0, 0, 0, dp(6))
        }
        detailPanel.addView(liveNote)

        seekScanline = addSlider(
            detailPanel,
            t("走査線 (Scanline)", "Scanline Strength", "扫描线 (Scanline)"),
            100,
            if (prefs.scanlineEnabled) (prefs.scanlineStrength * 100f).roundToInt() else 0,
            { "$it%" }
        ) {
            if (isSyncingUi) return@addSlider
            prefs.scanlineStrength = it / 100f
            prefs.scanlineEnabled = (it > 0)
            prefs.scanlineNativeHeight = if (it > 0) 256f else 0f
            isSyncingUi = true
            scan256Cb.isChecked = (it > 0)
            isSyncingUi = false
            EmulatorController.pushShaderParams()
        }
        seekMask = addSlider(detailPanel, t("マスク / グリッド", "Mask / Grid", "遮罩 / 网格"), 100, (prefs.maskStrength * 100f).roundToInt(), { "$it%" }) {
            if (isSyncingUi) return@addSlider
            prefs.maskStrength = it / 100f
            EmulatorController.pushShaderParams()
        }
        seekSharpness = addSlider(detailPanel, t("輪郭シャープネス", "Sharpness", "轮廓锐度"), 100, (prefs.sharpness * 100f).roundToInt(), { "$it%" }) {
            if (isSyncingUi) return@addSlider
            prefs.sharpness = it / 100f
            EmulatorController.pushShaderParams()
        }
        seekCurvature = addSlider(detailPanel, t("画面湾曲 (Curvature)", "Curvature", "屏幕曲率 (Curvature)"), 30, (prefs.curvatureAmount * 100f).roundToInt(), { "%.2f".format(it / 100f) }) {
            if (isSyncingUi) return@addSlider
            prefs.curvatureAmount = it / 100f
            EmulatorController.pushShaderParams()
        }
        seekVignette = addSlider(detailPanel, t("ビネット (周辺減光)", "Vignette", "暗角 (Vignette)"), 100, (prefs.vignetteStrength * 100f).roundToInt(), { "$it%" }) {
            if (isSyncingUi) return@addSlider
            prefs.vignetteStrength = it / 100f
            EmulatorController.pushShaderParams()
        }
        seekAberration = addSlider(detailPanel, t("色収差 (Aberration)", "Chromatic Aberration", "色差 (Aberration)"), 40, (prefs.aberrationPx * 10f).roundToInt(), { "%.1fpx".format(it / 10f) }) {
            if (isSyncingUi) return@addSlider
            prefs.aberrationPx = it / 10f
            EmulatorController.pushShaderParams()
        }

        val crtOptsRow = makeRow(detailPanel)
        smoothCb = CheckBox(context).apply {
            text = t("Smoothstep補間", "Smoothstep", "Smoothstep 插值")
            textSize = 11f
            setTextColor(Color.WHITE)
            isChecked = prefs.smoothstepEnabled
            setOnCheckedChangeListener { _, checked ->
                if (isSyncingUi) return@setOnCheckedChangeListener
                prefs.smoothstepEnabled = checked
                EmulatorController.pushShaderParams()
            }
        }
        scan256Cb = CheckBox(context).apply {
            text = t("256ライン走査線", "256-line Scanlines", "256行扫描线")
            textSize = 11f
            setTextColor(Color.WHITE)
            isChecked = prefs.scanlineEnabled
            setOnCheckedChangeListener { _, checked ->
                if (isSyncingUi) return@setOnCheckedChangeListener
                prefs.scanlineEnabled = checked
                if (checked) {
                    prefs.scanlineNativeHeight = 256f
                    if (prefs.scanlineStrength <= 0.01f) {
                        prefs.scanlineStrength = if (prefs.isCrtFilter()) 0.36f else 0.40f
                    }
                    isSyncingUi = true
                    seekScanline.progress = (prefs.scanlineStrength * 100f).roundToInt().coerceIn(0, 100)
                    isSyncingUi = false
                } else {
                    prefs.scanlineNativeHeight = 0f
                    prefs.scanlineStrength = 0.0f
                    isSyncingUi = true
                    seekScanline.progress = 0
                    isSyncingUi = false
                }
                EmulatorController.pushShaderParams()
            }
        }
        crtOptsRow.addView(smoothCb, LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f))
        crtOptsRow.addView(scan256Cb, LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f))

        val sliderResetRow = makeRow(detailPanel)
        val resetSlidersBtn = makeChipButton(t("スライダーをデフォルトに戻す", "Reset Sliders to Default", "恢复默认滑块")) {
            prefs.resetFilterParamsToDefault(prefs.filterId)
            syncSlidersFromPrefs()
            EmulatorController.pushShaderParams()
        }
        val clearEffectsBtn = makeChipButton(t("効果すべてOFF", "All Effects OFF", "关闭全部效果")) {
            prefs.clearFilterEffects()
            syncSlidersFromPrefs()
            EmulatorController.pushShaderParams()
        }
        styleRole(resetSlidersBtn, ButtonTheme.Role.SETUP, false)
        styleRole(clearEffectsBtn, ButtonTheme.Role.SETUP, false)
        sliderResetRow.addView(resetSlidersBtn, LinearLayout.LayoutParams(0, dp(34), 1.6f).apply { marginEnd = dp(4) })
        sliderResetRow.addView(clearEffectsBtn, LinearLayout.LayoutParams(0, dp(34), 1f))

        // 4. X68000 Hardware Settings (CPU clock switches live; RAM size change confirms reboot)
        val sysCard = makeCardWithWarning(
            t("X68000本体設定", "X68000 Hardware Settings", "X68000 主机设置"),
            t("※RAM容量変更時は再起動します", "* Changing RAM size reboots", "* 更改内存容量将会重启")
        )

        val clkRow = makeRow(sysCard)
        val clocks = listOf(10, 16, 25, 33)
        for (mhz in clocks) {
            val btn = makeChipButton("${mhz}MHz") {
                if (prefs.cpuClockMhz == mhz) return@makeChipButton
                prefs.cpuClockMhz = mhz
                EmulatorController.applyMachineConfig()
                refreshState()
            }
            btn.tag = mhz
            btn.textSize = 10f
            clockButtons.add(btn)
            clkRow.addView(btn, LinearLayout.LayoutParams(0, dp(34), 1f).apply { marginEnd = dp(3) })
        }

        val ramRow = makeRow(sysCard)
        val rams = listOf(1, 2, 4, 8, 12)
        for (mb in rams) {
            val btn = makeChipButton("↻RAM ${mb}MB") {
                if (prefs.ramSizeMb == mb) return@makeChipButton
                confirmHardwareReboot(
                    onConfirm = { prefs.ramSizeMb = mb }
                )
            }
            btn.tag = mb
            btn.textSize = 9.5f
            btn.maxLines = 1
            ramButtons.add(btn)
            ramRow.addView(btn, LinearLayout.LayoutParams(0, dp(34), 1f).apply { marginEnd = dp(3) })
        }

        udFontBtn = makeChipButton(t("システムフォント: 実機CGROM", "System Font: Original CGROM", "系统字体: 实机 CGROM")) {
            prefs.useUdFont = !prefs.useUdFont
            EmulatorController.applyUdFontConfig(context)
            refreshState()
        }.apply {
            textSize = 10.5f
            maxLines = 1
        }
        styleRole(udFontBtn, ButtonTheme.Role.EXCLUSIVE, prefs.useUdFont)
        sysCard.addView(
            udFontBtn,
            LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(36)).apply { topMargin = dp(2) }
        )

        // 5. Gamepad / Cyber Stick & BIOS/ROM Card
        val padRomCard = makeCard(t("コントローラ / BIOS・ROM", "Controller / BIOS & ROM", "控制器 / BIOS・ROM"))

        val padModesRow1 = listOf(
            0 to t("Pad: 2ボタン標準", "Pad: 2-Btn Standard", "手柄: 2键标准"),
            1 to t("Pad: 6ボタン", "Pad: 6-Button", "手柄: 6键"),
            2 to t("サイバースティック⇄", "Cyber Stick⇄", "Cyber Stick⇄"),
            6 to t("Pad: マウス", "Pad: Mouse", "手柄: 鼠标")
        )
        val padModesRow2 = listOf(
            3 to t("Pad: テンキー＆ZX", "Pad: Numpad + ZX", "手柄: 小键盘+ZX"),
            4 to t("Pad: カーソル＆Spc/Ret", "Pad: Cursor + Spc/Ret", "手柄: 方向键+空格/回车"),
            5 to t("Pad: テンキー＆Spc/Ret", "Pad: Numpad + Spc/Ret", "手柄: 小键盘+空格/回车")
        )
        for (padRowList in listOf(padModesRow1, padModesRow2)) {
            val padRow = makeRow(padRomCard)
            for ((pm, label) in padRowList) {
                val btn = makeChipButton(label) {
                    if (pm == 2 && prefs.gamepadMode == 2) {
                        prefs.cyberStickSwapSticks = !prefs.cyberStickSwapSticks
                        EmulatorController.applyJoypadType()
                        val msg = if (prefs.cyberStickSwapSticks) {
                            t(
                                "サイバースティック: 左スティック=操縦桿 / 右スティック上下=スロットル",
                                "Cyber Stick: L-Stick=Flight / R-Stick Y=Throttle",
                                "Cyber Stick: 左摇杆=操纵杆 / 右摇杆上下=油门"
                            )
                        } else {
                            t(
                                "サイバースティック: 右スティック=操縦桿 / 左スティック上下=スロットル",
                                "Cyber Stick: R-Stick=Flight / L-Stick Y=Throttle",
                                "Cyber Stick: 右摇杆=操纵杆 / 左摇杆上下=油门"
                            )
                        }
                        Toast.makeText(context, msg, Toast.LENGTH_SHORT).show()
                    } else {
                        prefs.gamepadMode = pm
                        EmulatorController.applyJoypadType()
                    }
                    refreshState()
                }
                btn.tag = pm
                btn.textSize = 9.5f
                gamepadButtons.add(btn)
                padRow.addView(btn, LinearLayout.LayoutParams(0, dp(38), 1f).apply { marginEnd = dp(3) })
            }
        }

        cyberHintText = TextView(context).apply {
            text = t(
                "Cyber Stick配置: 右スティック=操縦桿(X/Y) / 左スティック上下=スロットル / L1=A / R1=B / L2=C / R2=D / ○×△□=本体A〜D",
                "Cyber Stick: R-Stick=Stick(X/Y) / L-Stick Y=Throttle / L1=A / R1=B / L2=C / R2=D / Face=Base A-D",
                "Cyber Stick按键: 右摇杆=操纵杆(X/Y) / 左摇杆上下=油门 / L1=A / R1=B / L2=C / R2=D / ○×△□=机身A-D"
            )
            textSize = 10f
            setTextColor(Color.parseColor("#67E8F9"))
            setPadding(0, 0, 0, dp(4))
            visibility = View.GONE
        }
        padRomCard.addView(cyberHintText)

        biosLoadedBadgeText = TextView(context).apply {
            textSize = 11.5f
            setTypeface(Typeface.DEFAULT_BOLD)
            setPadding(dp(8), dp(3), dp(8), dp(3))
        }
        padRomCard.addView(
            biosLoadedBadgeText,
            LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT,
                LinearLayout.LayoutParams.WRAP_CONTENT
            ).apply {
                topMargin = dp(4)
                bottomMargin = dp(2)
            }
        )

        romStatusText = TextView(context).apply {
            textSize = 11f
            setTextColor(Color.parseColor("#CBD5E1"))
            setPadding(0, dp(2), 0, dp(6))
        }
        padRomCard.addView(romStatusText)

        val romBtn = makeChipButton(
            t(
                "BIOS / ROMフォルダを選択 (iplrom.dat / cgrom.dat)",
                "Select BIOS / ROM Folder (iplrom.dat / cgrom.dat)",
                "选择 BIOS / ROM 文件夹 (iplrom.dat / cgrom.dat)"
            )
        ) {
            callbacks?.onPickRomFolder()
        }
        styleRole(romBtn, ButtonTheme.Role.SETUP, true)
        padRomCard.addView(romBtn, LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(38)))

        // 6. Language Switch (above License button) & Licenses / Credits Card
        val infoCard = makeCard(t("言語 / ライセンス", "Language / Licenses", "语言 / 许可证"))

        val langLabel = TextView(context).apply {
            text = t(
                "表示言語 / Language / 界面语言",
                "UI Language / 表示言語 / 界面语言",
                "界面语言 / Language / 表示言語"
            )
            textSize = 11f
            setTextColor(Color.parseColor("#CBD5E1"))
            setPadding(0, 0, 0, dp(4))
        }
        infoCard.addView(langLabel)

        val langRow = makeRow(infoCard)
        val languages = listOf(0 to "日本語", 1 to "English", 2 to "简体中文")
        for ((idx, pair) in languages.withIndex()) {
            val (lid, label) = pair
            val btn = makeChipButton(label) {
                if (prefs.uiLanguage != lid) {
                    prefs.uiLanguage = lid
                    EmulatorController.notifyListeners()
                    rebuildForLanguage()
                }
            }
            btn.tag = lid
            languageButtons.add(btn)
            langRow.addView(
                btn,
                LinearLayout.LayoutParams(0, dp(36), 1f).apply {
                    if (idx != languages.lastIndex) marginEnd = dp(4)
                }
            )
        }

        val licenseBtn = makeChipButton(
            t(
                "ライセンス（LICENSE）/クレジット（CREDIT）",
                "Licenses / Credits",
                "许可证 (LICENSE) / 致谢 (CREDIT)"
            )
        ) {
            showLicensesDialog()
        }
        styleRole(licenseBtn, ButtonTheme.Role.SETUP, false)
        infoCard.addView(
            licenseBtn,
            LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(36)).apply { topMargin = dp(2) }
        )
    }

    fun refreshState() {
        if (builtLang != prefs.uiLanguage) {
            rebuildForLanguage()
            return
        }

        val currentFilter = prefs.filterId
        for (btn in filterButtons) styleRole(btn, ButtonTheme.Role.EXCLUSIVE, (btn.tag as Int) == currentFilter)

        val currentAspect = prefs.aspectMode
        for (btn in aspectButtons) styleRole(btn, ButtonTheme.Role.EXCLUSIVE, (btn.tag as Int) == currentAspect)

        val currentClk = prefs.cpuClockMhz
        for (btn in clockButtons) styleRole(btn, ButtonTheme.Role.EXCLUSIVE, (btn.tag as Int) == currentClk)

        val currentRam = prefs.ramSizeMb
        for (btn in ramButtons) styleRole(btn, ButtonTheme.Role.REBOOT, (btn.tag as Int) == currentRam)

        val currentPad = prefs.gamepadMode
        val cyberSwapped = prefs.cyberStickSwapSticks
        for (btn in gamepadButtons) {
            val tag = btn.tag as Int
            if (tag == 2) {
                btn.text = if (currentPad == 2) {
                    if (cyberSwapped) t("サイバー⇄\n[左桿/右スロ]", "Cyber⇄\n[L-Stk/R-Thr]", "Cyber⇄\n[左杆/右油门]")
                    else t("サイバー⇄\n[右桿/左スロ]", "Cyber⇄\n[R-Stk/L-Thr]", "Cyber⇄\n[右杆/左油门]")
                } else {
                    t("サイバースティック⇄", "Cyber Stick⇄", "Cyber Stick⇄")
                }
                styleRole(
                    btn,
                    ButtonTheme.Role.DUAL_TOGGLE,
                    currentPad == 2,
                    customBg = if (cyberSwapped) "#9333EA" else "#7C3AED"
                )
            } else {
                styleRole(btn, ButtonTheme.Role.EXCLUSIVE, tag == currentPad)
            }
        }
        cyberHintText.visibility = View.VISIBLE
        when (currentPad) {
            2 -> {
                cyberHintText.text = if (cyberSwapped) {
                    t(
                        "Cyber Stick (入替中): 左スティック=操縦桿(X/Y) / 右スティック上下=スロットル / L1=A / R1=B / L2=C / R2=D / ○×△□=本体A〜D (再タップで入替)",
                        "Cyber Stick (Swapped): L-Stick=Stick(X/Y) / R-Stick Y=Throttle / L1=A / R1=B / L2=C / R2=D / Face=Base A-D (Tap again to swap)",
                        "Cyber Stick (已互换): 左摇杆=操纵杆(X/Y) / 右摇杆上下=油门 / L1=A / R1=B / L2=C / R2=D / ○×△□=机身A-D (再次点击互换)"
                    )
                } else {
                    t(
                        "Cyber Stick配置: 右スティック=操縦桿(X/Y) / 左スティック上下=スロットル / L1=A / R1=B / L2=C / R2=D / ○×△□=本体A〜D (再タップで左右入替)",
                        "Cyber Stick: R-Stick=Stick(X/Y) / L-Stick Y=Throttle / L1=A / R1=B / L2=C / R2=D / Face=Base A-D (Tap again to swap sticks)",
                        "Cyber Stick按键: 右摇杆=操纵杆(X/Y) / 左摇杆上下=油门 / L1=A / R1=B / L2=C / R2=D / ○×△□=机身A-D (再次点击互换摇杆)"
                    )
                }
                cyberHintText.setTextColor(Color.parseColor("#67E8F9"))
            }
            6 -> {
                cyberHintText.text = t(
                    "Padマウス配置: 左/右スティック・十字=移動 / A(○)・R1=左クリック / B(×)・L1=右クリック / X・R2=低速 / Y・L2=高速 / START=RET / SELECT=ESC",
                    "Pad Mouse: L/R Stick & D-Pad=Move / A,R1=Left Click / B,L1=Right Click / X,R2=Slow / Y,L2=Fast / START=RET / SELECT=ESC",
                    "手柄鼠标: 左/右摇杆与十字键=移动 / A(○)・R1=左键 / B(×)・L1=右键 / X・R2=低速 / Y・L2=高速 / START=回车 / SELECT=ESC"
                )
                cyberHintText.setTextColor(Color.parseColor("#FDE68A"))
            }
            else -> {
                cyberHintText.text = t(
                    "※右アナログスティック=マウス移動 / R3=左クリック / L3=右クリック",
                    "* Right Analog Stick=Mouse Move / R3=Left Click / L3=Right Click",
                    "* 右摇杆=鼠标移动 / R3=左键点击 / L3=右键点击"
                )
                cyberHintText.setTextColor(Color.parseColor("#94A3B8"))
            }
        }

        val currentLang = prefs.uiLanguage
        for (btn in languageButtons) styleRole(btn, ButtonTheme.Role.EXCLUSIVE, (btn.tag as Int) == currentLang)

        for (btn in loadButtons) {
            val slot = btn.tag as Int
            val exists = EmulatorController.hasSnapshotSlot(context, slot)
            styleRole(btn, ButtonTheme.Role.ACTION, exists, customBg = "#059669", customStroke = "#6EE7B7")
            slotLampViews[slot]?.let { styleSlotLamp(it, exists) }
        }
        stateSaveInfoText.text =
            "${t("対象ROM", "Target ROM", "目标ROM")}: ${EmulatorController.getActiveRomDisplayName()}\n" +
            "${t("保存先", "Save Path", "保存路径")}: ${EmulatorController.getStateSaveLocationDisplay(context)}"
        styleRole(stateFolderResetBtn, ButtonTheme.Role.SETUP, EmulatorController.hasCustomStateSaveFolder(context))

        styleRole(pauseBtn, ButtonTheme.Role.ACTION_WARN, EmulatorController.isPaused, "#DC2626", "#FCA5A5")
        pauseBtn.text = if (EmulatorController.isPaused) t("再開", "Resume", "继续") else t("一時停止", "Pause", "暂停")
        styleRole(ffBtn, ButtonTheme.Role.ACTION_WARN, EmulatorController.isFf2xBgm, "#D97706", "#FCD34D")
        styleRole(skipBtn, ButtonTheme.Role.ACTION_WARN, EmulatorController.isSkipMax, "#DC2626", "#FCA5A5")
        styleRole(monoBtn, ButtonTheme.Role.EXCLUSIVE, prefs.monoAudio)
        monoBtn.text = if (prefs.monoAudio) {
            t("モノラル: ON (実機SP)", "Mono: ON (X68K SP)", "单声道: 开 (实机SP)")
        } else {
            t("モノラル: OFF", "Mono: OFF", "单声道: 关")
        }
        styleRole(warmLpfBtn, ButtonTheme.Role.EXCLUSIVE, prefs.warmLpf)
        warmLpfBtn.text = if (prefs.warmLpf) {
            t("サウンド・ウォーム: ON", "Warm Sound: ON", "暖色调音效: 开")
        } else {
            t("サウンド・ウォーム: OFF", "Warm Sound: OFF", "暖色调音效: 关")
        }
        styleRole(udFontBtn, ButtonTheme.Role.EXCLUSIVE, prefs.useUdFont)
        udFontBtn.text = if (prefs.useUdFont) {
            t("システムフォント: UDフォント (BIZ UD)", "System Font: UD Font (BIZ UD)", "系统字体: UD 字体 (BIZ UD)")
        } else {
            t("システムフォント: 実機CGROM", "System Font: Original CGROM", "系统字体: 实机 CGROM")
        }

        val emptyLabel = t("(空)", "(Empty)", "(空)")
        val notConnectedLabel = t("(未接続)", "(Not Connected)", "(未连接)")
        val f1 = EmulatorController.getFddInfo(0)
        fdd1StatusText.text = if (f1.path != null) "FDD 0: ${f1.fileName}" else "FDD 0: $emptyLabel"
        val f2 = EmulatorController.getFddInfo(1)
        fdd2StatusText.text = if (f2.path != null) "FDD 1: ${f2.fileName}" else "FDD 1: $emptyLabel"

        val h1 = EmulatorController.getHddInfo(0)
        hdd1StatusText.text = if (h1.path != null) "HDD 0: ${h1.fileName}" else "HDD 0: $notConnectedLabel"
        val h2 = EmulatorController.getHddInfo(1)
        hdd2StatusText.text = if (h2.path != null) "HDD 1: ${h2.fileName}" else "HDD 1: $notConnectedLabel"

        val mask = EmulatorController.getRomStatusMask()
        val hasIpl = (mask and X68kCleanNative.ROM_IPL) != 0
        val hasCg = (mask and X68kCleanNative.ROM_CG) != 0
        val reqOk = hasIpl && hasCg
        if (reqOk) {
            biosLoadedBadgeText.text = t("✓ BIOS読込済", "✓ BIOS Loaded", "✓ BIOS 已加载")
            biosLoadedBadgeText.setTextColor(Color.parseColor("#EF4444"))
            biosLoadedBadgeText.background = GradientDrawable().apply {
                setColor(Color.parseColor("#2A1418"))
                cornerRadius = dp(6).toFloat()
                setStroke(dp(1), Color.parseColor("#EF4444"))
            }
        } else {
            biosLoadedBadgeText.text = t(
                "・BIOS未読込 (要IPL+CGROM)",
                "· BIOS Not Loaded (IPL + CGROM required)",
                "· BIOS 未加载 (需 IPL+CGROM)"
            )
            biosLoadedBadgeText.setTextColor(Color.parseColor("#94A3B8"))
            biosLoadedBadgeText.background = GradientDrawable().apply {
                setColor(Color.parseColor("#161C26"))
                cornerRadius = dp(6).toFloat()
                setStroke(dp(1), Color.parseColor("#334155"))
            }
        }
        val biosSrc = EmulatorController.getBiosFolderDisplay(context)
        fun mark(bit: Int, name: String) = if ((mask and bit) != 0) "✓$name" else "・$name"
        romStatusText.text =
            "ROM: ${mark(X68kCleanNative.ROM_IPL, "IPL")} ${mark(X68kCleanNative.ROM_CG, "CGROM")}\n" +
            "${t("BIOS元", "BIOS Source", "BIOS 来源")}: $biosSrc"
    }
}
