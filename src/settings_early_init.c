// SPDX-License-Identifier: MIT

/*
 * settings サブシステムを、BLE まわりの初期化より先に初期化する。
 *
 * Zephyr の settings_subsys_init() は、最初の呼び出しで動的ハンドラの一覧を
 * 空にする (settings_init() の sys_slist_init())。ZMK では zmk_ble_init() の
 * bt_enable() がこれを最初に呼ぶ。一方、split central の
 * zmk_split_bt_central_init() は同じ優先度 (CONFIG_ZMK_BLE_INIT_PRIORITY) の
 * SYS_INIT で "ble_central" ハンドラを settings_register() する。
 *
 * 同じ優先度の SYS_INIT の実行順はリンク順で決まる。split central の側が先に
 * 走ると、登録した "ble_central" ハンドラが後から消され、settings_load() の
 * commit で finish_init() が呼ばれない。その結果、右は左を探す scan を
 * 始めない (エラーもログも出ない)。
 *
 * ここで先に初期化しておけば、後の settings_subsys_init() は何もしない。
 */

#include <zephyr/init.h>
#include <zephyr/settings/settings.h>
#include <zephyr/sys/util.h>

#if IS_ENABLED(CONFIG_SETTINGS) && IS_ENABLED(CONFIG_ZMK_BLE)

#define SETTINGS_EARLY_INIT_PRIORITY 0

BUILD_ASSERT(SETTINGS_EARLY_INIT_PRIORITY < CONFIG_ZMK_BLE_INIT_PRIORITY,
             "settings must be initialized before the BLE init hooks");

static int settings_early_init(void) { return settings_subsys_init(); }

SYS_INIT(settings_early_init, APPLICATION, SETTINGS_EARLY_INIT_PRIORITY);

#endif
