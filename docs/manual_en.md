# X68K | Re — User Manual

> 🌐 **Language:** [日本語](manual_ja.md) | **English** | [简体中文](manual_zh.md)

This manual explains the initial setup, basic controls, and settings for **X68K | Re** (`com.x68kre.clean`), a dual-screen Sharp X68000 emulator for Android.

---

## 1. Overview

**X68K | Re** is a lightweight, dual-screen-ready emulator designed to play Sharp X68000 software comfortably on Android devices.

- Optimized for **dual-screen Android handhelds** such as the Retroid Pocket Duo Lite: the top screen shows the game display, while the bottom screen hosts the keyboard, touchpad, and settings.
- On standard **single-screen Android devices**, the screen splits vertically to provide the same control interface (landscape orientation only).

> **Important Notice (No ROMs or Disk Images Included)**  
> This app does **not** include any Sharp X68000 **ROMs (BIOS)** or game/OS disk images. You must provide your own legally obtained files on your device and select them from inside the app.

---

## 2. Key Features

- **Dual-Screen & Single-Screen Split Support**
  - On dual-screen devices, the secondary display is detected automatically and hosts the control screen. You can swap the top and bottom screens at any time.
  - On single-screen devices, the layout splits top/bottom and the lower panel can be shown or hidden as needed.
- **2 Floppy Disk Drives (FDD)**
  - Supports `.dim` / `.xdf` / `.d88` / `.88d` / `.dup` / `.hdm` / `.2hd` / `.img` / `.zip`.
  - Can create blank formatted 2HD disks (`USERDISK1.xdf`, etc., approx. 1.2 MB) directly from the app.
- **2 Hard Disk Slots (HDD — Auto SASI / SCSI Detection)**
  - Supports `.hdf` / `.hds` / `.zip`.
  - If an image starts with the `X68SCSI1` header and `scsiexrom.dat` (or `scsiexrom.bin`) is present in your BIOS folder, SCSI (CZ-6BS1) mode is enabled automatically.
- **Live CPU Clock Switching & RAM Selection**
  - CPU Clock: `10 / 16 / 25 / 33 MHz` (switches live without rebooting).
  - RAM Size: `1 / 2 / 4 / 8 / 12 MB` (prompts for confirmation and reboots automatically).
- **Low-Latency Audio, Voicing & Speed Controls**
  - 48 kHz AAudio output with smooth audio-driven pacing.
  - **Warm Sound**: Adds low-mid body (360 Hz shelf) and a 4th-order 3.6 kHz low-pass filter for a warm analog character.
  - **Mono (X68K SP)**: Recreates the tonal curve of the real X68000's built-in 7 cm mono speaker.
  - **FF (Fast Forward)**: Runs at fixed **2x speed** while keeping BGM pitch and tempo at 1x.
  - **SKIP**: Muted **max-speed** skip.
- **10 OpenGL ES 3.0 Shader Filters with Live Sliders**
  - Includes pixel-art upscalers (Super-xBR / xBR-lv2 / Scale2x), CRT simulations, and an LCD grid, with real-time slider adjustments for scanlines, curvature, and more.
- **Flexible Input Options**
  - **7 physical gamepad modes** (including the Cyber Stick CZ-8NJ2 with 2-press left/right stick swap, and a dedicated `Pad: Mouse` mode).
  - **Touchpad** (emulates the X68000 mouse).
  - **Full 6-row X68000 software keyboard** (with `CAPS` and `かな` lock LEDs).
  - **USB / Bluetooth hardware keyboard** support.
- **Live System Font Overlay**
  - Switch live without rebooting between the original CGROM font and **BIZ UDGothic (SIL OFL 1.1)** (JIS Ku 8 box-drawing characters and uncovered ranges keep the original CGROM).
- **Per-ROM Savestates (6 Slots)**
  - Manage 6 savestate slots per game/disk (`<ROM name>_slot1..6.pxs`).
  - Green indicator lamps show which slots contain data, and saves can be stored in an external folder via SAF.
- **Trilingual UI & Unified Color-Coded Buttons**
  - Switch instantly between **日本語 / English / 简体中文**.
  - A 5-category button color system makes button roles clear and helps prevent accidental reboots.
- **Automatic Folder Path Persistence**
  - Remembers your chosen BIOS folder, state save folder, and recent media folder in `x68kre_clean_paths.json` for easy restoration.

---

## 3. System Requirements & Required Files

### System Requirements

| Item | Requirement |
| :--- | :--- |
| **OS** | Android 9.0 (API 28) or higher |
| **CPU / ABI** | `arm64-v8a` (64-bit ARM) |
| **Graphics** | OpenGL ES 3.0-compatible GPU |
| **Orientation** | Landscape (`sensorLandscape`) |

### Required ROM (BIOS) Files

Place the following files in any folder on your device and select that folder from within the app.  
The app automatically searches **the selected folder and up to 2 subfolder levels deep**.

| File Type | Required / Optional | Recognized File Names | Notes |
| :--- | :--- | :--- | :--- |
| **IPL ROM** | **Required** (any 1) | `iplrom.dat` / `iplromxv.dat` / `iplromco.dat` / `iplrom30.dat` / `rh-ix0897cezz.ic12` | Auto-selection priority when multiple exist: `rh-ix0897cezz.ic12` → `iplrom.dat` → `iplromxv.dat` → `iplromco.dat` → `iplrom30.dat` |
| **CGROM** | **Required** | `cgrom.dat` (or `cgrom.tmp`) | If `cgrom.dat` is absent, `cgrom.tmp` is imported as `cgrom.dat` |
| **SCSI Expansion ROM** | Optional (for SCSI HDDs) | `scsiexrom.dat` or `scsiexrom.bin` | Place in the same BIOS folder to automatically enable SCSI (`X68SCSI1`) HDD booting |

> **Note:** ZIP-compressed ROM files are **not** extracted automatically. Extract them before placing them in the folder.

### Supported Disk Image Formats

| Drive Type | Supported Extensions | Notes |
| :--- | :--- | :--- |
| **FDD (Floppy)** | `.dim` / `.xdf` / `.d88` / `.88d` / `.dup` / `.hdm` / `.2hd` / `.img` / `.zip` | When selecting a `.zip`, the first supported FDD image found inside is extracted and loaded automatically |
| **HDD (Hard Disk)** | `.hdf` / `.hds` / `.zip` | When selecting a `.zip`, the first `.hdf` / `.hds` file found inside is extracted and loaded automatically |

---

## 4. Quick Start (Install to Boot)

1. **Install and Launch the App**
   - Download the latest APK (e.g., `X68K-Re-v1.0.0.apk`) from the GitHub Releases page, install it on your device, and launch it.
   - On first launch, the top screen displays a notice because no BIOS ROMs are configured yet.

2. **Select Your BIOS / ROM Folder**
   - Open the **`DISK / Settings`** tab on the bottom screen (or bottom half on a single-screen device).
   - Scroll to **`Controller / BIOS & ROM`** and tap **`Select BIOS / ROM Folder (iplrom.dat / cgrom.dat)`**.
   - Choose the folder containing your ROM files and grant access permission.
   - Once loaded, a red-bordered **`✓ BIOS Loaded`** badge appears and the X68000 boots automatically.

3. **Load a Game or OS Disk**
   - **Floppy Disk (FDD)**
     - Under **`Drives (FDD / SASI HDD)`**, tap **`Select FDD 0`** to choose a disk image (for 2-disk games, also load disk 2 into **`Select FDD 1`**).
     - If it does not boot automatically, tap **`↻ Reset`** under Quick Actions.
   - **Hard Disk (HDD)**
     - Tap **`Select HDD 0`** and choose an `.hdf` / `.hds` / `.zip` file.
     - If **both FDD 0 and FDD 1 are empty** when mounting HDD 0, the system resets automatically and boots from the HDD (SASI ⇄ SCSI bus switches also trigger an automatic reboot).
     - If a floppy disk is already inserted, tap **`Eject`** on the FDD first, then tap **`↻ Reset`**.

4. **Choose Your Controls and Play**
   - Pick a controller mode under **`Controller / BIOS & ROM`**, and switch to the **`Keyboard`** or **`Touchpad`** tabs whenever needed.

---

## 5. Basic Controls & UI Guide

### Screen Layout

| Area | Contents |
| :--- | :--- |
| **Main Screen (Top)** | X68000 display. A compact semi-transparent HUD in the top-right corner shows (left to right): **speed multiplier** (only while FF/SKIP is active), **3 drive LED lamps** (FDD 0 / FDD 1 / HDD), and a **blue keyboard icon button** (re-shows the bottom screen on dual-screen devices, or toggles the lower panel on single-screen devices). |
| **Secondary Top Bar (Dual-Screen)** | Left to right: **3 drive LED lamps**, **active filter name** (or speed multiplier during FF/SKIP), **`Keyboard` / `Touchpad` / `DISK / Settings` tabs**, and **clock & battery level** on the right (`⚡` when charging; colored green/yellow/red by level). |
| **Lower Panel Top Bar (Single-Screen)** | **`Keyboard` / `Touchpad` / `DISK / Settings` tabs**. |

### Drive Lamp Indicators (3 LEDs)

| Lamp Position | Off | Green | Red |
| :--- | :--- | :--- | :--- |
| **Left (FDD 0)** | Empty | Disk inserted (idle) | Accessing |
| **Center (FDD 1)** | Empty | Disk inserted (idle) | Accessing |
| **Right (HDD 0 & 1)** | Not connected / idle | *(Unused)* | Accessing |

### Button Color Coding (5 Categories)

Buttons across the app follow a unified color scheme to make actions obvious and help prevent accidental reboots.

| Color | Meaning | Examples |
| :--- | :--- | :--- |
| **Blue** (`#2563EB`) | Mutually exclusive live options (no reboot required) | Shader filters, aspect ratios, CPU clock, audio voicing, UD font, standard pad modes, UI language |
| **Red** (`#DC2626` / `↻`) | Requires confirmation & reboot / Reset action | RAM size (`↻RAM`), `↻ Reset` *(also highlights active Pause / SKIP; active FF is amber)* |
| **Teal** (`#0D9488`) | Per-session actions | FDD / HDD select, Save / Load, Swap Screens, Create USERDISK *(Eject uses subdued gray)* |
| **Slate Gray** (`#475569`) | Infrequent environment/config settings | BIOS folder picker, state save folder picker, Display Details toggle, Licenses / Credits |
| **Purple, Thick Border** (`#7C3AED` / `#9333EA` / `⇄`) | Two-press toggle (changes function on 2nd tap) | `Cyber Stick⇄` (tap again to swap left/right analog sticks) |

### `Keyboard` Tab (Software Keyboard)

Recreates the primary X68000 layout across 6 rows (`BREAK`, `COPY`, `F1–F10`, `R.UP`, `R.DN`, `INS`, `DEL`, `HOME`, `CLR`, `UNDO`, `ESC`, `HELP`, `OPT.1`, `OPT.2`, `XF1`, `XF2`, `CAPS`, `かな`, arrow keys, and more).

- **Multi-Touch Support**: Press multiple keys simultaneously or slide across keys.
- **Sticky Modifiers (on by default)**: Tapping `SHIFT`, `CTRL`, `OPT.1`, or `OPT.2` latches it on (highlighted amber) until the next key is pressed (tap again to cancel).
- **Lock Keys (with LEDs)**: `CAPS` and `かな` toggle on/off on each tap and light up the red LED in the key's top-right corner when active.
- Haptic feedback on key press is enabled by default.

### `Touchpad` Tab (X68000 Mouse)

| Gesture / Control | Action |
| :--- | :--- |
| Drag on pad surface | Move mouse cursor |
| Short single-finger tap | Left click |
| Short two-finger tap | Right click |
| Bottom **`LEFT CLICK`** button | Left mouse button (supports hold & drag) |
| Bottom **`RIGHT CLICK`** button | Right mouse button (supports hold & drag) |
| Top-right **`Sens: Low / Med / High`** | Cycles cursor sensitivity through 3 levels (default: **Med**) |

### Physical Gamepad Modes (7 Modes)

Switch between 7 modes under **`DISK / Settings` → `Controller / BIOS & ROM`**.

> **Common Mouse Shortcut**  
> In all **5 modes** other than `Cyber Stick⇄` and `Pad: Mouse`, the following mouse controls are always available during gameplay:  
> **Right Analog Stick**: Move cursor / **R3 (press right stick)**: Left click / **L3 (press left stick)**: Right click

| Mode Name | Direction / Sticks | Button Mapping |
| :--- | :--- | :--- |
| **`Pad: 2-Btn Standard`** *(default)* | D-Pad / L-Stick: Directions<br>R-Stick: Mouse move | **B / Y**: Button 1, **A / X**: Button 2<br>**L1**: Toggle FF (2x), **R1**: `SHIFT`<br>**START**: `RETURN` (+Pad Start), **SELECT**: `ESC` (+Pad Select)<br>**R3 / L3**: Mouse Left / Right click |
| **`Pad: 6-Button`** | D-Pad / L-Stick: Directions<br>R-Stick: Mouse move | **B**: B1, **A**: B2, **Y**: B3, **X**: B4<br>**L1**: B5, **R1**: B6<br>**START**: Start, **SELECT**: Select<br>**R3 / L3**: Mouse Left / Right click |
| **`Cyber Stick⇄`** (CZ-8NJ2) | **Default `[R-Stk/L-Thr]`**: R-Stick = Flight stick (X/Y), L-Stick Y = Throttle<br>**Swapped `[L-Stk/R-Thr]`** *(tap again)*: L-Stick = Flight stick (X/Y), R-Stick Y = Throttle | **L1**: Trigger A, **R1**: Trigger B<br>**L2**: Throttle C, **R2**: Throttle D<br>**A(○)**: Base A', **B(×)**: Base B', **X(△)**: Base C, **Y(□)**: Base D<br>**D-Pad Up / L3**: E1, **D-Pad Down / R3**: E2<br>**START**: START, **SELECT**: SELECT |
| **`Pad: Mouse`** | L / R Stick (whichever moves further) & D-Pad: Cursor move | **A(○) / R1 / R3**: Left click<br>**B(×) / L1 / L3**: Right click<br>**X / R2**: Slow (precision), **Y / L2**: Fast<br>**START**: `RETURN`, **SELECT**: `ESC` |
| **`Pad: Numpad + ZX`** | D-Pad / L-Stick: Numpad `8/2/4/6`<br>R-Stick: Mouse move | **A**: `Z`, **B**: `X`, **X**: `SPACE`, **Y**: `RETURN`<br>**L1**: Toggle FF, **R1**: `SHIFT`, **START**: `RETURN`, **SELECT**: `ESC` |
| **`Pad: Cursor + Spc/Ret`** | D-Pad / L-Stick: Cursor `↑↓←→`<br>R-Stick: Mouse move | **A**: `SPACE`, **B**: `RETURN`, **X**: `ESC`, **Y**: `SHIFT`<br>**L1**: Toggle FF, **R1**: `SHIFT`, **START**: `RETURN`, **SELECT**: `ESC` |
| **`Pad: Numpad + Spc/Ret`** | D-Pad / L-Stick: Numpad `8/2/4/6`<br>R-Stick: Mouse move | **A**: `SPACE`, **B**: `RETURN`, **X**: `Z`, **Y**: `X`<br>**L1**: Toggle FF, **R1**: `SHIFT`, **START**: `RETURN`, **SELECT**: `ESC` |

### USB / Bluetooth Hardware Keyboards

Alphanumeric keys, symbols, numpad keys, `F1–F10`, arrow keys, `Enter`, `Space`, `ESC`, `Tab`, `BackSpace`, `Delete`, `Insert`, `Home`, `Shift`, and `Ctrl` map directly to their X68000 equivalents. Special key mappings are listed below:

| Hardware Keyboard | X68000 Key |
| :--- | :--- |
| `F11` / `Break` | `BREAK` |
| `F12` | `COPY` |
| `Left Alt` | `OPT.1` |
| `Right Alt` | `OPT.2` |
| `End` | `HELP` |
| `Page Up` | `R.UP` |
| `Page Down` | `R.DN` |
| `CapsLock` | `CAPS` (toggle) |
| `ScrollLock` | `かな` (toggle) |

---

## 6. Settings Reference (`DISK / Settings` Tab)

### ① Quick Actions / State Save

| Item | Default | Description |
| :--- | :--- | :--- |
| **`Pause` / `Resume`** | — | Pauses or resumes emulation (turns red while paused). |
| **`FF`** | OFF | Runs at **2x speed** with 1x BGM pitch/tempo (amber while active). |
| **`SKIP`** | OFF | Muted **max-speed** skip (red while active). |
| **`↻ Reset`** | — | Hard-resets the X68000 (keeps inserted disks mounted). |
| **`Swap Screens`** | — | Swaps the game screen and control screen on dual-screen devices. |
| **`Mono (X68K SP)`** | OFF | Recreates the real X68000's built-in 7 cm mono speaker curve with matched perceived loudness. |
| **`Warm Sound`** | ON | Adds low-mid warmth and a 4th-order 3.6 kHz low-pass filter for a warm analog tone. |
| **`Save1–6` / `Load1–6`** | — | Saves or loads the current state after a confirmation prompt. A **green lamp** indicates saved data exists, and the matching `Load` button highlights green.<br>Target ROM name is determined in priority order **`HDD 0` → `FDD 0` → `HDD 1` → `FDD 1`**, saved as `<ROM name>_slot1..6.pxs`. |
| **`Select State Save Folder`** | App default | Saves/shares savestates in an external folder (such as your ROM folder). Tap **`Default`** to return to the app's default folder. |

### ② Drives (FDD / SASI HDD)

| Item | Description |
| :--- | :--- |
| **`Select FDD 0` / `FDD 1` & `Eject`** | Mounts or ejects floppy disk images (`.dim` / `.xdf` / `.d88` / `.88d` / `.dup` / `.hdm` / `.2hd` / `.img` / `.zip`). |
| **`Select HDD 0` / `HDD 1` & `Eject`** | Mounts or unmounts hard disk images (`.hdf` / `.hds` / `.zip`). Buttons are labeled `SASI`, but images with an `X68SCSI1` header automatically switch to SCSI mode when `scsiexrom.dat` (or `.bin`) is present. |
| **`Create USERDISK`** | Creates a new blank Human68k-compatible formatted 2HD disk (`USERDISK1.xdf`, `USERDISK2.xdf`, etc., approx. 1.2 MB) in a folder of your choice. |

### ③ Upscaling / Shader Filters

**10 Shader Filters** (Default: **`Super-xBR 2-Pass (Hi-Res)`**)

| Filter Name | Description |
| :--- | :--- |
| **`Nearest (Pixel)`** | Crisp raw pixels with no interpolation |
| **`Sharp Bilinear`** | Integer prescale with minimal blur |
| **`Super-xBR 2-Pass (Hi-Res)`** *(default)* | 2-pass diagonal interpolation & edge enhancement |
| **`xBR-lv2 (Hi-Res)`** | 5×5 edge-directed hi-res scaling |
| **`Scale2x / EPX`** | 2× pixel-art edge interpolation |
| **`Jinc2-Sharper`** | High-quality Windowed-Sinc upscale (great for text/CG) |
| **`X68K CRT (Gamma)`** | Sharp CRT with EOTF/OETF gamma correction |
| **`CRT-Lottes`** | Gaussian scanlines, aperture grille & curvature |
| **`CRT-Easymode`** | Readable, sharp PC-monitor-style CRT |
| **`LCD-Grid`** | Handheld-style RGB subpixel grid |

**4 Aspect Ratio Modes** (Default: **`4:3 (CRT)`**)

| Mode | Description |
| :--- | :--- |
| **`4:3 (CRT)`** *(default)* | Standard 4:3 CRT proportions |
| **`16:9`** | Widescreen 16:9 display |
| **`Integer`** | Integer-multiple scaling from native resolution |
| **`Stretch`** | Stretches image to fill the entire display area |

**`Display Details ▼`** (collapsible — all changes apply live)

| Item | Range | Default | Description |
| :--- | :--- | :--- | :--- |
| **`Scanline Strength`** | 0–100% | 0% (OFF) | Intensity of horizontal scanlines |
| **`Mask / Grid`** | 0–100% | 10% (CRT reset: 35%, LCD: 50%) | Strength of CRT shadow mask or LCD grid |
| **`Sharpness`** | 0–100% | 65% | Edge sharpness |
| **`Curvature`** | 0.00–0.30 | 0.00 | Subtle CRT corner rounding / screen curve |
| **`Vignette`** | 0–100% | 8% (CRT reset: 12%) | Edge darkening around screen corners |
| **`Chromatic Aberration`** | 0.0–4.0px | 0.2px (CRT reset: 0.4px, LCD: 0.0px) | Subtle RGB color-fringe effect |
| **`Smoothstep`** | ON / OFF | ON | Smoothstep interpolation smoothing |
| **`256-line Scanlines`** | ON / OFF | OFF | Toggles 256-line scanline cadence |
| **`Reset Sliders to Default`** | Button | — | Restores defaults suited to the active filter |
| **`All Effects OFF`** | Button | — | Resets scanlines, mask, curvature, vignette, and aberration to 0 |

### ④ X68000 Hardware Settings

| Item | Options / Default | Reboot | Description |
| :--- | :--- | :--- | :--- |
| **CPU Clock** | `10MHz` *(default)* / `16MHz` / `25MHz` / `33MHz` | No (live) | Changes the X68000 CPU clock speed on the fly. |
| **RAM Size** | `1MB` / `2MB` / `4MB` / `8MB` / `12MB` *(default)* | **Yes (confirms & reboots)** | Changes main system memory size. |
| **System Font** | `Original CGROM` *(default)* / `UD Font (BIZ UD)` | No (live) | Live-overlays BIZ UDGothic (SIL OFL 1.1) text glyphs. |

### ⑤ Controller / BIOS & ROM

| Item | Description |
| :--- | :--- |
| **Controller Mode** | Switches among the 7 gamepad/mouse/Cyber Stick modes above. |
| **Hint Line** | Shows quick control instructions for the active mode. |
| **BIOS Status Badge** | Displays **`✓ BIOS Loaded`** (red border) or **`· BIOS Not Loaded (IPL + CGROM required)`**. |
| **ROM / BIOS Source** | Shows detection status for `IPL` / `CGROM` and the configured BIOS folder path. |
| **`Select BIOS / ROM Folder`** | Picks your ROM folder, imports ROMs, and reboots. |

### ⑥ Language / Licenses

| Item | Description |
| :--- | :--- |
| **UI Language** | Switches instantly between `日本語` *(default)*, `English`, and `简体中文`. |
| **`Licenses / Credits`** | Displays the app software license and third-party copyright notices. |

---

## 7. FAQ & Troubleshooting

**Q1. The top screen says "X68000 BIOS ROMs are not configured." and won't boot.**  
The selected folder must contain both a required **IPL ROM** (`iplrom.dat`, etc.) and **CGROM** (`cgrom.dat`). If your ROMs are still inside a `.zip`, extract them first, then select the folder under **`DISK / Settings` → `Select BIOS / ROM Folder`**.

**Q2. My SCSI (`X68SCSI1`) HDD image will not boot.**  
SCSI HDD booting requires **`scsiexrom.dat`** (or **`scsiexrom.bin`**) in your BIOS folder. After adding it, re-select the BIOS folder or restart the app.

**Q3. I mounted an HDD image, but it doesn't boot from the HDD.**  
If a floppy disk is inserted in FDD 0 or FDD 1, the X68000 prioritizes booting from FDD. **`Eject`** the floppy disks and tap **`↻ Reset`**. (When both FDDs are empty, mounting HDD 0 resets automatically.)

**Q4. Mouse or Cyber Stick controls don't respond inside a game.**  
On real X68000 hardware, some games require switching input devices in-game (for example, *After Burner II* switches to Cyber Stick mode with **`OPT.1`** and back to Mouse mode with **`OPT.2`**). Try pressing `OPT.1` / `OPT.2` on the software keyboard and check the game's option menu.

**Q5. Pressing L1 on my gamepad suddenly triggers Fast Forward (FF).**  
In `Pad: 2-Btn Standard` and the 3 keyboard-mapped modes, `L1` toggles FF (2x speed). Switch to `Pad: 6-Button` or `Cyber Stick⇄` if you need `L1` as a standard game button.

**Q6. How do I hide the lower panel on a single-screen device to get a larger game view?**  
Tap the **blue keyboard icon button** in the top-right corner of the game screen to toggle the lower panel on or off.

**Q7. My savestates looked empty after switching games. Were they lost?**  
No. Savestates are stored **separately per ROM/disk** (`<ROM name>_slot1..6.pxs`). Loading the original game file brings back its green slot lamps. You can also store saves in a chosen external folder via **`Select State Save Folder`**.

**Q8. Changing RAM size restarted my game.**  
Changing RAM size modifies the emulated hardware configuration, so the app prompts for confirmation and performs a reboot (marked by the red `↻` buttons). Save your state beforehand if needed.

**Q9. Can I rotate the screen to portrait mode?**  
No. The app is designed for dual-screen and landscape handheld play and is locked to landscape (`sensorLandscape`).
