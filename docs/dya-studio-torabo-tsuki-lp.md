# torabo-tsuki LP Sサイズ（右手側トラックボール）を DYA Studio に対応させる手順

> **2026-11-28 追記:** Zephyr 4.1 / `cormoran/zmk` `main+dya` へ移行した。
> 本書の v0.3 固定構成とバージョン固定の記述は古い。現行の構成と書き込み手順は
> [dya-studio-zephyr-4.1-migration.md](./dya-studio-zephyr-4.1-migration.md) を参照する。

調査日: 2026-07-27

## 1. 結論

本書の対象構成を次に固定する。

| 項目 | 対象 |
| --- | --- |
| キーボード | torabo-tsuki LP |
| サイズ | S（44キー） |
| ポインティングデバイス | 右手側の PAW3222 トラックボール1台 |
| central | 右側 |
| peripheral | 左側 |
| 通常ファームウェア | `torabo_tsuki_lp_right_central.uf2`、`torabo_tsuki_lp_left_peripheral.uf2` |

`sekigon-gonnoc/zmk-keyboard-torabo-tsuki-lp` は、すでに次の ZMK Studio
対応要素を備えている。

- `CONFIG_ZMK_STUDIO=y`
- `studio-rpc-usb-uart` snippet
- S/M/L の physical layout、キー位置、layout 間の position map
- 左右どちらを central にする場合にも対応した元のビルドマトリクス
- PAW3222 トラックボールを ZMK の input listener へ接続する構成

DYA Studio 対応で追加作業が必要なのは、主に次の4点である。

1. ZMK を DYA の独自 Studio RPC に対応した cormoran fork へ切り替える。
2. DYA Studio が利用する BLE、バッテリー履歴、電源設定、runtime input
   processor の各モジュールを追加する。
3. central と peripheral で有効にする設定を分離する。
4. 右側トラックボールの input listener を runtime input processor 経由にし、
   キーマップへ `&studio_unlock` を追加する。

Sサイズについては、元ファームウェアの66 binding を持つ L Layout を stock layout
として残し、初回接続時に DYA Studio から **S Layout を選択して保存する**。
用意済みの complete position map が S の44キーを stock keymap の対応位置へ写すため、
全 layer を44 binding へ書き直す必要はない。

このキーボードでは、現行ファームウェアと BMP Boost の互換性を保つため、
**ZMK v0.3 系を維持し、v0.3 対応タグまたはコミットを固定する方法**を推奨する。
現行 DYA2 が使う `main+dya`（Zephyr 4.1）へ直接移行する方法は、本対応とは
分けて検証する。

## 2. 調査対象

### 2.1 README に記載された導入事例

| 資料 | この手順で採用した知見 |
| --- | --- |
| [DYA Studioを導入してみるぞ！moNa2編](https://note.com/heace/n/nf06b797ffa79) | `v0.3-branch+dya`、DYA 用モジュール、central/peripheral の設定分離、runtime input processor、`&studio_unlock`、USB snippet |
| [DYA Studio対応ファームウェア導入方法（Zonkey）](https://note.com/goya_k/n/nfed5611c24d4) | 利用者向けのブランチ選択、GitHub Actions、成果物の取得、左右への書き込み手順 |
| [Compatible DYAStudio](https://note.com/razily/n/n7a23e5a7512c) | 任意の ZMK キーボードへ適用するための構成一覧、split relay、メモリ不足時の確認項目 |
| [なれはてでもわかる【DYA Studio】+なれはてぷれいぐらうんどサブシステム入門](https://note.com/teporz/n/n5e612a448141) | DYA Studio とキーボード側サブシステムの役割分担、実機を使った入力デバイスの調整方法 |

Zonkey の資料は、対応済みブランチを利用者がビルドして書き込む説明が中心であり、
ファームウェアを対応させる作業そのものは、moNa2 と Compatible DYAStudio の資料が
主な参考になる。

### 2.2 一次情報

- ハードウェア:
  [sekigon-gonnoc/torabo-tsuki-lp](https://github.com/sekigon-gonnoc/torabo-tsuki-lp)
- 対象ファームウェア:
  [sekigon-gonnoc/zmk-keyboard-torabo-tsuki-lp](https://github.com/sekigon-gonnoc/zmk-keyboard-torabo-tsuki-lp)
- 調査時点の対象ファームウェア:
  [97bb168](https://github.com/sekigon-gonnoc/zmk-keyboard-torabo-tsuki-lp/tree/97bb168f2bdcd0965986623d013fd24752e45f8f)
- DYA 用 ZMK v0.3:
  [cormoran/zmk `v0.3-branch+dya`](https://github.com/cormoran/zmk/tree/4493783ef88ce2e653bf8217c92ee17140df71e3)
- ZMK 公式の
  [Studio 導入条件](https://zmk.dev/docs/features/studio)、
  [Studio Unlock](https://zmk.dev/docs/keymaps/behaviors/studio-unlock)、
  [physical layout](https://zmk.dev/docs/hardware-integration/physical-layouts)
- DYA の現行参照実装:
  [cormoran/zmk-keyboard-dya2](https://github.com/cormoran/zmk-keyboard-dya2/tree/a2682b03f41832023223ecb967b2041ebbdd5592)

## 3. DYA Studio と ZMK Studio の関係

DYA Studio は操作画面であり、キーボード側では cormoran fork の独自 Studio RPC と
各 ZMK モジュールが要求を受け取り、設定を反映する。

標準 ZMK Studio だけに対応したファームウェアでは、キーマップ編集はできても、
DYA Studio 固有の次の画面へ必要なデータを提供できない。

- BLE profile 管理
- バッテリー履歴
- idle/sleep 設定
- トラックボールの倍率、方向、オートマウス、スクロール設定

したがって、`CONFIG_ZMK_STUDIO=y` と `studio-rpc-usb-uart` だけでは
DYA Studio 完全対応にはならない。

## 4. torabo-tsuki LP 固有の現状

### 4.1 右側を central に固定する

元リポジトリはトラックボールを付けた側を central にする。本構成では右手側にだけ
トラックボールを付けるため、役割と成果物は次の組み合わせに固定する。

| 実機側 | 役割 | 書き込む成果物 |
| --- | --- | --- |
| 右側（トラックボールあり） | central | `torabo_tsuki_lp_right_central.uf2` |
| 左側（トラックボールなし） | peripheral | `torabo_tsuki_lp_left_peripheral.uf2` |

DYA の Studio RPC、USB transport、PAW3222、runtime input processor は右 central
にだけ載せる。バッテリー履歴と設定同期のコアは左 peripheral にも載せる。

### 4.2 S Layout は追加済みだが、初回に選択が必要

`torabo_tsuki_lp_layouts.dtsi` には44キーの `physical_layout_s` と
`size_s_transform` がすでにあり、S/M/L 間の complete position map も定義されて
いる。moNa2 の古い構成で必要だった physical layout の新規移植は不要である。

一方、`torabo_tsuki_lp.dtsi` の stock layout は `physical_layout_l` で、
`config/keymap.keymap` も1 layer あたり66 binding である。これはサイズ間で binding
を失わずに移動するための基準配列であり、本手順では次を行わない。

- `zmk,physical-layout = &physical_layout_s` への単純な書き換え
- 各 layer の66 binding を44 binding へ手作業で削減
- `position_map_1` の削除または変更

初回の DYA Studio 接続では一時的に L Layout が選ばれていても故障ではない。
「S Layout」を選択して保存すると、以後は settings reset するまでSサイズが再起動後も
選択される。settings reset 後は、もう一度 S Layout の選択と保存が必要である。

### 4.3 現在の Studio locking 設定は BLE 利用に不向き

左右の `.conf` には現在、次の設定がある。

```conf
CONFIG_ZMK_STUDIO=y
CONFIG_ZMK_STUDIO_LOCKING=n
```

DYA Studio を BLE で発見しやすくする directed advertising は、Studio locking と
`&studio_unlock` を前提にする。`CONFIG_ZMK_STUDIO_LOCKING=n` は削除し、
central 用設定で `CONFIG_ZMK_STUDIO_LOCKING=y` を明示する。

USB 接続だけで切り分ける一時的なデバッグビルドでは locking を無効化してもよいが、
通常配布する成果物には使用しない。

### 4.4 BLE 接続数は記事の値をそのままコピーしない

ZMK v0.3 の split central は、既定で `CONFIG_BT_MAX_CONN=6` と
`CONFIG_BT_MAX_PAIRED=6` になる。これは peripheral 1台とホスト5 profile 分である。

導入記事にある `5` を設定すると、torabo-tsuki LP では利用可能なホスト profile が
4つになる。接続数を変更する理由がなければ、この2項目は追加せず既定値を使う。

### 4.5 mini-trackpad、M/Lサイズ、左／デュアルトラックボールは対象外

対象ファームウェアには IQS7211E 用の `input-trackpad-mini` snippet があるが、
現在の `build.yaml` は mini-trackpad 成果物を生成していない。本書の実装例と
受け入れ条件は、右側に PAW3222 を1台だけ載せる構成を対象にする。左トラックボールと
デュアルトラックボールの成果物はビルド対象から外す。

サイズは artifact ではなく DYA Studio の physical layout 選択で決まるため、
M/L の定義は position map とともにファームウェアへ残る。ただし本書では M/L を選択、
調整、試験しない。

導入参考資料にある Cirque Trackpad サブシステムは IQS7211E 用ではない。
mini-trackpad も DYA Studio から調整する場合は、IQS7211E の出力形式、listener、
central/peripheral の配置を確認し、専用の成果物と processor を追加して別途試験する。

## 5. 推奨するバージョン固定

2026-07-27 時点では、一部モジュールの `main` が ZMK main/Zephyr 4.1 向けに
進んでいる。特に runtime input processor の現行 `main` は
`zmk-feature-custom-settings` を追加で必要とするため、v0.3 手順で `main` を
無条件に追跡しない。

| 依存 | 推奨 revision | 理由 |
| --- | --- | --- |
| `cormoran/zmk` | `4493783ef88ce2e653bf8217c92ee17140df71e3` | `v0.3-branch+dya` の調査時点先端 |
| `zmk-module-ble-management` | `zmk-v0.3.0.0` | v0.3 用タグ |
| `zmk-module-settings-rpc` | `zmk-v0.3.0.0` | v0.3 用タグ |
| `zmk-module-runtime-input-processor` | `zmk-v0.3.0.0` | v0.3 用タグ。現行 `main` との依存差を回避 |
| `zmk-module-battery-history` | `307755dd2ad4d320e14de162e8e5ef018f29d929` | v0.3 を対象にテストしている調査時点先端 |

動作確認後に更新する場合も、一度に全 revision を動かさず、1依存ずつ更新して
右 central、左 peripheral、settings reset の3成果物を再ビルドする。

2026-08-10 に、`zmk-feature-custom-settings`、`zmk-feature-runtime-macro`、
`zmk-feature-runtime-combo` の3つを追加した。固定した revision と根拠は
[dya-studio-runtime-macro-combo.md](./dya-studio-runtime-macro-combo.md) §3 にある。

## 6. 実装手順

以下は、対象ファームウェアを fork し、作業用ブランチを作成済みであることを
前提にする。

### 手順1: `config/west.yml` を変更する

`cormoran` remote を追加し、ZMK の remote/revision を切り替え、4モジュールを
追加する。既存の sekigon-gonnoc 製モジュールは削除しない。

```yaml
manifest:
  remotes:
    - name: cormoran
      url-base: https://github.com/cormoran
    - name: sekigon-gonnoc
      url-base: https://github.com/sekigon-gonnoc

  projects:
    - name: zmk
      remote: cormoran
      revision: 4493783ef88ce2e653bf8217c92ee17140df71e3
      import: app/west.yml

    - name: zmk-module-ble-management
      remote: cormoran
      revision: zmk-v0.3.0.0

    - name: zmk-module-battery-history
      remote: cormoran
      revision: 307755dd2ad4d320e14de162e8e5ef018f29d929

    - name: zmk-module-settings-rpc
      remote: cormoran
      revision: zmk-v0.3.0.0

    - name: zmk-module-runtime-input-processor
      remote: cormoran
      revision: zmk-v0.3.0.0

    # ここから下は元リポジトリのまま残す
    - name: zmk-component-bmp-boost
      remote: sekigon-gonnoc
      import: west.yml
      revision: v0.2
    - name: zmk-feature-status-led
      remote: sekigon-gonnoc
      revision: main
    - name: zmk-driver-paw3222
      remote: sekigon-gonnoc
      revision: torabo-tsuki
    - name: zmk-driver-iqs7211e
      remote: sekigon-gonnoc
    - name: zmk-feature-cdc-acm-bootloader-trigger
      remote: sekigon-gonnoc
      revision: v0.2
    - name: zmk-feature-non-lipo-battery-management
      remote: sekigon-gonnoc
      revision: main

  self:
    path: config
```

元の `zmkfirmware` remote は、ほかの project が参照していなければ削除できる。

### 手順2: 左右共通 `.conf` から Studio 設定を分離する

次の2ファイルから、`CONFIG_ZMK_STUDIO` と
`CONFIG_ZMK_STUDIO_LOCKING` の2行を削除する。

- `boards/shields/torabo_tsuki_lp/torabo_tsuki_lp_left.conf`
- `boards/shields/torabo_tsuki_lp/torabo_tsuki_lp_right.conf`

左右のどちらも central と peripheral の両方にビルドされるため、side 固有の
`.conf` に central 専用 RPC 設定を置かない。

### 手順3: central 用 snippet を追加する

`snippets/dya-studio-central/snippet.yml`:

```yaml
name: dya-studio-central
append:
  EXTRA_CONF_FILE: dya-studio-central.conf
```

`snippets/dya-studio-central/dya-studio-central.conf`:

```conf
# ZMK Studio / DYA Studio transport
CONFIG_ZMK_STUDIO=y
CONFIG_ZMK_STUDIO_LOCKING=y

# BLE profile management
CONFIG_ZMK_BLE_MANAGEMENT=y
CONFIG_ZMK_BLE_MANAGEMENT_STUDIO_RPC=y

# Battery history
CONFIG_ZMK_BATTERY_REPORTING=y
CONFIG_SETTINGS=y
CONFIG_ZMK_BATTERY_HISTORY=y
CONFIG_ZMK_BATTERY_HISTORY_STUDIO_RPC=y
# USB 接続中にも乾電池の履歴を確認する
CONFIG_ZMK_BATTERY_SKIP_IF_USB_POWERED=n

# Idle/sleep settings and split synchronization
CONFIG_ZMK_SETTINGS_RPC=y
CONFIG_ZMK_SETTINGS_RPC_STUDIO=y
CONFIG_ZMK_SPLIT_RELAY_EVENT=y
CONFIG_ZMK_SPLIT_BLE_CENTRAL_SPLIT_RUN_STACK_SIZE=768

# Trackball runtime settings
CONFIG_ZMK_RUNTIME_INPUT_PROCESSOR=y
CONFIG_ZMK_RUNTIME_INPUT_PROCESSOR_STUDIO_RPC=y

# 設定の永続化
CONFIG_ZMK_SETTINGS_SAVE_DEBOUNCE=10000
```

最初から記事のフリーズ対策値をすべて追加しない。ビルド成功後、実機で stack
overflow や切断が確認できた場合に限り、ログを取得して stack/heap を調整する。

### 手順4: peripheral 用 snippet を追加する

`snippets/dya-studio-peripheral/snippet.yml`:

```yaml
name: dya-studio-peripheral
append:
  EXTRA_CONF_FILE: dya-studio-peripheral.conf
```

`snippets/dya-studio-peripheral/dya-studio-peripheral.conf`:

```conf
CONFIG_ZMK_BATTERY_REPORTING=y
CONFIG_SETTINGS=y
CONFIG_ZMK_BATTERY_HISTORY=y

CONFIG_ZMK_SETTINGS_RPC=y
CONFIG_ZMK_SPLIT_RELAY_EVENT=y

CONFIG_ZMK_SETTINGS_SAVE_DEBOUNCE=10000
```

peripheral では、Studio transport と各 `*_STUDIO_RPC` を有効にしない。

### 手順5: 右トラックボールを runtime input processor へ接続する

変更するのは右 central が使う
`boards/shields/torabo_tsuki_lp/torabo_tsuki_lp_right.overlay` だけである。
左側はトラックボールなしの peripheral なので、runtime processor や input listener
を追加しない。

右 overlay の include を次の順にする。既存の `<input/processors.dtsi>` より前に
input event code を、後ろに runtime processor の定義を置く。

```dts
#include "torabo_tsuki_lp.dtsi"
#include <zephyr/dt-bindings/dt-util.h>
#include <zephyr/dt-bindings/input/input-event-codes.h>
#include <input/processors.dtsi>
#include <input/processors/runtime-input-processor.dtsi>
#include <dt-bindings/zmk/input_transform.h>
```

`dt-util.h` は後述の `active-layers = <BIT(3)>` のために必要である。`BIT()` は
`zephyr/sys/util_macro.h` の定義であり、DTS からは `dt-util.h` 経由でしか
公開されない。ほかの include はいずれもこれを引き込まないため、省略すると
dtc の構文エラーになる。`<8>` と直接書いてもよい。

同じ右 overlay で、`&pointing_listener` の既存の X/Y 反転を先頭に残し、
runtime processor を後ろへ追加する。

```dts
&pointing_listener {
    input-processors =
        <&zip_xy_transform (INPUT_TRANSFORM_X_INVERT | INPUT_TRANSFORM_Y_INVERT)
         &mouse_runtime_input_processor
         &scroll_runtime_input_processor>;
};
```

さらに、同じ overlay の末尾へ初期値を追加する。

```dts
&mouse_runtime_input_processor {
    // layer_1 は元キーマップのマウスボタン用レイヤー
    temp-layer-enabled;
    temp-layer = <1>;
};

&scroll_runtime_input_processor {
    x-codes = <INPUT_REL_X>;
    y-codes = <INPUT_REL_Y>;
    xy-to-scroll-enabled;

    // layer_3 を押している間、トラックボールをスクロールにする
    active-layers = <BIT(3)>;
};
```

元の右 overlay にある `&size_s_transform { col-offset = <7>; };` は残す。
右側 matrix の列補正に必要であり、S Layout の選択とは別の設定である。

本構成では `input-split` と `input-split-listener` を使わない。左／デュアル
トラックボール向けの処理を追加すると、対象外の入力経路と設定項目が増えるためである。

### 手順6: `&studio_unlock` を追加する

`config/keymap.keymap` の `layer_3` 最終行にある2番目の `&trans` を、
`&studio_unlock` へ置き換える。これは L stock keymap の position 53、S Layout の
position 32に対応し、Sサイズ実機の左下外側キーから押せる位置である。

```dts
// layer_3 最終行
&trans  &studio_unlock  &trans  &trans  &kp DELETE  &kp TAB  ...
```

バインディング数や並びを増減させず、既存の `&trans` と1対1で置換する。
`behaviors.dtsi` はすでに include 済みなので、新しい include は不要である。

layer 3 は右側の `&lt 3 ENTER` を押している間に有効になる。Studio で編集を開始する
前と、BLE で DYA Studio を検出させる前に、`&lt 3 ENTER` を保持しながら左下外側の
unlock キーを押す。

### 手順7: `build.yaml` へ snippet を割り当てる

`build.yaml` を右 central、左 peripheral、settings reset の3エントリに絞る。

```yaml
include:
  - board: bmp_boost
    shield: torabo_tsuki_lp_right
    snippet: >-
      studio-rpc-usb-uart split-central input-trackball input-listener
      dya-studio-central
    artifact-name: torabo_tsuki_lp_right_central

  - board: bmp_boost
    shield: torabo_tsuki_lp_left
    snippet: >-
      studio-rpc-usb-uart dya-studio-peripheral
    artifact-name: torabo_tsuki_lp_left_peripheral

  - board: bmp_boost
    shield: settings_reset
```

サイズは build entry や artifact 名では指定しない。初回起動後、DYA Studio で
S Layout を選択・保存する。

#### peripheral の `studio-rpc-usb-uart` を外せない理由

標準 ZMK の推奨は `studio-rpc-usb-uart` を central だけに付けることだが、
torabo-tsuki LP では左 peripheral からも外せない。

`zmk-feature-cdc-acm-bootloader-trigger` の Kconfig は `depends on` を持たず、
`USB_CDC_ACM` を無条件に `select` する。`bootloader_trigger` ノードは
`torabo_tsuki_lp.dtsi` にあり左右共通なので、peripheral でも有効になる。

一方 `USB_CDC_ACM` は
`SERIAL && DT_HAS_ZEPHYR_CDC_ACM_UART_ENABLED && USB_DEVICE_STACK` を要求する。
split peripheral では `ZMK_USB` が n に固定されるため、これらを供給していたのは
`studio-rpc-usb-uart` snippet の `CONFIG_USB_DEVICE_STACK=y` / `CONFIG_SERIAL=y` と、
`&zephyr_udc0` 配下の `zephyr,cdc-acm-uart` ノードである。

外すと次の Kconfig エラーでビルドが止まる。

```
error: USB_CDC_ACM (defined at subsys/usb/device/class/Kconfig.cdc:6) has direct
dependencies SERIAL && DT_HAS_ZEPHYR_CDC_ACM_UART_ENABLED && USB_DEVICE_STACK
with value n, but is currently being y-selected by the following symbols:
 - ZMK_CDC_ACM_BOOTLOADER_TRIGGER
```

peripheral では `CONFIG_ZMK_STUDIO` を有効にしないため、この snippet を付けても
Studio RPC 本体はビルドされず、USB CDC ACM の配線だけが残る。手順4の方針
（peripheral に Studio transport と `*_STUDIO_RPC` を載せない）とは矛盾しない。

1200bps トリガでのブートローダ起動を左半分で使わないなら、代わりに
peripheral 用 `.conf` へ `CONFIG_ZMK_CDC_ACM_BOOTLOADER_TRIGGER=n` を書いて
snippet を外す方法もある。その場合、左半分の書き込みはリセットボタンの
ダブルタップで行う。

### 手順8: GitHub Actions でビルドする

既存の `.github/workflows/build.yml` は、次のままでよい。

```yaml
jobs:
  build:
    uses: zmkfirmware/zmk/.github/workflows/build-user-config.yml@v0.3
```

実際に取得する ZMK ソースは `config/west.yml` で cormoran fork に切り替わる。
参照記事のように reusable workflow まで cormoran fork へ変更する必要はない。

1. 作業ブランチを push する。
2. GitHub Actions の `Build ZMK firmware` が成功することを確認する。
3. workflow の artifact から firmware ZIP を取得する。
4. ZIP に `torabo_tsuki_lp_right_central.uf2`、
   `torabo_tsuki_lp_left_peripheral.uf2`、`settings_reset.uf2` が入っていることを
   確認する。

## 7. 書き込み手順

### 7.1 事前バックアップ

DYA Studio/ZMK Studio で編集を開始すると、キーマップは flash の settings に保存
される。以後 `.keymap` を変更して再ビルドしても、保存済みキーマップが優先される。

移行前に、少なくとも次を記録する。

- 使用中の keymap
- 使用中の BLE profile
- 右トラックボールの向きと現在の操作感
- DYA Studio で選択中の physical layout

### 7.2 初回移行時の settings reset

`settings_reset.uf2` は、キーマップ、DYA の調整値、左右間とホストの BLE bond を
消去する。復元できないため、バックアップ後に実施する。

1. ホスト OS 側で、既存の torabo-tsuki LP の Bluetooth 登録を削除する。
2. 左右それぞれへ `settings_reset.uf2` を一度書く。
3. 左側へ `torabo_tsuki_lp_left_peripheral.uf2` を書く。
4. 右側へ `torabo_tsuki_lp_right_central.uf2` を書く。
5. 左 peripheral を先に起動し、その後、右 central を起動する。
6. 右 central を USB 接続し、DYA Studio で S Layout を選択して保存する。
7. Sサイズの44キーが表示されることを確認する。
8. 必要なホストを改めて pairing する。

初回から reset なしで正常動作する場合もあるが、旧 firmware の bond や
Studio settings が原因の切り分けを避けるため、移行作業では reset を推奨する。

### 7.3 成果物の選択

本構成で使用する通常成果物は次の2つだけである。

| 書き込み先 | 成果物 |
| --- | --- |
| 右側 | `torabo_tsuki_lp_right_central.uf2` |
| 左側 | `torabo_tsuki_lp_left_peripheral.uf2` |

ファイル名の `right` / `left` は書き込み先、`central` / `peripheral` は役割を示す。
左右を逆にすると、右トラックボールと DYA Studio transport が動作しない。

## 8. DYA Studio での初回確認

最初は BLE ではなく USB で確認する。

1. 右 central を USB 接続する。
2. キーボードの出力先を `OUT_USB` にする。
3. `&lt 3 ENTER` を保持しながら、左下外側の `&studio_unlock` を押す。
4. Chromium 系ブラウザで [DYA Studio](https://studio.dya.cormoran.works/) を開く。
5. 表示された serial device のうち右 central を選ぶ。
6. Keymap 画面で「S Layout」を選択し、変更を保存する。
7. 次の順で画面を確認する。

### 8.1 Keymap

- active physical layout が「S Layout」になっている。
- Sサイズの44キーが表示され、実機のキー位置と一致する。
- layer 0〜3 が読み出せる。
- 1キーだけ変更し、即時反映される。
- 再起動後も S Layout の選択と変更した binding が保持される。

初回に L Layout の66キーが表示されるのは元ファームウェアの stock layout による。
S Layout を選んでも画面や scan が変わらない場合は保存操作を確認し、右 central を
再起動して active layout を再確認する。

### 8.2 Trackball

- `mouse` と `scroll` processor が列挙される。
- 右トラックボールを動かしたとき、通常レイヤーで X/Y 方向が正しい。
- layer 1 がトラックボール操作で自動的に有効になる。
- layer 3 を押している間だけスクロールになる。
- scaling、反転、オートマウスの値を小さく変更し、再起動後も保持される。

調整は、方向、低速での安定、倍率の順に行う。最初から大きな倍率にせず、
長い Web ページと小さなリンクを使って停止精度も確認する。

### 8.3 Battery

- 右 central と左 peripheral の現在値が取得できる。
- USB 接続中も履歴へ記録される。
- torabo-tsuki LP は乾電池用の独自電圧変換を使うため、表示値が従来 firmware と
  大きくずれていない。

履歴はすぐには十分な件数がたまらない。初回接続時のグラフだけで異常と判断しない。

### 8.4 BLE management / Settings

- 既存 profile の状態を取得できる。
- profile 切替後も入力先が一致する。
- idle/sleep 値を変更し、右 central と左 peripheral の両方へ反映される。
- sleep 復帰後に左右と右トラックボールが再接続する。

## 9. BLE での接続確認

USB で全機能を確認した後に実施する。

1. 右 central とホストを通常の Bluetooth keyboard として pairing する。
2. キーボード出力を `OUT_BLE` にする。
3. `&lt 3 ENTER` を保持しながら、左下外側の `&studio_unlock` を押す。
4. DYA Studio の Bluetooth 接続からキーボードを選ぶ。
5. 接続できない場合は、ブラウザを再読み込みし、unlock からやり直す。

Web Bluetooth の対応状況は OS とブラウザに依存する。BLE だけ失敗する場合でも、
先に USB 接続が成功しているなら firmware 全体ではなく、locking、advertising、
OS/ブラウザ、bond の順に切り分ける。

bond 不整合が疑われる場合は、キーボード側の対象 profile とホスト OS 側の登録を
両方削除してから pairing し直す。

## 10. 受け入れ条件

次をすべて満たせば、DYA Studio 対応の初期版として完了と判断できる。

- GitHub Actions で右 central、左 peripheral、settings reset の3成果物がビルドできる。
- 右側が central、左側が peripheral として接続できる。
- USB で DYA Studio に接続できる。
- `&studio_unlock` 後にキーマップを読み書きできる。
- active physical layout が S Layout で、44キーの位置が実機に一致する。
- PAW3222 のカーソル移動、スクロール、左右クリックが維持される。
- DYA Studio から runtime input processor の値を変更できる。
- 右 central／左 peripheral のバッテリー値と履歴を取得できる。
- BLE profile と idle/sleep 設定を取得・変更できる。
- 再起動と sleep 復帰後も設定が保持される。
- BLE 接続を対象にする場合、unlock 後に DYA Studio から接続できる。

## 11. トラブルシューティング

### ビルドで未知の Kconfig symbol または API error が出る

- 各モジュールが表の v0.3 タグ/コミットに固定されているか確認する。
- `main` を追跡していないか確認する。
- `zmk` が `zmkfirmware` ではなく cormoran の固定コミットか確認する。

### peripheral の firmware が大きい、または Studio RPC 関連で失敗する

- peripheral に `CONFIG_ZMK_STUDIO=y` や `*_STUDIO_RPC=y` を入れていないか確認する。
  これらが無効なら、`studio-rpc-usb-uart` が付いていても Studio RPC 本体は
  ビルドされない。
- central/peripheral snippet の割り当てを確認する。
- peripheral から `studio-rpc-usb-uart` を外す場合は、手順7の
  「peripheral の `studio-rpc-usb-uart` を外せない理由」を先に確認する。
  併せて `CONFIG_ZMK_CDC_ACM_BOOTLOADER_TRIGGER=n` にしないとビルドが止まる。

### DYA Studio に接続できるがキーマップを変更できない

- `&lt 3 ENTER` を保持しながら、左下外側の `&studio_unlock` を押す。
- USB 接続時は `OUT_USB`、BLE 接続時は `OUT_BLE` を選択する。
- `CONFIG_ZMK_STUDIO_LOCKING=n` が残っていないか確認する。

### トラックボールが動かない

- 右側へ `torabo_tsuki_lp_right_central.uf2` を書いたか確認する。
- 右 central の build entry に `input-trackball input-listener` があるか確認する。
- `zip_xy_transform` の後に runtime processor が並んでいるか確認する。
- まず runtime processor の倍率を `1/1`、回転を `0` に戻す。

### DYA Studio に66キーの L Layout が表示される

- 初回または settings reset 直後なら正常な stock layout である。
- Keymap 画面で「S Layout」を選択し、保存する。
- 右 central を再起動し、S Layout と44キーが保持されているか確認する。
- `torabo_tsuki_lp.dtsi` を直接 S Layout へ変えたり、66 binding を削ったりしない。

### バッテリー履歴に peripheral が出ない

- 左 peripheral で battery history、settings RPC、split relay が有効か確認する。
- 右 central の `CONFIG_ZMK_SPLIT_BLE_CENTRAL_BATTERY_LEVEL_PROXY` と
  `CONFIG_ZMK_SPLIT_BLE_CENTRAL_BATTERY_LEVEL_FETCHING` を消していないか確認する。
- 履歴が保存されるまで時間を置く。

### 実機がフリーズする

まず再現条件とログを取得する。大量の RPC response や split relay 時に限って
発生する場合は、次を1項目ずつ試す。

- `CONFIG_ZMK_LOW_PRIORITY_THREAD_STACK_SIZE`
- `CONFIG_ZMK_STUDIO_RPC_THREAD_STACK_SIZE`
- `CONFIG_ZMK_SPLIT_BLE_CENTRAL_SPLIT_RUN_STACK_SIZE`
- `CONFIG_HEAP_MEM_POOL_SIZE`

記事にある値は別キーボード向けであり、BMP Boost の RAM 使用量を確認せず一括で
コピーしない。

## 12. Zephyr 4.1 / `main+dya` への移行を別作業にする理由

調査当日の DYA2 は、`cormoran/zmk` の `main+dya` と Zephyr 4.1 を使い、
runtime combo、runtime macro、custom settings、fast keymap など、v0.3 の
導入記事より多くの DYA 機能を有効にしている。

補足 (2026-08-10): このうち custom settings、runtime macro、runtime combo の3つは、
本書の v0.3 固定構成のままでも導入できることを確認し、実際に追加した。
使用 API の照合結果と設定は
[dya-studio-runtime-macro-combo.md](./dya-studio-runtime-macro-combo.md) を参照する。
fast keymap と Zephyr 4.1 への移行については、以下の方針を変更しない。

一方、torabo-tsuki LP は次へ依存している。

- `bmp_boost` board と `zmk-component-bmp-boost` v0.2
- `zmk-driver-paw3222` の `torabo-tsuki` branch
- `zmk-driver-iqs7211e`
- 独自の乾電池管理、status LED、CDC ACM bootloader trigger

これらを Zephyr 4.1 の board/shield API と新しい ZMK pointing API へ同時に移すと、
DYA Studio 対応だけではなく、ハードウェア port 全体の作業になる。

まず本書の v0.3 固定構成で DYA Studio の基本機能を成立させ、その後に別ブランチで
次を実施するのが安全である。

1. BMP Boost と各ドライバを Zephyr 4.1 で単体ビルドする。
2. DYA を入れず、キー、split、トラックボール、電池、sleep を確認する。
3. `main+dya` と必要な DYA feature modules を追加する。
4. v0.3 版と同じ受け入れ条件を再実行する。

## 13. 参考リンク

- [DYA Studio](https://studio.dya.cormoran.works/)
- [ZMK Studio](https://zmk.studio/)
- [cormoran/zmk-module-runtime-input-processor](https://github.com/cormoran/zmk-module-runtime-input-processor)
- [cormoran/zmk-module-battery-history](https://github.com/cormoran/zmk-module-battery-history)
- [cormoran/zmk-module-ble-management](https://github.com/cormoran/zmk-module-ble-management)
- [cormoran/zmk-module-settings-rpc](https://github.com/cormoran/zmk-module-settings-rpc)
- [ZMK Studio 公式ドキュメント](https://zmk.dev/docs/features/studio)
- [ZMK Bluetooth 公式ドキュメント](https://zmk.dev/docs/features/bluetooth)
