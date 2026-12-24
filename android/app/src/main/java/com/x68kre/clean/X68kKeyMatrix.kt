// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
package com.x68kre.clean

import android.view.KeyEvent

object X68kKeyMatrix {

    enum class KeyStyle {
        NORMAL,
        MODIFIER,
        FUNCTION,
        ACTION,
        TOGGLE,
        SPACEBAR
    }

    data class KeyDef(
        val id: String,
        val scancode: Int,
        val primary: String,
        val shift: String? = null,
        val kana: String? = null,
        val widthWeight: Float = 1.0f,
        val style: KeyStyle = KeyStyle.NORMAL,
        val isToggle: Boolean = false,
        val isStickyModifier: Boolean = false
    )

    private fun k(
        scancode: Int,
        primary: String,
        shift: String? = null,
        kana: String? = null,
        w: Float = 1.0f,
        style: KeyStyle = KeyStyle.NORMAL,
        toggle: Boolean = false,
        sticky: Boolean = false
    ): KeyDef {
        val id = "${scancode}_${primary}"
        return KeyDef(id, scancode, primary, shift, kana, w, style, toggle, sticky)
    }

    // Full Sharp X68000 layout (6 rows) using X68000 scancodes from libretro/keytbl.inc
    val FULL_ROWS: List<List<KeyDef>> = listOf(
        // Row 0: System + Function keys
        listOf(
            k(0x61, "BREAK", w = 1.15f, style = KeyStyle.ACTION),
            k(0x62, "COPY", w = 1.05f, style = KeyStyle.MODIFIER),
            k(0x63, "F1", w = 0.95f, style = KeyStyle.FUNCTION),
            k(0x64, "F2", w = 0.95f, style = KeyStyle.FUNCTION),
            k(0x65, "F3", w = 0.95f, style = KeyStyle.FUNCTION),
            k(0x66, "F4", w = 0.95f, style = KeyStyle.FUNCTION),
            k(0x67, "F5", w = 0.95f, style = KeyStyle.FUNCTION),
            k(0x68, "F6", w = 0.95f, style = KeyStyle.FUNCTION),
            k(0x69, "F7", w = 0.95f, style = KeyStyle.FUNCTION),
            k(0x6A, "F8", w = 0.95f, style = KeyStyle.FUNCTION),
            k(0x6B, "F9", w = 0.95f, style = KeyStyle.FUNCTION),
            k(0x6C, "F10", w = 1.0f, style = KeyStyle.FUNCTION),
            k(0x38, "R.UP", w = 0.95f, style = KeyStyle.MODIFIER),
            k(0x39, "R.DN", w = 0.95f, style = KeyStyle.MODIFIER),
            k(0x5E, "INS", w = 0.9f, style = KeyStyle.MODIFIER),
            k(0x37, "DEL", w = 0.9f, style = KeyStyle.MODIFIER),
            k(0x36, "HOME", w = 1.0f, style = KeyStyle.MODIFIER),
            k(0x3F, "CLR", w = 0.95f, style = KeyStyle.MODIFIER),
            k(0x3A, "UNDO", w = 1.0f, style = KeyStyle.MODIFIER)
        ),
        // Row 1: ESC, 1..0, -, ^, ¥, BS
        listOf(
            k(0x01, "ESC", w = 1.15f, style = KeyStyle.ACTION),
            k(0x02, "1", "!", "ヌ"),
            k(0x03, "2", "\"", "フ"),
            k(0x04, "3", "#", "ア"),
            k(0x05, "4", "$", "ウ"),
            k(0x06, "5", "%", "エ"),
            k(0x07, "6", "&", "オ"),
            k(0x08, "7", "'", "ヤ"),
            k(0x09, "8", "(", "ユ"),
            k(0x0A, "9", ")", "ヨ"),
            k(0x0B, "0", null, "ワ"),
            k(0x0C, "-", "=", "ホ"),
            k(0x0D, "^", "~", "ヘ"),
            k(0x0E, "¥", "|", "ー"),
            k(0x0F, "BS", w = 1.45f, style = KeyStyle.MODIFIER)
        ),
        // Row 2: TAB, Q..P, @, [, RETURN
        listOf(
            k(0x10, "TAB", w = 1.35f, style = KeyStyle.MODIFIER),
            k(0x11, "Q", null, "タ"),
            k(0x12, "W", null, "テ"),
            k(0x13, "E", null, "イ"),
            k(0x14, "R", null, "ス"),
            k(0x15, "T", null, "カ"),
            k(0x16, "Y", null, "ン"),
            k(0x17, "U", null, "ナ"),
            k(0x18, "I", null, "ニ"),
            k(0x19, "O", null, "ラ"),
            k(0x1A, "P", null, "セ"),
            k(0x1B, "@", "`", "゛"),
            k(0x1C, "[", "{", "゜"),
            k(0x1D, "RET", w = 1.85f, style = KeyStyle.ACTION)
        ),
        // Row 3: CTRL, A..L, ;, :, ], HELP
        listOf(
            k(0x71, "CTRL", w = 1.55f, style = KeyStyle.MODIFIER, sticky = true),
            k(0x1E, "A", null, "チ"),
            k(0x1F, "S", null, "ト"),
            k(0x20, "D", null, "シ"),
            k(0x21, "F", null, "ハ"),
            k(0x22, "G", null, "キ"),
            k(0x23, "H", null, "ク"),
            k(0x24, "J", null, "マ"),
            k(0x25, "K", null, "ノ"),
            k(0x26, "L", null, "リ"),
            k(0x27, ";", "+", "レ"),
            k(0x28, ":", "*", "ケ"),
            k(0x29, "]", "}", "ム"),
            k(0x54, "HELP", w = 1.35f, style = KeyStyle.MODIFIER)
        ),
        // Row 4: SHIFT, Z..M, ,, ., /, _, SHIFT, ↑
        listOf(
            k(0x70, "SHIFT", w = 1.75f, style = KeyStyle.MODIFIER, sticky = true),
            k(0x2A, "Z", null, "ツ"),
            k(0x2B, "X", null, "サ"),
            k(0x2C, "C", null, "ソ"),
            k(0x2D, "V", null, "ヒ"),
            k(0x2E, "B", null, "コ"),
            k(0x2F, "N", null, "ミ"),
            k(0x30, "M", null, "モ"),
            k(0x31, ",", "<", "ネ"),
            k(0x32, ".", ">", "ル"),
            k(0x33, "/", "?", "メ"),
            k(0x34, "_", null, "ロ"),
            k(0x70, "SHIFT", w = 1.25f, style = KeyStyle.MODIFIER, sticky = true),
            k(0x3C, "↑", w = 1.15f, style = KeyStyle.MODIFIER)
        ),
        // Row 5: CAPS, かな, OPT.1, OPT.2, XF1, SPACE, XF2, ←, ↓, →
        listOf(
            k(0x5D, "CAPS", w = 1.1f, style = KeyStyle.TOGGLE, toggle = true),
            k(0x5A, "かな", w = 1.1f, style = KeyStyle.TOGGLE, toggle = true),
            k(0x72, "OPT.1", w = 1.15f, style = KeyStyle.MODIFIER, sticky = true),
            k(0x73, "OPT.2", w = 1.15f, style = KeyStyle.MODIFIER, sticky = true),
            k(0x55, "XF1", w = 1.0f, style = KeyStyle.MODIFIER),
            k(0x35, "SPACE", w = 4.4f, style = KeyStyle.SPACEBAR),
            k(0x56, "XF2", w = 1.0f, style = KeyStyle.MODIFIER),
            k(0x3B, "←", w = 1.05f, style = KeyStyle.MODIFIER),
            k(0x3E, "↓", w = 1.05f, style = KeyStyle.MODIFIER),
            k(0x3D, "→", w = 1.05f, style = KeyStyle.MODIFIER)
        )
    )

    fun mapAndroidKeyCode(keyCode: Int): KeyDef? {
        return when (keyCode) {
            KeyEvent.KEYCODE_A -> KeyDef("hw_a", 0x1E, "A")
            KeyEvent.KEYCODE_B -> KeyDef("hw_b", 0x2E, "B")
            KeyEvent.KEYCODE_C -> KeyDef("hw_c", 0x2C, "C")
            KeyEvent.KEYCODE_D -> KeyDef("hw_d", 0x20, "D")
            KeyEvent.KEYCODE_E -> KeyDef("hw_e", 0x13, "E")
            KeyEvent.KEYCODE_F -> KeyDef("hw_f", 0x21, "F")
            KeyEvent.KEYCODE_G -> KeyDef("hw_g", 0x22, "G")
            KeyEvent.KEYCODE_H -> KeyDef("hw_h", 0x23, "H")
            KeyEvent.KEYCODE_I -> KeyDef("hw_i", 0x18, "I")
            KeyEvent.KEYCODE_J -> KeyDef("hw_j", 0x24, "J")
            KeyEvent.KEYCODE_K -> KeyDef("hw_k", 0x25, "K")
            KeyEvent.KEYCODE_L -> KeyDef("hw_l", 0x26, "L")
            KeyEvent.KEYCODE_M -> KeyDef("hw_m", 0x30, "M")
            KeyEvent.KEYCODE_N -> KeyDef("hw_n", 0x2F, "N")
            KeyEvent.KEYCODE_O -> KeyDef("hw_o", 0x19, "O")
            KeyEvent.KEYCODE_P -> KeyDef("hw_p", 0x1A, "P")
            KeyEvent.KEYCODE_Q -> KeyDef("hw_q", 0x11, "Q")
            KeyEvent.KEYCODE_R -> KeyDef("hw_r", 0x14, "R")
            KeyEvent.KEYCODE_S -> KeyDef("hw_s", 0x1F, "S")
            KeyEvent.KEYCODE_T -> KeyDef("hw_t", 0x15, "T")
            KeyEvent.KEYCODE_U -> KeyDef("hw_u", 0x17, "U")
            KeyEvent.KEYCODE_V -> KeyDef("hw_v", 0x2D, "V")
            KeyEvent.KEYCODE_W -> KeyDef("hw_w", 0x12, "W")
            KeyEvent.KEYCODE_X -> KeyDef("hw_x", 0x2B, "X")
            KeyEvent.KEYCODE_Y -> KeyDef("hw_y", 0x16, "Y")
            KeyEvent.KEYCODE_Z -> KeyDef("hw_z", 0x2A, "Z")

            KeyEvent.KEYCODE_0 -> KeyDef("hw_0", 0x0B, "0")
            KeyEvent.KEYCODE_1 -> KeyDef("hw_1", 0x02, "1")
            KeyEvent.KEYCODE_2 -> KeyDef("hw_2", 0x03, "2")
            KeyEvent.KEYCODE_3 -> KeyDef("hw_3", 0x04, "3")
            KeyEvent.KEYCODE_4 -> KeyDef("hw_4", 0x05, "4")
            KeyEvent.KEYCODE_5 -> KeyDef("hw_5", 0x06, "5")
            KeyEvent.KEYCODE_6 -> KeyDef("hw_6", 0x07, "6")
            KeyEvent.KEYCODE_7 -> KeyDef("hw_7", 0x08, "7")
            KeyEvent.KEYCODE_8 -> KeyDef("hw_8", 0x09, "8")
            KeyEvent.KEYCODE_9 -> KeyDef("hw_9", 0x0A, "9")

            KeyEvent.KEYCODE_NUMPAD_0 -> KeyDef("hw_n0", 0x4F, "N0")
            KeyEvent.KEYCODE_NUMPAD_1 -> KeyDef("hw_n1", 0x4B, "N1")
            KeyEvent.KEYCODE_NUMPAD_2 -> KeyDef("hw_n2", 0x4C, "N2")
            KeyEvent.KEYCODE_NUMPAD_3 -> KeyDef("hw_n3", 0x4D, "N3")
            KeyEvent.KEYCODE_NUMPAD_4 -> KeyDef("hw_n4", 0x47, "N4")
            KeyEvent.KEYCODE_NUMPAD_5 -> KeyDef("hw_n5", 0x48, "N5")
            KeyEvent.KEYCODE_NUMPAD_6 -> KeyDef("hw_n6", 0x49, "N6")
            KeyEvent.KEYCODE_NUMPAD_7 -> KeyDef("hw_n7", 0x43, "N7")
            KeyEvent.KEYCODE_NUMPAD_8 -> KeyDef("hw_n8", 0x44, "N8")
            KeyEvent.KEYCODE_NUMPAD_9 -> KeyDef("hw_n9", 0x45, "N9")
            KeyEvent.KEYCODE_NUMPAD_MULTIPLY -> KeyDef("hw_nm", 0x41, "N*")
            KeyEvent.KEYCODE_NUMPAD_ADD -> KeyDef("hw_na", 0x46, "N+")
            KeyEvent.KEYCODE_NUMPAD_DOT -> KeyDef("hw_nd", 0x51, "N.")
            KeyEvent.KEYCODE_NUMPAD_SUBTRACT -> KeyDef("hw_ns", 0x42, "N-")
            KeyEvent.KEYCODE_NUMPAD_DIVIDE -> KeyDef("hw_nv", 0x40, "N/")
            KeyEvent.KEYCODE_NUMPAD_EQUALS -> KeyDef("hw_neq", 0x4A, "N=")
            KeyEvent.KEYCODE_NUMPAD_COMMA -> KeyDef("hw_ncm", 0x50, "N,")
            KeyEvent.KEYCODE_NUMPAD_ENTER -> KeyDef("hw_ne", 0x4E, "NENT")

            KeyEvent.KEYCODE_ENTER -> KeyDef("hw_ret", 0x1D, "RET")
            KeyEvent.KEYCODE_SPACE -> KeyDef("hw_spc", 0x35, "SPACE")
            KeyEvent.KEYCODE_ESCAPE -> KeyDef("hw_esc", 0x01, "ESC")
            KeyEvent.KEYCODE_TAB -> KeyDef("hw_tab", 0x10, "TAB")
            KeyEvent.KEYCODE_DEL -> KeyDef("hw_bs", 0x0F, "BS")
            KeyEvent.KEYCODE_FORWARD_DEL -> KeyDef("hw_del", 0x37, "DEL")
            KeyEvent.KEYCODE_INSERT -> KeyDef("hw_ins", 0x5E, "INS")
            KeyEvent.KEYCODE_MOVE_HOME -> KeyDef("hw_home", 0x36, "HOME")
            KeyEvent.KEYCODE_MOVE_END -> KeyDef("hw_hlp", 0x54, "HELP")
            KeyEvent.KEYCODE_PAGE_UP -> KeyDef("hw_rup", 0x38, "RUP")
            KeyEvent.KEYCODE_PAGE_DOWN -> KeyDef("hw_rdn", 0x39, "RDN")

            KeyEvent.KEYCODE_SHIFT_LEFT, KeyEvent.KEYCODE_SHIFT_RIGHT -> KeyDef("hw_sh", 0x70, "SHIFT")
            KeyEvent.KEYCODE_CTRL_LEFT, KeyEvent.KEYCODE_CTRL_RIGHT -> KeyDef("hw_ctl", 0x71, "CTRL")
            KeyEvent.KEYCODE_ALT_LEFT -> KeyDef("hw_opt1", 0x72, "OPT.1")
            KeyEvent.KEYCODE_ALT_RIGHT -> KeyDef("hw_opt2", 0x73, "OPT.2")

            KeyEvent.KEYCODE_MINUS -> KeyDef("hw_min", 0x0C, "-")
            KeyEvent.KEYCODE_EQUALS -> KeyDef("hw_hat", 0x0D, "^")
            KeyEvent.KEYCODE_LEFT_BRACKET -> KeyDef("hw_at", 0x1B, "@")
            KeyEvent.KEYCODE_RIGHT_BRACKET -> KeyDef("hw_lb", 0x1C, "[")
            KeyEvent.KEYCODE_BACKSLASH -> KeyDef("hw_rb", 0x29, "]")
            KeyEvent.KEYCODE_SEMICOLON -> KeyDef("hw_sc", 0x27, ";")
            KeyEvent.KEYCODE_APOSTROPHE -> KeyDef("hw_cl", 0x28, ":")
            KeyEvent.KEYCODE_COMMA -> KeyDef("hw_cm", 0x31, ",")
            KeyEvent.KEYCODE_PERIOD -> KeyDef("hw_pd", 0x32, ".")
            KeyEvent.KEYCODE_SLASH -> KeyDef("hw_sl", 0x33, "/")

            KeyEvent.KEYCODE_F1 -> KeyDef("hw_f1", 0x63, "F1")
            KeyEvent.KEYCODE_F2 -> KeyDef("hw_f2", 0x64, "F2")
            KeyEvent.KEYCODE_F3 -> KeyDef("hw_f3", 0x65, "F3")
            KeyEvent.KEYCODE_F4 -> KeyDef("hw_f4", 0x66, "F4")
            KeyEvent.KEYCODE_F5 -> KeyDef("hw_f5", 0x67, "F5")
            KeyEvent.KEYCODE_F6 -> KeyDef("hw_f6", 0x68, "F6")
            KeyEvent.KEYCODE_F7 -> KeyDef("hw_f7", 0x69, "F7")
            KeyEvent.KEYCODE_F8 -> KeyDef("hw_f8", 0x6A, "F8")
            KeyEvent.KEYCODE_F9 -> KeyDef("hw_f9", 0x6B, "F9")
            KeyEvent.KEYCODE_F10 -> KeyDef("hw_f10", 0x6C, "F10")
            KeyEvent.KEYCODE_F11, KeyEvent.KEYCODE_BREAK -> KeyDef("hw_brk", 0x61, "BREAK")
            KeyEvent.KEYCODE_F12 -> KeyDef("hw_cpy", 0x62, "COPY")
            KeyEvent.KEYCODE_CAPS_LOCK -> KeyDef("hw_caps", 0x5D, "CAPS", isToggle = true)
            KeyEvent.KEYCODE_SCROLL_LOCK -> KeyDef("hw_kana", 0x5A, "かな", isToggle = true)

            else -> null
        }
    }
}
