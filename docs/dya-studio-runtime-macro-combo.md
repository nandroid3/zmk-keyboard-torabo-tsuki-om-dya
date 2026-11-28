# DYA Studio からマクロとコンボを設定できるようにする

> **2026-11-28 追記:** Zephyr 4.1 / `cormoran/zmk` `main+dya` へ移行した。
> 本書の v0.3 固定構成とバージョン固定の記述は古い。現行の構成と書き込み手順は
> [dya-studio-zephyr-4.1-migration.md](./dya-studio-zephyr-4.1-migration.md) を参照する。

調査日: 2026-08-10

## 1. 結論

`docs/dya-studio-torabo-tsuki-lp.md` で構築した v0.3 固定構成へ、次の3モジュールを
追加した。右 central だけで有効にし、左 peripheral の設定は変更しない。

| モジュール | 役割 |
| --- | --- |
| [zmk-feature-custom-settings](https://github.com/cormoran/zmk-feature-custom-settings) | 下2つが共有する型付き設定レジストリと custom Studio RPC |
| [zmk-feature-runtime-macro](https://github.com/cormoran/zmk-feature-runtime-macro) | 実行時に作成・編集できるマクロ (`&rmacro <slot>`) |
| [zmk-feature-runtime-combo](https://github.com/cormoran/zmk-feature-runtime-combo) | 実行時に作成・編集できるコンボ |

これにより DYA Studio の custom subsystem 一覧から、それぞれの Web UI を開いて
マクロとコンボを編集できる。

- runtime macro: <https://cormoran.github.io/zmk-feature-runtime-macro/>
- runtime combo: firmware が申告する custom subsystem の URL から開く

## 2. v0.3 固定構成で使えることの確認

`docs/dya-studio-torabo-tsuki-lp.md` の §12 では、runtime macro / runtime combo を
`main+dya` (Zephyr 4.1) 側の機能として扱い、v0.3 構成の対象外としていた。
今回、両モジュールが実際に使う API を、固定中の
`cormoran/zmk` `v0.3-branch+dya` (`4493783`) と照合して確認した。

| 必要なもの | `4493783` での状態 |
| --- | --- |
| `zmk/studio/custom.h` の custom subsystem 登録一式 | `main+custom-studio-protocol` と同一内容 |
| `ZMK_STUDIO_RPC_CUSTOM_SUBSYSTEM_REQUEST_PAYLOAD_MAX_BYTES` | あり (既定 25) |
| `ZMK_RPC_SUBSYSTEM_SETTINGS_RESET` (factory reset hook) | あり |
| `zmk_behavior_validate_binding` (`drivers/behavior.h`) | あり |
| `zmk_behavior_get_local_id` / `..._find_behavior_name_from_local_id` | あり |
| `zmk/behavior_queue.h`、`zmk/split/central.h`、`zmk/workqueue.h` | `main` 側と同一内容 |
| `zmk/events/position_state_changed.h`、`zmk/virtual_key_position.h` | `main` 側と同一内容 |
| `ZMK_KEYMAP_EXTRACT_BINDING`、`ZMK_HID_USAGE*` | あり |

`main` 側と差分がある `zmk/keymap.h` と `drivers/behavior.h` の変更点
(layer lock 引数、`binding_idx` の幅、metadata range の符号) は、
いずれも3モジュールが呼ばない箇所だった。

したがって Zephyr 4.1 への移行を待たずに導入できる。§12 の移行方針そのものは
変更しない。

### 2.1 ただし custom settings の最新版は Zephyr 3.5 でビルドできない

ZMK 側の API は足りているが、`zmk-feature-custom-settings` の 2026-07-07 以降の
`main` は Zephyr 4.1 の機能を2つ使っており、ZMK v0.3 が固定する
`zmkfirmware/zephyr` `v3.5.0+zmk-fixes` では通らない。

| 使用箇所 | Zephyr 3.5 での結果 |
| --- | --- |
| `Kconfig` の `configdefault MAIN_STACK_SIZE` | kconfiglib が構文エラーで停止する (`couldn't parse 'configdefault MAIN_STACK_SIZE'`) |
| `CMakeLists.txt` の `zephyr_linker_sources(ROM_SECTIONS ...)` | `ROM_SECTIONS` という location が存在しない。ZMK v0.3 本体は同じ `ITERABLE_SECTION_ROM` を `SECTIONS` へ置いている |

どちらも `main` の "Simplification P4" (2026-07-07, `d1b6644`) 前後で入った。
`ROM_SECTIONS` のほうが、runtime macro / runtime combo が必要とする新 API
(`ZMK_CUSTOM_SETTING_KEYSPACE_DEFINE_WITH_POOL_SIZE`、
`zmk_custom_settings_notify_suppress_begin`) より **先に** 入っているため、
「Zephyr 3.5 で通り、かつ各モジュールの最新 `main` を満たす」custom settings の
revision は存在しない。

そこで3モジュールとも、Zephyr 3.5 で通る最後の組み合わせに揃えて固定した (§3)。
`zmk-feature-runtime-macro` と `zmk-feature-runtime-combo` 自体には
Zephyr 4.1 依存はなく、固定しているのは custom settings に合わせるためである。

最新版を使いたい場合は、§12 の Zephyr 4.1 / `main+dya` 移行を先に行う。

## 3. モジュールの revision 固定

両モジュールの `west.yml` は `zmk-feature-custom-settings` を `main` で import する。
リポジトリの方針 (§5「推奨するバージョン固定」) に合わせるため、`import: true` を
使わず3つとも `config/west.yml` へ明示的に列挙し、commit を固定した。

| 依存 | 固定した revision | 内容 |
| --- | --- | --- |
| `zmk-feature-custom-settings` | `5be86dcfb903ecc12624b02cadb40bbdbc78abe3` | 2026-07-07。`ROM_SECTIONS` 化 (`d1b6644`) の直前 |
| `zmk-feature-runtime-macro` | `0a7c3bcefb63f479fe0292aaff2301f2c0440543` | 2026-07-06。keyspace 化 (`3262a1f`) の直前 |
| `zmk-feature-runtime-combo` | `b067f7c2c3aea609fd2d6a9fb00ffe73e2586893` | 2026-07-07 |

この3点で、各モジュールが呼ぶ custom settings の API がすべて揃っていることを
確認済み。custom settings には `zmk-v0.4.0.0` タグがあるが、これは ZMK v0.4 /
Zephyr 4.1 向けなので使わない。

3モジュールの `main` を追跡してはいけない。§2.1 のとおりビルドが通らなくなる。
更新するのは Zephyr 4.1 へ移行した後にする。

## 4. 変更点

### 4.1 `config/west.yml`

`zmk-module-runtime-input-processor` の下へ3 project を追加した。
既存の project とその revision は変更していない。

### 4.2 `snippets/dya-studio-central/dya-studio-central.conf`

central だけで有効にする。左 peripheral には custom settings を登録しないため、
`snippets/dya-studio-peripheral` は変更しない。

```conf
CONFIG_ZMK_CUSTOM_SETTINGS=y
CONFIG_ZMK_CUSTOM_SETTINGS_STUDIO_RPC=y
CONFIG_ZMK_CUSTOM_SETTINGS_LARGE_VALUE_MAX_SIZE=256

CONFIG_ZMK_RUNTIME_MACRO=y
CONFIG_ZMK_RUNTIME_MACRO_STUDIO_RPC=y

CONFIG_ZMK_RUNTIME_COMBO=y
CONFIG_ZMK_RUNTIME_COMBO_STUDIO_RPC=y

CONFIG_ZMK_STUDIO_RPC_RX_BUF_SIZE=192
CONFIG_ZMK_STUDIO_RPC_CUSTOM_SUBSYSTEM_REQUEST_PAYLOAD_MAX_BYTES=192
CONFIG_ZMK_LOW_PRIORITY_THREAD_STACK_SIZE=2048
CONFIG_ZMK_STUDIO_RPC_THREAD_STACK_SIZE=8192
CONFIG_MAIN_STACK_SIZE=2048
```

各値の理由:

- `CONFIG_ZMK_CUSTOM_SETTINGS*` は両モジュールの `select` で自動的に y になるが、
  依存関係を読み取れるよう明示している。
- `LARGE_VALUE_MAX_SIZE=256` は、macro 1件の本体上限
  (`CONFIG_ZMK_RUNTIME_MACRO_MAX_BYTES`、既定 256) を受けられるようにするため。
  この値は「1設定あたりの上限」であり、全設定の RAM を一律に増やすものではない。
- RPC 既定値は RX 30 バイト / custom subsystem payload 25 バイトで、マクロ本体や
  コンボ位置リストの書き込みが入らない。runtime macro の README に合わせて
  192 にした。
- `LOW_PRIORITY_THREAD_STACK_SIZE` の既定は 768。一覧系 notification の encode を
  低優先度ワークキューで行うため 2048 にする。
- `STUDIO_RPC_THREAD_STACK_SIZE=8192` は、固定した runtime macro が `GetMacro` の
  step 一覧を RPC スレッドスタックへ積むため。既定の 4096 のままだと
  `K_ERR_STACK_CHK_FAIL` の watchdog reset でフリーズする (README 記載)。
  これを不要にした改修は、Zephyr 4.1 を要求する版にしか入っていない。
- `MAIN_STACK_SIZE=2048` は custom settings の load 経路 (pool 化された
  large value) への備え。Zephyr 既定の 1024 では起動時にスタックが溢れる
  事例が上流で報告されている。上流はこれを `configdefault` で入れたが、
  §2.1 のとおり Zephyr 3.5 では使えないため、こちらで明示する。

追加していない設定:

- `CONFIG_ZMK_BEHAVIOR_LOCAL_ID_TYPE_CRC16=y`
  runtime macro の README は推奨しているが、モジュールが必要とするのは
  `ZMK_BEHAVIOR_LOCAL_IDS` だけで、これは `CONFIG_ZMK_STUDIO=y` がすでに
  `select` している。現行ファームウェアは既定の
  `ZMK_BEHAVIOR_LOCAL_ID_TYPE_SETTINGS_TABLE` で動いており、CRC16 へ切り替えると
  behavior local ID の採番方式が変わるため、**flash に保存済みのキーマップが
  読めなくなる**。settings 使用量を減らす以外の利点がないので切り替えない。
- custom settings の機能ゲート (`ARRAY` / `RECORD` / `KEYSPACE` など)
  固定した `5be86dc` にはまだ存在しない。array と keyspace は常に組み込まれる。

### 4.3 `boards/shields/torabo_tsuki_lp/torabo_tsuki_lp_right.overlay`

`&rmacro` behavior の定義を追加した。

```dts
#include <behaviors/runtime_macro.dtsi>
```

共通の `config/keymap.keymap` ではなく右 central の overlay に置いている。
`CONFIG_ZMK_RUNTIME_MACRO` を有効にするのが central だけであり、
central/peripheral の設定を分離する §4.1 の方針に合わせるためである。

runtime combo は key position の組み合わせで発火するので、behavior の定義も
keymap への include も必要ない。

## 5. 使い方

### 5.1 マクロ

1. 右 central を USB 接続し、`&lt 3 ENTER` を保持しながら左下外側の
   `&studio_unlock` を押す。
2. DYA Studio へ接続し、custom subsystem 一覧から runtime macro の Web UI を開く。
3. slot (0〜7) を選び、表示名とステップを編集する。
4. **Write Memory** (一時) か **Save** (永続) を押す。
   メモリ上の変更は pending として残るので、**Save Pending** で永続化するか
   **Discard Pending** で保存済みの値へ戻す。
5. DYA Studio の Keymap 画面で、任意のキーへ `Runtime Macro` behavior を割り当て、
   パラメータに 3. の slot 番号を入れる。

固定した版では slot は 0〜`CONFIG_ZMK_RUNTIME_MACRO_COUNT - 1` の固定枠で、
自分で選ぶ。名前で作成・改名する方式は、Zephyr 4.1 を要求する新しい版の
仕様なのでこの構成には入っていない。

既定値: マクロ 8スロット、全マクロ共有プール 1024 バイト、1件あたり 256 バイト。
増やす場合は `CONFIG_ZMK_RUNTIME_MACRO_COUNT` / `_POOL_BYTES` / `_MAX_BYTES` を
central snippet へ追加する
(`_MAX_BYTES` を上げるときは `CONFIG_ZMK_CUSTOM_SETTINGS_LARGE_VALUE_MAX_SIZE` も
同じ値まで上げる)。

キーマップに直接 `&rmacro 0` と書くこともできるが、`config/keymap.keymap` は
左右両方のビルドで使われるため、そのままでは左 peripheral のビルドが
`&rmacro` を解決できずに失敗する。キーへの割り当ては DYA Studio 側で行う。

### 5.2 コンボ

1. 同じ手順で DYA Studio へ接続し、runtime combo の Web UI を開く。
2. slot を選び、名前、behavior、パラメータ、layer mask、キー位置を設定する。
   キー位置は表示されたレイアウト上のキーをクリックして選ぶ。
3. timeout / require prior idle / slow release は、0 のときグローバル設定を継承する。
4. 再起動後も残す場合は persist を有効にして保存する。

既定値: コンボ 8スロット、1コンボあたり最大16キー位置、timeout 50ms。
スロット数は `CONFIG_ZMK_RUNTIME_COMBO_MAX_COMBOS` (最大 63) で変えられる。
1スロットあたり約 64 バイトの RAM キャッシュを消費する。

`config/keymap.keymap` にあるコンパイル時の `combos` ノード (`bt_clear`) は
そのまま動く。runtime combo とは別の仕組みで、互いに干渉しない。

## 6. 受け入れ条件

- GitHub Actions で右 central、左 peripheral、settings reset の3成果物がビルドできる。
- 既存の受け入れ条件 (`docs/dya-studio-torabo-tsuki-lp.md` §10) がすべて維持されている。
  特に、保存済みキーマップと physical layout の選択が失われていない。
- DYA Studio の custom subsystem 一覧に runtime macro と runtime combo が出る。
- unlock 後にマクロの読み書きができる (固定した版の runtime macro subsystem は
  `SECURED` 登録で、閲覧にも unlock が要る)。
- マクロを作成して任意のキーへ割り当て、再起動後も再生できる。
- コンボを作成して発火し、再起動後も残る。
- 左 peripheral のファームウェアサイズと挙動が変わっていない。

## 7. トラブルシューティング

### DYA Studio に runtime macro / runtime combo が出ない

- 右 central の成果物を書き込んだか確認する。左 peripheral には載っていない。
- `dya-studio-central` snippet が build entry に付いているか確認する。
- unlock 済みか確認する。runtime macro は subsystem 全体が `SECURED` 登録なので、
  一覧の表示にも unlock が必要である。

### マクロの保存で「Macro pool full」と出る

- 共有プール (既定 1024 バイト) が埋まっている。不要なマクロを消すか、
  `CONFIG_ZMK_RUNTIME_MACRO_POOL_BYTES` を上げる。

### ビルドが Kconfig の構文エラーや不明な location で失敗する

- `config/west.yml` の3モジュールが §3 の revision のままか確認する。
  `main` を追跡すると §2.1 のとおり Zephyr 3.5 では通らない。

### ビルドが flash / RAM 不足で失敗する

- `CONFIG_ZMK_RUNTIME_COMBO_MAX_COMBOS` と
  `CONFIG_ZMK_RUNTIME_MACRO_COUNT` を必要な数まで下げる。
- `CONFIG_ZMK_RUNTIME_MACRO_POOL_BYTES` を下げる。
- `CONFIG_ZMK_STUDIO_RPC_THREAD_STACK_SIZE=8192` は大きいが、これを下げると
  `GetMacro` でフリーズする。先に上の2つで削る。

### 実機がフリーズする

`docs/dya-studio-torabo-tsuki-lp.md` §11 と同じ手順で切り分ける。
今回追加したモジュールに関係する場合は、
`CONFIG_ZMK_LOW_PRIORITY_THREAD_STACK_SIZE` と
`CONFIG_ZMK_STUDIO_RPC_THREAD_STACK_SIZE` を1つずつ上げて確認する。

## 8. 参考リンク

- [cormoran/zmk-feature-custom-settings](https://github.com/cormoran/zmk-feature-custom-settings)
- [cormoran/zmk-feature-runtime-macro](https://github.com/cormoran/zmk-feature-runtime-macro)
- [cormoran/zmk-feature-runtime-combo](https://github.com/cormoran/zmk-feature-runtime-combo)
- [cormoran/zmk-keyboard-dya2](https://github.com/cormoran/zmk-keyboard-dya2) — 3モジュールを同時に使う参照実装
