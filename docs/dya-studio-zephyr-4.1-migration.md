# Zephyr 4.1 / cormoran/zmk `main+dya` への移行

作業日: 2026-11-28

## 1. 結論

ZMK v0.3 (Zephyr 3.5) 固定構成から、DYA2 と同じ `cormoran/zmk` `main+dya`
(Zephyr 4.1) へ移行した。あわせて DYA Studio 最新版が使う機能モジュールを追加した。

- GitHub Actions で4成果物 (右 central、右 central debug、左 peripheral、
  settings reset) がビルドできることを確認済み。
- 実機での動作確認はまだ。§5 の手順で確認する。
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

| 成果物 | FLASH (712 KB 中) | RAM (256 KB 中) |
| --- | --- | --- |
| 右 central | 390,008 B (53.5%) | 151,524 B (57.8%) |
| 右 central debug | 393,340 B (54.0%) | 153,596 B (58.6%) |
| 左 peripheral | 200,372 B (27.5%) | 48,568 B (18.5%) |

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
4. 文字入力、左右の接続、トラックボール、BLE の再接続を確認する。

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
