# 引き継ぎ: Zephyr 4.1 / DYA Studio 最新版への移行と、左側が入力できない問題

作成日: 2026-11-28

> **追記 (2026-11-28): §4 の問題は解決した。** 原因は追加した機能ではなく、
> settings の動的ハンドラ `ble_central` が起動中に消されることだった。
> `src/settings_early_init.c` で対処した。原因と対処は
> [dya-studio-zephyr-4.1-migration.md](./dya-studio-zephyr-4.1-migration.md) §3.7。
> T15 の後に右を書き替えるたびに失敗したのは、ログ版の右が壊れた名前で鍵を
> 保存していたため (同 §3.7 の「ログ版を作るときの注意」)。
> §4.5〜§4.8 の切り分け (機能の bisect) は、この2つが重なっていたので
> 結論につながらなかった。以下は当時の記録として残す。

## 0. 要約

- 目的: torabo-tsuki LP (BMP Boost、BLE split、右 central + PAW3222 トラックボール) を、
  ZMK v0.3 (Zephyr 3.5) から `cormoran/zmk` `main+dya` (Zephyr 4.1) へ移行し、
  DYA Studio 最新版の機能を使えるようにする。
- 移行作業とビルドは完了している (`feat/zephyr-4.1-main-dya`、CI 成功)。
- 実機で解決済みの問題: 書き込みサイズ上限、PC が重くなる、左右のペアリング食い違い。
- **未解決: 完成版の右 central を書くと、右が左 peripheral に接続しにいかない。**
  機能を外した診断用の右では接続でき、左のキーも PC に入力できた。
  完成版の右に入っているどの機能が原因かを切り分けている最中 (§4)。
- 実機で試した組み合わせと結果は §8、ログの抜粋と解釈は §9、サイズの記録は §10。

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

## 8. 検証したパターン (時系列)

「左」「右」は書き込んだファイル (§6)。特記が無ければ左右とも USB 給電で、電池なし。

| # | 右 | 左 | 保存データの状態 | 結果 |
| --- | --- | --- | --- | --- |
| T1 | `3_full_right_central` (終端 0x85400) | — | — | コピー中にエラー。再接続してもブートローダー (USB ストレージ) のまま |
| T2 | `2_stage1_right_central` (0x7C700) | — | v0.3 から引き継ぎ | 書き込めてキーボードとして認識された。USB 接続中、PC 全体が重い |
| T3 | `diagA_right_no_trackball` | — | 同上 | PC は重いまま。右の LED が約 7 割の時間点灯し、点灯中は PC のマウスが止まる |
| T4 | `diagB_right_no_usb_serial` | — | 同上 | T3 と同じ |
| T5 | `2_stage1` | — | 同上。**Windows の Bluetooth をオフ** | PC は重くならない。LED も点きっぱなしにならない → §5.2 の原因が確定 |
| T6 | `4_final_right_central` | `4_final_left_peripheral` | 右だけ BT_CLR (ホストの profile) を実行 | 書き込みは成功し、PC も重くならない。右のキーとトラックボールは効く。**左は効かない** |
| T7 | 同上 | 同上 | 同上 | 左の LED は起動時に1回点滅した後、消えたまま。DYA Studio の Troubleshooting では左の電池残量が「無効」 |
| T8 | `2_stage1` | `4_final_left` | 同上 | 左は効かない。※ 左に古い鍵が残っていたので、結論は出せない |
| T9 | `4_final_right` | 左に `4_final_settings_reset` → `4_final_left` | 利用者の報告では左をリセット。**実際には消えていなかった** (T12 で判明) | 左は効かない。左の LED: 短く1回点灯 → 消灯 → 約1秒点灯 → 消灯。利用者は「以前動いていたファームウェアに戻しても、左だけ効かない」とも報告 (左右どちらを戻したかは不明) |
| T10 | 右に `settings_reset` → `4_final_right` | 左に `settings_reset` → `4_final_left` | 右は消去できた。左は消えていなかった (T12) | 左は効かない。左の LED: 起動直後に一瞬点灯 → 消灯 → 約 0.5 秒点灯 → 消灯 |
| T11 | `5_diaglog_right` | `5_diaglog_left` | T10 の状態 | 左は効かない。起動直後のログが流れて欠けた (§9.1) |
| T12 | `6_diaglog_right` | `6_diaglog_left` | T10 の状態 | 左は効かない。右が接続して購読までしたが、**左がペアリングを `0x3` で拒否**。左に電池履歴 187 件が残っていた → 左は消去されていなかった (§9.2) |
| T13 | (右は電源オフ) | `7_diaglog_left_reset` | 左を消去 | 消去を確認。`Erasing settings flash partition`、`count=0`、`data wra: 0, 0` (§9.3) |
| T14 | `4_final_right` | `4_final_left` | 左右とも鍵なし | 左は効かない。ログなし |
| T15 | `6_diaglog_right` | `6_diaglog_left` | 消去なしで T14 の続き | **成功。** ペアリングと暗号化ができ、左の A/S/D/F が PC に入力された (§9.4) |
| T16 | `4_final_right` | `4_final_left` | T15 で左右が鍵を保存済み | 左は効かない |
| T17 | `4_final_right` | `6_diaglog_left` | 同上 | 左は効かない。**右が接続しにこない** (§9.5) |
| T18 | `8_bisect1`〜`8_bisect4` を順に | `6_diaglog_left` | 同上 | **結果待ち** (§4.6) |

読み取り:

- T14 から T15 の間に消去はしていない。T15 の起動時、左の NVS は `data wra: 0, 34` で、
  T14 のときに少しだけ書き込まれていたが、T15 では新規にペアリングしている
  (`auth_pairing_accept` が出ている)。つまり T14 では、そもそもペアリングまで進んで
  いなかったと考えられる。T14 の失敗も「完成版の右が接続しない」で説明できる。
- T15 → T16 → T17 は、鍵を保存したまま右のファームウェアだけを替えている。
  右が完成版のときだけ失敗するので、原因は完成版の右にある。
- T6〜T10 の失敗には、鍵の食い違い (§5.3) と完成版の右の問題 (§4) が重なっていた
  可能性がある。

## 9. 動作ログの詳細

ログは利用者がシリアルターミナルからコピーしたもの。関係する行だけを抜粋した。
時刻は左右で別々 (それぞれの起動からの経過時間)。

### 9.1 T11 (`5_diaglog`、起動直後が欠けた)

左:

```
[00:00:00.008,087] <inf> bt_hci_core: No ID address. App must call settings_load()
[00:00:00.008,117] <inf> zmk_battery_history: Initializ[00:00:37.383,605] ...   ← ここで途切れた
[00:00:47.820,465] <dbg> zmk: send_position_state_callback: Error notifying -128
[00:00:47.821,197] <dbg> zmk_battery_non_lipo: non_lipo_sample_fetch: ADC raw 4 ~ 3 mV
[00:00:47.821,228] <wrn> zmk_battery_non_lipo: Battery voltage (3mv) below critical threshold (900mv) but USB power detected, staying on
```

右: 起動直後が `bt_hci_core:` で途切れた。その後 60 秒間、split 関連のログは無く、
`split_power_mgmt: power_mode_transition: USB power detected, staying in active mode`
だけが5秒ごとに出ていた。

→ ログのバッファ不足。T12 以降は `LOG_BUFFER_SIZE=32768` と
`LOG_PROCESS_THREAD_STARTUP_DELAY_MS=20000` を付けた。

### 9.2 T12 (`6_diaglog`、ペアリング拒否)

左:

```
[00:00:00.006,103] <inf> fs_nvs: alloc wra: 2, e60
[00:00:00.006,134] <inf> fs_nvs: data wra: 2, 100
[00:00:00.764,831] <inf> zmk_battery_history: Battery history loaded: count=187, head=0
[00:00:01.209,808] <wrn> zmk: Failed to set BAS GATT battery level (err -11)
[00:00:03.761,047] <inf> bt_hci_core: Identity: E7:DB:C8:E9:04:76 (random)
[00:00:04.330,383] <inf> bas: BAS Notifications enabled
[00:00:05.332,580] <err> zmk: Security failed: F0:C1:C6:1D:A0:26 (random) level 1 err 4
[00:00:05.568,420] <err> zmk: Security failed: F0:C1:C6:1D:A0:26 (random) level 1 err 4
[00:00:05.898,468] <err> zmk: Security failed: F0:C1:C6:1D:A0:26 (random) level 1 err 4
[00:01:12.477,539] <wrn> bt_gatt: Link is not encrypted
[00:01:12.477,539] <dbg> zmk: send_position_state_callback: Error notifying -128
```

右:

```
[0:0:0.574,218] <dbg> zmk: ble_profiles_handle_set: Setting BLE value peripheral_addresses/0
[0:0:4.324,951] <inf> bt_hci_core: Identity: F0:C1:C6:1D:A0:26 (random)
[0:0:4.326,141] <dbg> zmk: start_scanning: Scanning successfully started
[0:0:22.328,765] <dbg> zmk: split_central_device_found: [DEVICE]: E7:DB:C8:E9:4:76 (random), AD evt type 1, AD data len 0, RSSI -61
[0:0:22.328,796] <dbg> zmk: split_central_eir_found: Found the split service
[0:0:22.328,826] <dbg> zmk: zmk_ble_put_peripheral_addr: Found existing peripheral address in slot 0
[0:0:22.332,824] <dbg> zmk: split_central_connected: Connected: E7:DB:C8:E9:4:76 (random)
[0:0:22.332,855] <dbg> zmk: split_central_process_connection: Current security for connection: 1
[0:0:23.849,426] <err> bt_smp: pairing failed (peer reason 0x3)
[0:0:23.856,872] <err> zmk: Security failed: E7:DB:C8:E9:4:76 (random) level 1 err 4
[0:0:23.909,210] <dbg> zmk: split_central_subscribe: [SUBSCRIBED]          (battery)
[0:0:23.984,191] <dbg> zmk: split_central_subscribe: [SUBSCRIBED]          (position)
[0:0:24.44,189] <dbg> zmk: split_central_subscribe: [SUBSCRIBED]           (relay event)
[0:0:24.81,481] <err> bt_smp: pairing failed (peer reason 0x3)
[0:0:24.88,714] <dbg> zmk: split_central_notify_func: [UNSUBSCRIBED]
[0:0:24.411,499] <err> bt_smp: pairing failed (peer reason 0x3)
[0:0:24.418,670] <dbg> zmk: split_central_security_changed: Skipping updating the physical layout for peripheral with security error
```

解釈:

- 左の `AD evt type 1` は directed advertising。左は保存済みの鍵の相手 (右) に向けて
  広告している。
- `peer reason 0x3` は SMP の Authentication Requirements。
- Zephyr 4.1 の `smp.c` で、peripheral 側がペアリング要求に 0x3 を返す経路は、
  `update_keys_check()` の失敗 (既存の鍵の上書き禁止)、`remote_sec_level_reachable()`、
  SC_PAIR_ONLY なのに SC フラグが無い場合、アプリの `pairing_accept` の拒否。
- 左右とも `BT_SMP_SC_PAIR_ONLY=y`、`BT_SMP_ENFORCE_MITM=y`、`BT_SMP_APP_PAIRING_ACCEPT=y`。
  v0.3 も同じ値で動いていたので、設定値の違いは原因ではない。
- ZMK の `auth_pairing_accept` は v0.3 と同じで、拒否するときは `PAIR_NOT_ALLOWED` を返す。
  この場合は 0x3 にならない。
- 左の NVS と電池履歴が残っていたので、「左の古い鍵による上書き拒否」と判断した。
  T13 で左を消去した後の T15 で成功したので、この判断は正しかった。

### 9.3 T13 (左の消去を確認)

```
[00:00:00.000,122] <inf> zmk: Erasing settings flash partition
[00:00:00.679,016] <inf> fs_nvs: alloc wra: 0, fe8
[00:00:00.679,016] <inf> fs_nvs: data wra: 0, 0
[00:00:00.682,373] <inf> zmk_battery_history: Battery history loaded: count=0, head=0
[00:00:04.433,929] <inf> bt_hci_core: Identity: E7:DB:C8:E9:04:76 (random)
```

identity アドレスは消去しても変わらない (FICR から作られる)。

### 9.4 T15 (成功)

左:

```
[00:00:00.006,500] <inf> fs_nvs: data wra: 0, 34
[00:00:00.010,040] <inf> zmk_battery_history: Battery history loaded: count=0, head=0
[00:00:01.368,103] <inf> bas: BAS Notifications enabled
[00:00:01.814,178] <dbg> zmk: security_changed: Security changed: F0:C1:C6:1D:A0:26 (random) level 2
[00:00:02.058,471] <dbg> zmk: split_svc_pos_state_ccc: value 1
[00:00:02.103,454] <dbg> zmk: split_svc_select_phys_layout_callback: Selecting physical layout after GATT write of 0
[00:00:02.110,656] <dbg> zmk: split_svc_relay_event_ccc: value 1
[00:00:44.435,333] <dbg> zmk: split_peripheral_listener:        ← Error notifying が出なくなった
```

右:

```
[0:0:4.326,171] <dbg> zmk: start_scanning: Scanning successfully started
[0:0:15.32,775] <dbg> zmk: split_central_device_found: [DEVICE]: E7:DB:C8:E9:4:76 (random), AD evt type 0, AD data len 25, RSSI -60
[0:0:15.32,836] <dbg> zmk: split_central_eir_found: Found the split service
[0:0:15.142,425] <dbg> zmk: split_central_connected: Connected: E7:DB:C8:E9:4:76 (random)
[0:0:15.142,425] <dbg> zmk: split_central_process_connection: Current security for connection: 1
[0:0:15.142,974] <dbg> zmk: transport_status_changed_cb: Central at 0x6ef3c changed status: enabled 1, available 1, connections 2
[0:0:16.366,271] <dbg> zmk: split_central_subscribe: [SUBSCRIBED]
[0:0:16.396,118] <dbg> zmk: auth_pairing_accept: role 0, open? yes
[0:0:16.777,313] <dbg> zmk: auth_pairing_complete: SKIPPING FOR ROLE 0
[0:0:16.777,526] <dbg> zmk: security_changed: Security changed: E7:DB:C8:E9:4:76 (random) level 2
[0:0:17.11,230] <dbg> zmk: split_central_chrc_discovery_func: Found select physical layout handle
[0:0:59.356,201] <dbg> zmk: split_central_notify_func: data  0 4 0 0 ...
[0:0:59.356,445] <dbg> zmk: on_keymap_binding_pressed: position 10 keycode 0x70004
[0:1:0.661,468] <dbg> zmk: on_keymap_binding_pressed: position 11 keycode 0x70016
[0:1:1.883,941] <dbg> zmk: on_keymap_binding_pressed: position 12 keycode 0x70007
[0:1:2.956,451] <dbg> zmk: on_keymap_binding_pressed: position 13 keycode 0x70009
```

左の広告は `AD evt type 0` (通常の connectable advertising、AD data len 25)。
右の scan 開始は起動から約 4.3 秒後で、`zmk_ble_ready` → `update_advertising` の直後。

### 9.5 T17 (完成版の右、失敗)

左 (`6_diaglog_left`、鍵は保存済み):

```
[00:00:00.006,347] <inf> fs_nvs: data wra: 0, ac
[00:00:00.010,711] <inf> bt_hci_core: Identity: E7:DB:C8:E9:04:76 (random)
[00:00:03.760,772] <inf> zmk_status_led: Status LED initialization completed
[00:00:06.042,114] <err> zmk: Failed to start advertising (-120)
[00:00:15.797,424] <dbg> zmk: send_position_state_callback: Error notifying -128
（以降、キーを押すたびに Error notifying -128。接続、Security changed、ccc のログは一度も出ない）
```

- -120 は `EALREADY`。広告はすでに動いている。
- 左は鍵を持っているので、右に向けて directed advertising をしていると考えられる。
  T12 では `AD evt type 1` だった。
- 右のログは無い (完成版はサイズに余裕がなく、USB ログを入れられない)。

## 10. ビルドとサイズの記録

| 成果物 | FLASH | UF2 の終端 | 備考 |
| --- | --- | --- | --- |
| v0.3 右 central | — | 0x76700 | 書き込めていた (`feat/runtime-macro-combo` を再ビルド) |
| ステージ1 右 (Zephyr 4.1、機能追加前) | 353,880 B | 0x7C700 | 書き込める (T2) |
| 完成版 右 (縮小前) | 390,008 B | 0x85400 | 書き込めない (T1) |
| printf 縮小だけ | 384,120 B | 0x83D00 | 計測のみ |
| LTO だけ | 353,856 B | 0x7C700 | 計測のみ |
| **完成版 右 (LTO + printf 縮小)** | 348,064 B | 0x7B000 | `4_final_right` |
| 完成版 右 debug | 351,540 B | 0x7BE00 | kscan-diagnostics 入り |
| 完成版 左 | 200,372 B | 0x56F00 | |
| ログ版 右 (`6_diaglog_right`) | 297,564 B | 0x6F000 | 追加機能と Studio なし |
| ログ版 左 (`6_diaglog_left`) | 242,876 B | 0x61500 | |

RAM は右 central の完成版で 151,452 B / 256 KB。

v0.3 とステージ1の右で `.config` を比べた結果 (主な違い):
`NRFX_USBD` → `NRF_USBD_COMMON`、`PM_DEVICE_SYSTEM_MANAGED=y` が追加、
`INPUT_THREAD_STACK_SIZE` が 512 → 1024、`BT_CONN_TX_USER_DATA_SIZE` が 8 → 16、
`CDC_ACM_TX_DELAY_MS=100` が追加。SPI / GPIO まわりの値は同じ。

## 11. 気を付けること

- 完成版の右に何かを足すと、すぐサイズ上限を超える。上限を超えるとリンクで失敗する。
- `CONFIG_ZMK_BEHAVIOR_LOCAL_ID_TYPE_CRC16` にしない (§3.2)。
- watchdog は、フリーズや fault を検出すると再起動する。
- 書き込み範囲は、UF2 の終端アドレスで確認する。`FLASH:` の数字だけでは分からない。
- 利用者に試験を頼むときは、保存データが消えるかどうかを必ず明記する。
