# Zephyr 4.1 / cormoran/zmk `main+dya` への移行

作業日: 2026-11-28

## 1. 結論

ZMK v0.3 (Zephyr 3.5) 固定構成から、DYA2 と同じ `cormoran/zmk` `main+dya`
(Zephyr 4.1) へ移行した。あわせて DYA Studio 最新版が使う機能モジュールを追加した。

- GitHub Actions で4成果物 (右 central、右 central debug、左 peripheral、
  settings reset) がビルドできることを確認済み。
- BMP Boost のブートローダーには書き込める大きさの上限があり、右 central は
  LTO などで縮めて収めた (§3.6)。
- 書き込み後は、PC 側の Bluetooth ペアリングを削除してやり直す必要がある
  (§5.2)。やり直さないと、USB 接続中でも PC 全体が重くなる。
- 実機での動作確認はまだ一部。§5 の手順で確認する。
- 保存済みのキーマップは引き継がれる見込み。マクロとトラックボール設定は
  再設定が必要 (§4)。

この文書は次の2文書の内容のうち、バージョン固定とモジュール構成を置き換える。

- [dya-studio-torabo-tsuki-lp.md](./dya-studio-torabo-tsuki-lp.md) §5・§12
  (v0.3 固定と、Zephyr 4.1 移行を別作業にするという方針)
- [dya-studio-runtime-macro-combo.md](./dya-studio-runtime-macro-combo.md) §2.1・§3
  (custom settings を Zephyr 3.5 向けに固定した理由)

## 2. バージョン

すべて commit で固定した (`config/west.yml`)。追従元ブランチは各行のコメントにある。

| 区分 | project | 追従元 |
| --- | --- | --- |
| ZMK | `cormoran/zmk` | `main+dya` (`e5c9b69`, 2026-07-25) |
| Zephyr | `zmkfirmware/zephyr` | `v4.1.0+zmk-fixes` (ZMK の `app/west.yml` が指定) |
| DYA 基盤 | ble-management / battery-history / settings-rpc / runtime-input-processor / custom-settings / runtime-macro / runtime-combo | 各 `main` |
| DYA 機能 | fast-keymap / input-stream / module-physical-layout / os-detection / device-info / watchdog / kscan-diagnostics / runtime-tapdance | 各 `main` |
| DYA 機能 | default-layer | `codex/custom-rpc-rewrite` |
| ボード | `zmk-component-bmp-boost` | `master` (ZMK v0.4 / HWMv2 対応版) |
| ハードウェア | status-led / paw3222 (`torabo-tsuki`) / iqs7211e / cdc-acm-bootloader-trigger / non-lipo-battery-management | 各ブランチ |

判断したこと:

- DYA2 は `cormoran/zephyr` の `v4.1.0+zmk-fixes+nrf-half-duplex-uart` を使うが、
  これは有線 split 用の変更なので使わない。torabo-tsuki LP は BLE split。
- `default-layer` は、DYA Studio の Connection 画面が使う Studio RPC 版が
  未マージの `codex/custom-rpc-rewrite` にしかない。DYA2 と開発者ガイドも同じ
  ブランチを指定している。
- 各モジュールの `west.yml` は custom-settings / os-detection を `main` で
  import するだけなので、`import` は使わず明示的に固定した。

## 3. 変更点

### 3.1 ビルド環境

- `.github/workflows/build.yml`: `build-user-config.yml@v0.3` → `@main`
  (Zephyr 4.1 用のビルドイメージ)。
- `Kconfig` (新規) と `zephyr/module.yml`: bmp_boost に `ZMK_BOARD_COMPAT` を
  宣言する。ZMK v0.4 の CI はビルド後にこの宣言を確認し、無いと
  「Missing ZMK Compat」でジョブを失敗させる。bmp_boost は ZMK 専用ボード
  (ZMK 用 storage パーティションと UF2 ブートモードを持つ) だが、ボード側が
  宣言していない。

### 3.2 コード

- `src/board.c`: Zephyr 4.0 で `INPUT_CALLBACK_DEFINE` が user_data 付きの
  3引数になったため合わせた。
- `Kconfig.defconfig`: 非推奨の `ZMK_MOUSE` を `ZMK_POINTING` にした。
- `src/settings_early_init.c` (新規): settings を BLE まわりの初期化より先に
  初期化する。これが無いと、右が左を探す scan を始めないことがある (§3.7)。

### 3.3 central / peripheral の設定

Studio のバッファとスタックを、DYA Studio 開発者ガイド (レベル 2) と DYA2 の
推奨値にした。

| 設定 | 旧 | 新 |
| --- | --- | --- |
| `ZMK_STUDIO_RPC_RX_BUF_SIZE` | 192 | 256 |
| `ZMK_STUDIO_RPC_TX_BUF_SIZE` | 既定 | 256 |
| `ZMK_STUDIO_RPC_CUSTOM_SUBSYSTEM_REQUEST_PAYLOAD_MAX_BYTES` | 192 | 256 |
| `ZMK_SPLIT_RELAY_EVENT_DATA_LEN` (左右) | 既定 | 240 |
| `ZMK_LOW_PRIORITY_THREAD_STACK_SIZE` | 2048 | 4096 |
| `SYSTEM_WORKQUEUE_STACK_SIZE` | 既定 | 4096 |
| `ZMK_STUDIO_RPC_THREAD_STACK_SIZE` | 8192 | 6000 |
| `MAIN_STACK_SIZE` | 2048 (明示) | 2048 (custom settings の configdefault) |
| `CONSOLE` (左右) | 既定 | n |

RPC スレッドの 8192 は、旧 runtime macro の `GetMacro` スタック溢れ対策だった。
現行版では修正済みなので推奨値に戻した。

### 3.4 追加した DYA Studio の機能

すべて右 central だけで有効にした。左 peripheral の構成は変えていない。

| DYA Studio の画面 | モジュール | 備考 |
| --- | --- | --- |
| Keymap | fast-keymap | キーマップ読み込みの高速化 |
| Keymap | input-stream | 押下キーのリアルタイム表示。unlock が必要 |
| Keymap | module-physical-layout | プレビューにトラックボールを表示 |
| Tap Dance | runtime-tapdance | `&rtd <slot>`。右 overlay で定義 |
| Connection | os-detection / default-layer | 既定レイヤーの候補は `0 Base` だけ |
| Troubleshooting | device-info / watchdog | 下記の注意あり |
| Troubleshooting | kscan-diagnostics | debug 成果物だけ。右側のキーだけが対象 |

- プレビューのトラックボールは `torabo_tsuki_lp_right.overlay` の
  `trackball_layout` で、左右の間に置いた目安の位置 (x=700, y=75)。
  実物と合わない場合は座標を調整する。
- watchdog は、フリーズや fault を記録してから再起動する。input stream の
  切断時の停止で誤って再起動しないよう、低優先度ワークキューの監視は
  無効にした。
- OS ごとに別のベースレイヤーを使う場合は、レイヤーを追加してから
  `CONFIG_ZMK_DEFAULT_LAYER_MAX_INDEX` を上げる。

追加していないもの:

- `CONFIG_ZMK_BEHAVIOR_LOCAL_ID_TYPE_CRC16`。DYA2 は使っているが、必須の
  モジュールはない。切り替えると behavior の local ID が変わり、保存済みの
  キーマップとコンボの割り当てが読めなくなる。
- custom settings の split 中継 (`CUSTOM_SETTINGS_SPLIT_RPC_RELAY`)。左側には
  DYA の設定項目がないため不要。
- `zmk-module-devtool`、`zmk-feature-zephyr-setting-expose`、
  `zmk-feature-studio-rpc-perf`。DYA2 でも開発ビルド専用。

### 3.5 メモリ使用量 (CI のビルド結果)

FLASH の上限は §3.6 で狭めた code パーティション (344 KB)。

| 成果物 | FLASH | UF2 の終端 | RAM (256 KB 中) |
| --- | --- | --- | --- |
| 右 central | 348,064 B (98.8%) | 0x7B000 | 151,452 B (57.8%) |
| 右 central debug | 351,540 B (99.8%) | 0x7BE00 | 153,524 B (58.6%) |
| 左 peripheral | 200,372 B (56.9%) | 0x56F00 | 48,568 B (18.5%) |

右 central の空きは約 4 KB しかない。これ以上機能を足す場合は、何かを外す。

### 3.6 ブートローダーが受け付ける大きさ

BMP Boost のブートローダー (BLE Micro Pro 用、0xE0000〜) は、ボード定義の
code パーティション (0x26000〜0xD8000) の終わりまでは書き込みを受け付けない。
実機での結果:

| UF2 の終端 | 結果 |
| --- | --- |
| 0x76700 (v0.3 構成) | 書き込めた |
| 0x7C700 (Zephyr 4.1、機能追加前) | 書き込めた |
| 0x85400 (Zephyr 4.1、機能追加後) | コピー中にエラーになり、アプリが無効のままブートローダーから抜けない |

正確な上限は不明 (0x7C700〜0x85400 の間。0x80000 境界の可能性がある)。

対応:

- `dya-studio-central.conf` で LTO を有効にし、`printk` / boot banner /
  例外の詳細表示を無効にし、`printf` を最小版にした。機能は削っていない。
  約 42 KB 減って、終端は 0x85400 から 0x7B000 になった。
- `torabo_tsuki_lp.dtsi` で code パーティションを 0x26000〜0x7C000 に狭めた。
  これを超えるとリンクで失敗するので、書き込めないファームウェアはできない。
  storage パーティションの位置は変えていないので、保存データには影響しない。

LTO で動作が変わる可能性はある。実機で異常があれば、LTO を外して機能を
減らす (watchdog、device-info、os-detection / default-layer など) ことを検討する。

### 3.7 右が左を探しにいかない問題と、その対処

症状: 右のキーとトラックボールは効くが、左のキーが効かない。右のログには
エラーが出ず、`update_advertising` の後に `start_scanning` のログが出ない。

原因:

- split central は、左を探す scan の開始を、settings の動的ハンドラ
  `ble_central` の commit として登録する (`zmk_split_bt_central_init()`)。
- Zephyr の `settings_subsys_init()` は、最初の呼び出しで動的ハンドラの一覧を
  空にする。ZMK では `zmk_ble_init()` の `bt_enable()` がこれを最初に呼ぶ。
- この2つは同じ優先度 (`CONFIG_ZMK_BLE_INIT_PRIORITY`) の `SYS_INIT` で、実行順は
  リンク順で決まる。split central の側が先に走ると、登録した `ble_central` が
  消され、scan が始まらない。
- リンク順は機能の構成で変わる。Studio を外したログ版では動き、Studio を入れた
  構成では動かなかった。

対処: `src/settings_early_init.c` で、APPLICATION レベルの優先度 0 で
`settings_subsys_init()` を呼ぶ。先に初期化しておけば、後の呼び出しは何もしない。
実機で、左右の電源を入れる順番を変えても、抜き挿ししても左がつながることを
確認した。

実行順が入れ替わっていること自体は、ログでは直接確かめていない。上の原因は、
ソースの読み取りと、この対処で直ったことからの判断。

ログ版を作るときの注意:

- `dya-studio-central.conf` の `CONFIG_CBPRINTF_NANO=y` は、`%02x` のような
  桁そろえ (ゼロ埋め) を無視する。
- ログを出すために `CONFIG_PRINTK=y` にすると `CONFIG_BT_SETTINGS_USE_PRINTK=y`
  になり、ペアリング鍵の名前がこの printf で作られる。アドレスに `0x0?` の
  バイトがあると名前が1文字短くなり、次の起動で鍵を読めない
  (`bt_keys: Unable to decode address`)。右は鍵なしで新規ペアリングを申し込み、
  鍵を持つ左が `peer reason 0x3` で拒否する。
- `PRINTK=y` のビルドには、必ず `-DCONFIG_BT_SETTINGS_USE_PRINTK=n` を付ける。
  完成版は `PRINTK=n` なので、この問題は起きない。
- 壊れた鍵が保存された場合は、左右とも settings を消去してペアリングし直す。

## 4. 保存データの引き継ぎ

ソースの比較による見込み。実機では未確認。

| データ | 結果 | 理由 |
| --- | --- | --- |
| キーマップ、レイヤー名・順序、physical layout の選択 | 残る | 保存キーと構造体が v0.3 版と同じ。local ID は `SETTINGS_TABLE` のまま |
| BLE の pairing | 残る見込み | storage パーティションの位置と NVS は同じ |
| runtime combo | 残る見込み | 保存キー (配列) が同じ |
| **runtime macro** | **消える** | 保存形式が名前付き keyspace に変わり、上流が移行を用意していない |
| **トラックボール設定** | **初期値に戻る** | 保存先が custom settings に変わり、旧形式は読まない |
| idle / sleep の時間 | 残る見込み | settings-rpc は形式を変えていない |

古いマクロとトラックボール設定のレコードは flash に残ったまま読み飛ばされる。

マクロの仕様も変わった:

- 名前で作成・改名・削除する。slot 番号は作成時に空いている番号が割り当てられ、
  自分では選べない。
- キーへの割り当ては今までどおり `&rmacro <slot>`。作り直した後は、
  DYA Studio のマクロ一覧で slot 番号を確認し、キーの割り当てを合わせ直す。
- 一覧の閲覧は unlock なしでできる。中身の閲覧と編集には unlock が要る。

## 5. 書き込みと確認の手順

### 5.1 事前に控えるもの

- 登録済みマクロの中身と、割り当てているキー
- トラックボールの設定 (速度、回転角、スクロール、レイヤー切り替え)
- コンボの設定 (残る見込みだが念のため)

### 5.2 書き込み

まず settings reset なしで試す。

1. 左側へ `torabo_tsuki_lp_left_peripheral.uf2` を書く。
2. 右側へ `torabo_tsuki_lp_right_central.uf2` を書く。
3. 左を先に起動し、その後に右を起動する。
4. **PC 側の Bluetooth ペアリングをやり直す** (下記)。
5. 文字入力、左右の接続、トラックボール、BLE の再接続を確認する。

#### Bluetooth ペアリングのやり直し (必須)

v0.3 のときに Bluetooth でもペアリングしていた PC は、書き込み後にそのままだと
次の症状になる (実機で確認):

- USB でつないでいても PC 全体が重くなり、マウス操作が止まる
- 右側の黄緑の LED が 7 割ほどの時間点灯する

ファームウェアの更新でキーボードの GATT (Bluetooth で公開する機能の一覧) が
変わったのに、Windows が古い一覧を覚えたまま接続と切断を繰り返すため。
status LED は接続のたびに点灯するので、LED の点灯と PC の引っかかりが連動する。
Windows の Bluetooth をオフにすると収まることで切り分けられる。

手順:

1. Windows の「設定 → Bluetooth とデバイス」で torabo-tsuki を削除する。
2. キーボード側のペアリング情報を消す。5 Extra レイヤーで、コンボ `bt_clear`
   (position 13 と 14 の同時押し) を押す。複数の profile を使っている場合は、
   `&bt BT_NXT` で切り替えながら、それぞれで消す。
3. Windows の Bluetooth をオンに戻し、改めてペアリングする。

ほかに Bluetooth でペアリングしている機器があれば、同じようにやり直す。

キーマップが崩れる、左右がつながらない、起動を繰り返すなどの場合は、
[dya-studio-torabo-tsuki-lp.md](./dya-studio-torabo-tsuki-lp.md) §7.2 の手順で
`settings_reset.uf2` を左右に書いてから入れ直す。この場合、キーマップ、
コンボ、BLE の pairing もすべて消える。

### 5.3 DYA Studio での確認

1. `&studio_unlock` で unlock して DYA Studio に接続する。
2. Keymap: 保存済みのキーマップが表示される。プレビューにトラックボールが出る。
   押したキーがハイライトされる。
3. Macro: マクロを作り直し、表示された slot 番号でキーに割り当てる。
   再起動後も再生できる。
4. Combo: 既存のコンボが残っていて発火する。
5. Tap Dance: 作成して `&rtd <slot>` を割り当てると動く。
6. Trackball: 設定を入れ直し、再起動後も残る。
7. Connection: BLE profile と OS 検出が表示される。
8. Settings: idle / sleep の時間が以前の値のまま。
9. Troubleshooting: Device Info と Watchdog が表示される。

Windows では、os-detection が USB 記述子に BOS を追加する。USB の認識と、
CDC ACM からのブートローダー起動も確認する。

## 6. 残っている警告

ビルドは通るが、上流のモジュールで次の警告が出る。DYA2 でも同じ組み合わせ。

- `zmk_split_central_send_relay_event` の暗黙宣言 (battery-history、settings-rpc
  が使う ZMK のマクロ)。リンクは通る。
- runtime-input-processor の `temp-layer-keep-keycodes` が 16 bit へ切り詰められる
  `-Woverflow`。

左 peripheral の `ZMK_USB` などの「assigned the value」警告は、左右共通の
`.conf` に central 用の設定がある既存の警告で、今回の変更とは関係ない。
