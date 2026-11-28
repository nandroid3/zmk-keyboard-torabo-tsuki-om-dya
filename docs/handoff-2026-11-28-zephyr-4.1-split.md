# 引き継ぎ: Zephyr 4.1 / DYA Studio 最新版への移行と、左側が入力できない問題

作成日: 2026-11-28

## 0. 要約

- 目的: torabo-tsuki LP (BMP Boost、BLE split、右 central + PAW3222 トラックボール) を、
  ZMK v0.3 (Zephyr 3.5) から `cormoran/zmk` `main+dya` (Zephyr 4.1) へ移行し、
  DYA Studio 最新版の機能を使えるようにする。
- 移行作業とビルドは完了している (`feat/zephyr-4.1-main-dya`、CI 成功)。
- 実機で解決済みの問題: 書き込みサイズ上限、PC が重くなる、左右のペアリング食い違い。
- **未解決: 完成版の右 central を書くと、右が左 peripheral に接続しにいかない。**
  機能を外した診断用の右では接続でき、左のキーも PC に入力できた。
  完成版の右に入っているどの機能が原因かを切り分けている最中 (§4)。

## 1. 利用者の条件

- 左右とも電池は外し、USB 給電だけで使う。ADC が数 mV と出るのは正常で、
  USB 給電中は non-lipo モジュールの低電圧シャットダウンは働かない。
- マクロ、コンボ、トラックボール設定は作り直してよいと了承済み。
- 書き込みは利用者が行う。PC で UF2 をブートローダーのドライブへコピーする。
  ブートローダーへは、CDC ACM の 1200 bps トリガーか BOOT ピンで入る。
- 利用者は Windows。シリアルログは Chrome の
  https://googlechromelabs.github.io/serial-terminal/ で 115200 bps で取得している。
  **1200 bps にするとブートローダーに入る**ので注意。

## 2. 作業環境の制約

- ローカルに west / Docker の ZMK ビルド環境はない。ビルドはすべて GitHub Actions。
  ブランチに push すると `zmkfirmware/zmk/.github/workflows/build-user-config.yml@main`
  が `build.yaml` の全成果物をビルドする。
- 成果物の取得: `gh run download <run-id> -D <dir>`。
  UF2 の書き込み範囲は、スクラッチパッドの `uf2info.py` 相当
  (UF2 ブロックヘッダの targetAddr を走査する Python) で確認してきた。
- 利用者へ渡すファイルは `C:\tmp\torabo-fw\` に置いている (§6)。

## 3. ブランチと構成

### 3.1 ブランチ

| ブランチ | 内容 |
| --- | --- |
| `main` | sekigon 版を元にしたキーレイアウト調整まで |
| `feat/runtime-macro-combo` | v0.3 (Zephyr 3.5) 構成。DYA Studio、runtime macro/combo 対応。**実機で動いていた最後の構成** |
| `feat/zephyr-4.1-main-dya` | 今回の移行。push 済み。PR は未作成 |
| `diag/split-log` | 一時的な診断用。`build.yaml` だけを差し替えている。原因が分かったら削除する |

### 3.2 `feat/zephyr-4.1-main-dya` の commit

```
e5bb6b3 docs: ブートローダーの大きさ上限と Bluetooth ペアリングのやり直しを書く
a3ebbc9 fix: code パーティションをブートローダーが受け付ける範囲に狭める
a2d8e9e fix: 右 central をブートローダーが受け付ける大きさに収める
8f73532 docs: Zephyr 4.1 / main+dya 移行の内容と書き込み手順を書く
79d9009 feat: DYA Studio 最新版の機能モジュールを追加する
05db735 fix: bmp_boost に ZMK_BOARD_COMPAT を宣言する
0136e32 feat: Zephyr 4.1 / cormoran/zmk main+dya へ移行する
```

変更内容の詳細は [dya-studio-zephyr-4.1-migration.md](./dya-studio-zephyr-4.1-migration.md)。
要点:

- `config/west.yml`: `cormoran/zmk` `main+dya` (`e5c9b69`)。Zephyr は app/west.yml の
  `zmkfirmware/zephyr v4.1.0+zmk-fixes`。DYA 用モジュールは各 main
  (default-layer だけ `codex/custom-rpc-rewrite`)。bmp-boost は `master` (ZMK v0.4 版)。
  すべて commit で固定。
- `Kconfig` (新規) と `zephyr/module.yml`: bmp_boost に `ZMK_BOARD_COMPAT` を宣言
  (v0.4 の CI のチェック対策)。
- `src/board.c`: Zephyr 4 の `INPUT_CALLBACK_DEFINE` (3引数) に合わせた。
- `snippets/dya-studio-central/dya-studio-central.conf`:
  - DYA Studio 開発者ガイド推奨のバッファとスタックの値。
  - 追加機能: fast-keymap、input-stream、module-physical-layout、runtime-tapdance、
    os-detection、default-layer、device-info、watchdog (`FREEZE_MONITOR_LOWPRIO_QUEUE=n`)。
  - サイズ縮小: `CONFIG_LTO=y`、`ISR_TABLES_LOCAL_DECLARATION=y`、`PRINTK=n`、
    `BOOT_BANNER=n`、`CBPRINTF_NANO=y`、`CBPRINTF_FP_SUPPORT=n`、
    `CBPRINTF_FULL_INTEGRAL=n`、`EXCEPTION_DEBUG=n`。
- `snippets/dya-studio-debug-unlocked`: kscan-diagnostics (`_SPLIT=n`) を追加。
- `torabo_tsuki_lp.dtsi`: `&code_partition` を 0x26000〜0x7C000 に狭めた (§5.1)。
- `torabo_tsuki_lp_right.overlay`: `&rtd` と、プレビュー用 `trackball_layout` ノード。
- behavior local ID は `SETTINGS_TABLE` のまま。DYA2 は CRC16 だが、切り替えると
  保存済みキーマップが読めなくなるため採用しない。

## 4. 未解決の問題: 完成版の右が左に接続しない

### 4.1 症状

- 右 `4_final_torabo_tsuki_lp_right_central.uf2` + 左 (完成版、またはログ版) の組み合わせで、
  左のキーが効かない。右のキーとトラックボールは効く。
- DYA Studio の Troubleshooting で、左の電池残量が「無効」と表示される。

### 4.2 動いた組み合わせ

右 `6_diaglog_right_central.uf2` + 左 `6_diaglog_left_peripheral.uf2` で、ペアリングと
暗号化が成功し、左の A/S/D/F が PC に入力できた (§4.4 のログ)。
**この後にファームウェアを書き替えても、左右は正しい鍵を保存済みのはず。**

### 4.3 動かなかった組み合わせ (鍵を保存した後)

右 `4_final_...right_central.uf2` + 左 `6_diaglog_left_peripheral.uf2`:

- 左のログで、接続が一度も成立していない。`Security changed` も、
  `split_svc_pos_state_ccc` (購読の登録) も出ない。
- 6 秒時点に `<err> zmk: Failed to start advertising (-120)` が出る。
  -120 = `EALREADY` で、すでに広告中という意味。
- キーを押すたびに `send_position_state_callback: Error notifying -128` が出る
  (-128 = `ENOTCONN`)。
- → **完成版の右が scan / 接続をしていない**と判断した。完成版の右はサイズ上限
  ぎりぎり (FLASH 98.8%) で、USB ログを入れられないため、右側のログは無い。

### 4.4 参考: 成功時の右のログ (要点)

```
start_scanning: Scanning successfully started
split_central_eir_found: Found the split service
split_central_connected: Connected: E7:DB:C8:E9:4:76 (random)
split_central_process_connection: Current security for connection: 1
transport_status_changed_cb: ... enabled 1, available 1, connections 2
split_central_subscribe: [SUBSCRIBED]   (battery / position / relay)
auth_pairing_accept: role 0, open? yes
security_changed: Security changed: E7:DB:C8:E9:4:76 (random) level 2
split_central_notify_func: [NOTIFICATION] ... → keycode 0x70004 (A) など
```

アドレス: 右 central の identity は `F0:C1:C6:1D:A0:26`、左 peripheral は `E7:DB:C8:E9:04:76`。

### 4.5 ログ版の右と完成版の右の違い (切り分けの対象)

ログ版の右 (`diag/split-log` の `diaglog_right_central`):

- snippet: `zmk-usb-logging split-central input-trackball input-listener dya-studio-central`
  - **`studio-rpc-usb-uart` を含まない**。この snippet は `-DZMK_BEHAVIORS_KEEP_ALL` と
    Studio 用 CDC ACM を追加する。
- cmake-args で次を無効にしている:
  `ZMK_STUDIO`、`ZMK_FAST_KEYMAP`、`ZMK_INPUT_STREAM_FEATURE`、
  `ZMK_PHYSICAL_LAYOUTS_FEATURE`、`ZMK_RUNTIME_TAPDANCE`、`ZMK_OS_DETECTION`、
  `ZMK_DEFAULT_LAYER`、`ZMK_DEVICE_INFO`、`ZMK_WATCHDOG`、`ZMK_RUNTIME_MACRO`、
  `ZMK_RUNTIME_COMBO`、`ZMK_BATTERY_HISTORY`。
  `PRINTK=y` と USB ログを有効にしている。
- LTO と custom-settings、runtime-input-processor、ble-management、settings-rpc は、
  ログ版でも有効。

### 4.6 実施中の切り分け (利用者の結果待ち)

`diag/split-log` の最新 commit `da90f0d` (run `46117458030`) で、完成版の右から機能を
外した4版を作り、`C:\tmp\torabo-fw\` に置いた。利用者に、上から順に右へ書き、
左のキーが効くかを確認するよう依頼している。

| ファイル | 外したもの | 終端 |
| --- | --- | --- |
| `8_bisect1_no_watchdog.uf2` | watchdog | 0x79900 |
| `8_bisect2_no_osdetect_defaultlayer.uf2` | os-detection、default-layer | 0x79400 |
| `8_bisect3_no_deviceinfo_battery_fastkeymap_stream_layout.uf2` | device-info、battery-history、fast-keymap、input-stream、physical-layout | 0x77500 |
| `8_bisect4_no_tapdance_macro_combo.uf2` | runtime-tapdance、macro、combo | 0x73b00 |

**どれも外していない機能**: `ZMK_STUDIO` 本体と `studio-rpc-usb-uart` snippet、
ble-management、settings-rpc、runtime-input-processor、LTO。4版とも効かなければ、
これらを次に疑う。

### 4.7 仮説と、確認済みのコード

DYA 版 ZMK の BLE split central は、次の条件がそろってから scan を始める
(`app/src/split/bluetooth/central.c`):

1. `settings_load()` の commit で、動的登録の `ble_central` ハンドラの
   `finish_init()` が呼ばれ、`settings_loaded = true` になる。
2. `split/central.c` の `select_first_available_transport()` が BLE transport を選び、
   `set_enabled(true)` を呼ぶ。そこから `start_scanning()` が走る。

Zephyr は commit を静的ハンドラ (`SETTINGS_STATIC_HANDLER_DEFINE`) に先に配り、
`settings_register()` で登録した `ble_central` には最後に配る。
**どれかのモジュールの commit 処理 (h_commit) が止まる、または長時間ブロックすると、
右は scan を始めない。** 右のキーは効くので kscan と keymap は動いている。

ほかの候補:

- watchdog の `ZMK_WATCHDOG_SPLIT_RELAY` (`ZMK_SPLIT` で既定 y)。左には watchdog が無い。
- os-detection の BLE 部分。`BT_GATT_AUTHORIZATION_CUSTOM` を使うが、
  `read_authorize` は常に true を返す (確認済み)。原因の可能性は低い。
- status-led モジュールは、`bt_connected` コールバックと system workqueue の中で
  `k_sleep` する。ログ版でも同じなので、単独の原因ではない。

### 4.8 次の手

1. 利用者から bisect の結果を受け取る。
2. 原因の機能が分かったら:
   - その機能の commit 処理や初期化が scan を止めていないかをソースで確認する
     (`/c/Users/MATSUS~1/AppData/Local/Temp/claude/.../scratchpad/up2/` に clone あり。
     ただし一時ディレクトリなので消えている可能性がある)。
   - 直せないなら、その機能を外す。サイズに余裕ができるので、ほかの機能は残せる。
3. 4版とも効かない場合:
   - `ZMK_STUDIO=n`、または `studio-rpc-usb-uart` を外した版を作る。
   - 完成版の右に USB ログを入れたいときは、追加機能を半分ほど外すとサイズに収まる
     (ログ版は 0x6F000 で収まっている)。

## 5. 解決済みの問題 (経緯)

### 5.1 右の UF2 が書き込めない

- 症状: コピー中にエラーになり、ブートローダー (USB ストレージ) から抜けない。
- 原因: BMP Boost のブートローダー (BLE Micro Pro 用、0xE0000〜) が受け付ける範囲が、
  code パーティション (〜0xD8000) より狭い。実測では、終端 0x76700 (v0.3) と
  0x7C700 は書けて、0x85400 は拒否された。正確な上限は不明。
- 対策: LTO などで約 42 KB 削って終端 0x7B000 にした。code パーティションを 0x7C000 までに
  狭め、超えたらリンクで失敗するようにした。**右 central の空きは約 4 KB しかない。**

### 5.2 USB 接続中に PC 全体が重くなる

- 症状: マウスが止まり、右の LED が 7 割ほど点灯したままになる。
- 原因: PC に残っていた v0.3 時代の Bluetooth ペアリング情報。GATT が変わったため、
  接続と切断を繰り返していた。status LED は接続のたびに点灯する。
- 確認: Windows の Bluetooth をオフにすると収まった。
- 対策: Windows で torabo-tsuki を削除し、ペアリングし直す (手順書 §5.2)。
- 途中で否定した仮説: トラックボールドライバ (外しても再現)、USB シリアル (外しても再現)。

### 5.3 左右がペアリングできない (鍵の食い違い)

- 右は settings reset で鍵を失い、左は古い鍵を保持していた。
  右の新規ペアリングを、左が `peer reason 0x3` (Authentication Requirements) で拒否した。
  Zephyr は、既存の鍵を認証なしのペアリングで上書きすることを既定で禁止している
  (`update_keys_check`)。
- 利用者が左に `settings_reset` を書いた後も、左の電池履歴 (`count=187`) と NVS が残っていた。
  **消去されていなかった。** 原因は不明 (書き込みの手順違いの可能性)。
- `7_diaglog_left_reset.uf2` (ログ付き `ZMK_SETTINGS_RESET_ON_START=y`) で、
  `Erasing settings flash partition`、`count=0`、`data wra: 0, 0` を確認してから
  ペアリングし直して解決した。
- 教訓: 片方だけを消去すると左右がつながらない。消去はログで確かめる。

## 6. `C:\tmp\torabo-fw\` のファイル

| ファイル | 内容 |
| --- | --- |
| `1_v03_right_central.uf2` / `1_v03_left_peripheral.uf2` | v0.3 構成 (`feat/runtime-macro-combo` を再ビルド)。元に戻す用 |
| `2_stage1_right_central.uf2` | Zephyr 4.1、機能追加前、LTO なし (終端 0x7C700) |
| `3_full_right_central.uf2` | サイズ縮小前の完成版。**書き込めない** (0x85400) |
| `4_final_*.uf2` | 現行の完成版 (右 central、右 debug、左 peripheral、settings reset) |
| `5_diaglog_*.uf2` | 初期のログ版。起動直後のログが流れてしまう |
| `6_diaglog_left_peripheral.uf2` / `6_diaglog_right_central.uf2` | ログ版。起動から 20 秒後に出力を始め、それまでのログはためておく |
| `7_diaglog_left_reset.uf2` | 左の消去用 (ログ付き)。**起動のたびに消去する**ので、使ったらすぐに通常版を書く |
| `8_bisect*.uf2` | §4.6 の切り分け版 (右用) |
| `diagA_*` / `diagB_*` | §5.2 の切り分けで使った版。もう不要 |

利用者の実機の状態 (最後に聞いた時点):

- 右: `8_bisect` の試験中。
- 左: `6_diaglog_left_peripheral.uf2`。
- 左右の鍵は保存済み。
- 右のキーマップは消えている。利用者が DYA Studio の「Save to file」で書き出した
  `keymap.json` があるはずなので、「Apply from file」で戻す。

## 7. 残りの作業

1. §4 の解決。
2. 完成版で左右がつながったら、利用者に次を案内する。
   - キーマップを戻す (S Layout を選んでから「Apply from file」)
   - Windows と Bluetooth でペアリングし直す
   - マクロ、コンボ、トラックボールの設定を入れ直す
3. [dya-studio-zephyr-4.1-migration.md](./dya-studio-zephyr-4.1-migration.md) に追記する。
   - §4 の原因と対処
   - 片方だけ消去すると左右がつながらないこと、消去をログで確かめる方法 (§5.3)
4. `diag/split-log` ブランチを削除する (ローカルとリモート)。
5. 実機で問題が無ければ、`feat/zephyr-4.1-main-dya` から `main` へ PR を作る。
   commit と PR の書式は、リポジトリの既存の commit (日本語、`feat:`/`fix:`/`docs:`) に合わせる。

## 8. 気を付けること

- 完成版の右に何かを足すと、すぐサイズ上限を超える。上限を超えるとリンクで失敗する。
- `CONFIG_ZMK_BEHAVIOR_LOCAL_ID_TYPE_CRC16` にしない (§3.2)。
- watchdog は、フリーズや fault を検出すると再起動する。
- 書き込み範囲は、UF2 の終端アドレスで確認する。`FLASH:` の数字だけでは分からない。
- 利用者に試験を頼むときは、保存データが消えるかどうかを必ず明記する。
