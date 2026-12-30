# X68K | Re

> 📖 **[日本語マニュアル](docs/manual_ja.md)** | **[English Manual](docs/manual_en.md)** | **[中文说明](docs/manual_zh.md)**

Android 向けの **2画面対応 Sharp X68000 エミュレータ**（クリーン構成・100% パーミッシブライセンス専用フォーク）です。  
Retroid Pocket Duo Lite などの Android 2画面携帯ゲーム機での快適なプレイを主眼に設計されています。

**Developer**: Retro-reing (`retro@nextwired.com`)  
**Version**: 1.0.0  
**Package**: `com.x68kre.clean` (`arm64-v8a` / C++20 / `minSdk 28` / `targetSdk 36`)  
**姉妹プロジェクト (Retro-reing Clean Series)**: [**NP2 KAI | Re** (PC-9801 / PC-9821)](https://github.com/Retro-reing/NP2-KAI-Re) | [**QUASI88 | Re** (NEC PC-8801)](https://github.com/Retro-reing/QUASI88-Re)

If you enjoy the **| Re** series, consider supporting ongoing development on Ko-fi!  
「| Re」シリーズを気に入っていただけましたら、Ko-fi からの応援がとても励みになります。

[![Support on Ko-fi](https://img.shields.io/badge/Ko--fi-Support%20Retro--reing-ff5c9a?style=for-the-badge&logo=ko-fi&logoColor=white)](https://ko-fi.com/retro_reing)
---

## 主な特徴 (Features)

- **100% パーミッシブライセンス構成**
  - BSD-3-Clause / MIT / Apache 2.0 / zlib / CC0-1.0 / SIL OFL 1.1 / Public Domain / 独自実装のみ。
  - GPL / LGPL / 非商用限定コードは一切含みません。詳細は [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES) および [LICENSE](LICENSE) を参照してください。
- **軽量・安定 60fps & 高音質オーディオ**
  - MC68000 専用軽量コア（ライブクロック切替: **10 / 16 / 25 / 33 MHz**、RAM: **1 / 2 / 4 / 8 / 12 MB**）
  - Audio-Driven Pacing + 4点 Hermite 補間 DRC + AAudio 低遅延出力（48kHz）
  - **サウンド・ウォーム**（低中域ウォームシェルフ + 4次 24dB/oct 3.6kHz ローパスフィルタ）
  - **モノラル (実機SP)**（実機内蔵 7cm スピーカー特性、ON/OFF 聴感音量均一化）
  - **FF**（2.0x 固定・BGM 等速再生）/ **SKIP**（無音・最速スキップ）
- **2画面・シェーダー対応**
  - 上画面: ゲームディスプレイ / 下画面: コントロールデッキ・X68000 キーボード・タッチパッド（上下画面入替対応）
  - OpenGL ES 3.0 シェーダー 10種（Nearest / Sharp Bilinear / Super-xBR 2-Pass / xBR-lv2 / Scale2x / Jinc2-Sharper / X68K CRT / CRT-Lottes / CRT-Easymode / LCD-Grid）＋詳細スライダーライブ調整
  - 日本語 / English / 简体中文 UI 切替
- **充実のメディア・入力・便利機能**
  - **FDD（2ドライブ）**: `.dim` / `.xdf` / `.d88` / `.88d` / `.dup` / `.hdm` / `.2hd` / `.img` / `.zip`（フォーマット済 USERDISK 作成機能あり）
  - **HDD（2スロット）**: SASI / SCSI 自動判別（`.hdf` / `.hds` / `.zip`、`X68SCSI1` + `scsiexrom` 検出時は CZ-6BS1 SCSI 自動切替）
  - **ドライブランプ**: FDD 未挿入=消灯 / 挿入済=緑点灯 / アクセス中=赤点灯、HDD アクセス中=赤点灯
  - **コントローラ（7モード）**: 2ボタン標準 / 6ボタン / **サイバースティック (CZ-8NJ2)** / **Pad: マウス** / テンキー＆ZX / カーソル＆Spc/Ret / テンキー＆Spc/Ret
    - サイバースティック: `L1=A` / `R1=B` / `L2=C` / `R2=D` / `○×△□=本体A〜D`。**2回目タップで左右アナログスティック入替**（既定: 右桿/左スロ ⇄ 入替: 左桿/右スロ）
    - 通常パッドモードでも右スティック＝マウス移動、R3＝左クリック、L3＝右クリック
  - **システムフォント差し替え**: 実機 CGROM ⇄ **BIZ UDGothic（SIL OFL 1.1）** ライブ切替（JIS 8区罫線・未収録領域は実機 CGROM を維持）
  - **ステートセーブ**: ROM 別 6 スロット（`<ROM名>_slot1..6.pxs`）、SAF 外部フォルダ対応、バージョン耐性コンテナ `X68KST01`（zlib + CRC32 + アトミック保存）
- **統一 5カテゴリ ボタンカラー設計**（X68K | Re / NP2 KAI | Re 共通）
  - Blue `#2563EB`: 排他の選択肢（ライブ反映・再起動不要）
  - Red `#DC2626` (`↻`): 変更時に確認・再起動が必要
  - Teal `#0D9488`: 都度の操作（ディスク選択 / Save・Load / 画面入替）
  - Slate `#475569`: 普段変えない設定（BIOS / 保存先 / ライセンス）
  - Purple `#7C3AED`⇄`#9333EA` (`⇄` 太枠): 2回押しで機能変化（サイバースティック左右入替）

---

## ROM・ゲームイメージについて (Important)

本リポジトリおよび配布 APK には、Sharp X68000 の **IPL ROM・CGROM・SCSI 拡張 ROM・ゲームイメージ等は一切同梱されていません**。  
正当に入手した以下のファイルを端末内の任意のフォルダに配置し、アプリ内の「BIOS / ROMフォルダを選択」から指定してください。

- 必須: `iplrom.dat`（または `iplromxv.dat` / `iplromco.dat` / `iplrom30.dat`）および `cgrom.dat`
- 任意（SCSI HDD 利用時）: `scsiexrom.dat`（`scsiexrom.bin` も認識）

---

## ビルド方法 (Build)

```powershell
# Android Studio JBR と Gradle 9.1.0 (NDK 28.2.13676358 / CMake 3.22.1) を使用
$env:JAVA_HOME = "C:\Program Files\Android\Android Studio\jbr"
gradle -p android assembleRelease
```

署名付きリリースビルドでは以下の環境変数を設定します（未設定時はデバッグ鍵へフォールバック）:
- `X68K_RE_KEYSTORE_PATH`
- `X68K_RE_KEYSTORE_PASSWORD`
- `X68K_RE_KEY_ALIAS`
- `X68K_RE_KEY_PASSWORD`

---

## English Overview

**X68K | Re** is a clean, permissive-licensed, dual-screen Sharp X68000 emulator for Android handhelds (`arm64-v8a`, C++20, `minSdk 28`). It features 10–33 MHz live CPU clock switching, 1–12 MB RAM, OpenGL ES 3.0 shaders (10 filters), low-latency AAudio output with DRC / Warm Sound / Mono speaker DSP, Cyber Stick (with 2-press stick swap), dedicated Pad Mouse mode, live BIZ UDGothic CGROM font overlay (SIL OFL 1.1), FDD/SASI/SCSI HDD support, and version-resilient per-ROM savestates (`X68KST01`).

No copyrighted ROMs or disk images are bundled.

---

## 関連プロジェクト (Related Projects)

- [**NP2 KAI | Re**](https://github.com/Retro-reing/NP2-KAI-Re) — Android 向け 2画面対応 NEC PC-9801 / PC-9821 エミュレータ
- [**QUASI88 | Re**](https://github.com/Retro-reing/QUASI88-Re) — Android 向け 2画面対応 NEC PC-8801 エミュレータ（100% パーミッシブライセンス構成）

---

## ライセンス (License)

- 独自開発部分: [LICENSE](LICENSE) を参照（個人・非商用利用は公式 GitHub Releases からの直接ダウンロードに限り無料。メーカー・販売者向け商用同梱ライセンス条項あり）
- サードパーティ製コンポーネント: [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES) および `android/app/src/main/assets/fonts/BIZUDGothic_OFL.txt`
