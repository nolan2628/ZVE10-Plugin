#include "zvp_ui_internal.h"
#if ZVP_FEAT_WIFI_SHELL
#include "../hal/zvp_hal.h"
#define ZVP_WS_UI_AUTO_FLAG "/log/zvp_wifi_shell.auto"
#endif

typedef enum {
    ZVP_SYS_ITEM_FLIP = 0,
#if ZVP_FEAT_WIFI5G
    ZVP_SYS_ITEM_WIFI,
#endif
    ZVP_SYS_ITEM_TEMP,
    ZVP_SYS_ITEM_RESET,
    ZVP_SYS_ITEM_INFO,
#if ZVP_FEAT_WIFI_SHELL
    ZVP_SYS_ITEM_WSHELL,
#endif
    ZVP_SYS_ITEM_COUNT
} zvp_sys_item_t;

typedef struct zvp_sys_ui_ctx {
    lv_obj_t        *list;
    zvp_ui_v2_row_t  rows[ZVP_SYS_ITEM_COUNT];
} zvp_sys_ui_ctx_t;

static zvp_sys_ui_ctx_t s_sys;

static void trigger_auto_flip_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    zvp_input_set_auto_flip(&rt->input, !rt->input.auto_flip);
    zvp_runtime_save_prefs();
    zvp_logf("ui auto_flip(%s) -> %d", src ? src : "?", rt->input.auto_flip ? 1 : 0);
    zvp_ui_refresh(&rt->ui);
}

#if ZVP_FEAT_WIFI5G
static void trigger_wifi5g_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    bool next = !rt->wifi.enabled;
    zvp_wifi5g_set_armed(&rt->wifi, next);
    zvp_runtime_save_prefs();
    zvp_logf("ui wifi5g(%s) -> next=%d armed=%d state=%d",
             src ? src : "?", next ? 1 : 0, rt->wifi.armed_only ? 1 : 0, (int)rt->wifi.state);
    zvp_ui_refresh(&rt->ui);
}
#endif

static void trigger_temp_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    rt->temp_display_enabled = !rt->temp_display_enabled;
    zvp_runtime_save_prefs();
    zvp_logf("ui temp_overlay(%s) -> %d", src ? src : "?", rt->temp_display_enabled ? 1 : 0);
    zvp_ui_refresh(&rt->ui);
    zvp_ui_sync_overlay(&rt->ui);
}

#if ZVP_FEAT_WIFI_SHELL
static void trigger_wshell_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    bool next = !rt->wifi_shell.enabled;
    int rc = zvp_wifi_shell_set_enabled(&rt->wifi_shell, next);
    if (next && rc == 0) {
        static const char k_auto[] = "1\n";
        (void)zvp_hal_atomic_write_file("/log", ZVP_WS_UI_AUTO_FLAG, k_auto, sizeof(k_auto) - 1u);
    } else if (!next) {
        (void)zvp_hal_remove_file(ZVP_WS_UI_AUTO_FLAG);
    }
    zvp_logf("ui wifi_shell(%s) -> next=%d rc=%d state=%u",
             src ? src : "?", next ? 1 : 0, rc, (unsigned)rt->wifi_shell.state);
    zvp_ui_refresh(&rt->ui);
}
#endif

static void trigger_recovery(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
#if ZVP_FEAT_WIFI5G
    zvp_wifi5g_ctx_t *wifi_ptr = &rt->wifi;
#else
    zvp_wifi5g_ctx_t *wifi_ptr = NULL;
#endif
    zvp_recovery_phase_t ph = zvp_recovery_trigger(&rt->rec, wifi_ptr, zvp_monotonic_ms());
    zvp_logf("ui recovery(%s) -> phase=%d", src ? src : "?", (int)ph);
    zvp_ui_refresh(&rt->ui);
}

static void on_sys_row_press(void *ud)
{
    zvp_sys_item_t id = (zvp_sys_item_t)(uintptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_sys.rows[id].row);
    switch (id) {
        case ZVP_SYS_ITEM_FLIP:
            trigger_auto_flip_toggle(rt, "touch");
            break;
#if ZVP_FEAT_WIFI5G
        case ZVP_SYS_ITEM_WIFI:
            trigger_wifi5g_toggle(rt, "touch");
            break;
#endif
        case ZVP_SYS_ITEM_TEMP:
            trigger_temp_toggle(rt, "touch");
            break;
        case ZVP_SYS_ITEM_RESET:
            trigger_recovery(rt, "touch");
            break;
#if ZVP_FEAT_WIFI_SHELL
        case ZVP_SYS_ITEM_WSHELL:
            trigger_wshell_toggle(rt, "touch");
            break;
#endif
        case ZVP_SYS_ITEM_INFO:
        default:
            break;
    }
}

static void system_build(zvp_ui_t *ui, lv_obj_t *page)
{
    (void)ui;
    memset(&s_sys, 0, sizeof(s_sys));

    bool has_scroll = ((int)ZVP_SYS_ITEM_COUNT > 5);
    s_sys.list = zvp_ui_v2_list_create(page, 0, 0, ZVP_SCREEN_WIDTH, 352, 8, has_scroll);

    zvp_ui_v2_make_row(
        s_sys.list,
        ZVP_TR("屏幕翻转自适应", "Auto Flip 180°", "Tự xoay 180°", "180°反転自動追従", "กลับจอ 180° อัตโนมัติ", "Putar Layar 180°", "螢幕翻轉自適應"),
        ZVP_TR("自动跟随当前翻折朝向", "Auto-follow LCD hinge", "Tự xoay theo màn hình", "液晶回転に追従", "ตามมุมจออัตโนมัติ", "Ikuti posisi layar", "自動跟隨目前翻轉方向"),
        true, false, false, has_scroll,
        on_sys_row_press, NULL, (void *)(uintptr_t)ZVP_SYS_ITEM_FLIP,
        &s_sys.rows[ZVP_SYS_ITEM_FLIP]);

#if ZVP_FEAT_WIFI5G
    zvp_ui_v2_make_row(
        s_sys.list,
        ZVP_TR("5GHz Wi-Fi (中国区)", "5GHz Wi-Fi (CN)", "Wi-Fi 5GHz (CN)", "5GHz Wi-Fi (中国)", "5GHz Wi-Fi (จีน)", "5GHz Wi-Fi (CN)", "5GHz Wi-Fi (中國區)"),
        ZVP_TR("开启 Wi-Fi 时激活 5GHz 频段", "Unlock 5GHz band when Wi-Fi starts", "Bật 5GHz khi mở Wi-Fi", "Wi-Fi 起動時に 5GHz 有効化", "เปิด 5GHz เมื่อใช้ Wi-Fi", "Buka pita 5GHz saat Wi-Fi aktif", "開啟 Wi-Fi 時啟用 5GHz 頻段"),
        false, true, false, has_scroll,
        on_sys_row_press, NULL, (void *)(uintptr_t)ZVP_SYS_ITEM_WIFI,
        &s_sys.rows[ZVP_SYS_ITEM_WIFI]);
#endif

    zvp_ui_v2_make_row(
        s_sys.list,
        ZVP_TR("温度浮窗", "Temp Overlay", "Nhiệt độ", "温度表示", "แสดงอุณหภูมิ", "Info Suhu", "溫度浮窗"),
        ZVP_TR("常显机身与电池温度 HUD", "Show live body & battery temperature HUD", "Hiện nhiệt độ thân / pin", "本体と電池の温度を表示", "แสดงอุณหภูมิตัวกล้อง/แบต", "Tampil suhu bodi & baterai", "常顯機身與電池溫度 HUD"),
        true, false, false, has_scroll,
        on_sys_row_press, NULL, (void *)(uintptr_t)ZVP_SYS_ITEM_TEMP,
        &s_sys.rows[ZVP_SYS_ITEM_TEMP]);

    zvp_ui_v2_make_row(
        s_sys.list,
        ZVP_TR("安全复位", "Safe Reset", "Đặt lại", "安全リセット", "รีเซ็ตปลอดภัย", "Reset Aman", "安全復位"),
        ZVP_TR("恢复全部默认设置 (需连续确认两次)", "Restore all plugin defaults (Tap 2x to confirm)", "Chạm 2 lần để khôi phục", "全設定を初期化 (2回押しで確認)", "คืนค่าเดิมทั้งหมด (กด 2 ครั้ง)", "Pulihkan bawaan (Ketuk 2x)", "恢復全部預設設定 (需連續確認兩次)"),
        false, true, false, has_scroll,
        on_sys_row_press, NULL, (void *)(uintptr_t)ZVP_SYS_ITEM_RESET,
        &s_sys.rows[ZVP_SYS_ITEM_RESET]);

    zvp_ui_v2_make_row(
        s_sys.list,
        ZVP_TR("SD 卡门禁与开源信息", "SD Gate & About", "Thẻ SD & Thông tin", "SDゲート / OSS情報", "SD Gate & ข้อมูล", "SD Gate & Info", "SD 卡門禁與開源資訊"),
        ZVP_TR("SD Gate: 已激活 (B:/ZVP_OFF) · 免费开源禁止倒卖",
               "SD Gate: Active (B:/ZVP_OFF) · Free OSS",
               "SD Gate: Bật (B:/ZVP_OFF) · Mã nguồn mở",
               "SDゲート: 有効 (B:/ZVP_OFF) · 無料OSS",
               "SD Gate: ทำงาน (B:/ZVP_OFF) · โอเพนซอร์สฟรี", "SD Gate: Aktif (B:/ZVP_OFF) · Sumber Terbuka", "SD Gate: 已啟用 (B:/ZVP_OFF) · 免費開源禁止倒賣"),
        false, true, false, has_scroll,
        on_sys_row_press, NULL, (void *)(uintptr_t)ZVP_SYS_ITEM_INFO,
        &s_sys.rows[ZVP_SYS_ITEM_INFO]);

#if ZVP_FEAT_WIFI_SHELL
    zvp_ui_v2_make_row(
        s_sys.list,
        "Wi-Fi Debug Shell",
        "TCP 9023 debug service",
        true, false, false, has_scroll,
        on_sys_row_press, NULL, (void *)(uintptr_t)ZVP_SYS_ITEM_WSHELL,
        &s_sys.rows[ZVP_SYS_ITEM_WSHELL]);
#endif
}

static void system_refresh(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    (void)ui;
    if (!rt || !s_sys.list) return;

    const char *flip_sub = rt->input.auto_flip
        ? (rt->input.hw_flipped
               ? ZVP_TR("自动跟随 · 当前 180°", "Auto-follow LCD hinge · Now 180°", "Tự động · 180°", "自動追従 · 現在 180°", "อัตโนมัติ · ตอนนี้ 180°", "Otomatis · Kini 180°", "自動跟隨 · 當前 180°")
               : ZVP_TR("自动跟随 · 当前正向", "Auto-follow LCD hinge · Now Normal", "Tự động · Thường", "自動追従 · 現在 正立", "อัตโนมัติ · ตอนนี้ปกติ", "Otomatis · Kini Normal", "自動跟隨 · 當前正向"))
        : ZVP_TR("锁定正向不翻转", "Keep Normal", "Giữ nguyên", "正立固定 (反転なし)", "ล็อกแนวปกติ", "Tetap Normal", "鎖定正向不翻轉");
    zvp_ui_v2_row_set(&s_sys.rows[ZVP_SYS_ITEM_FLIP], rt->input.auto_flip, false,
                      NULL, ZVP_UI_TONE_NEUTRAL, flip_sub);

#if ZVP_FEAT_WIFI5G
    bool wifi_on = rt->wifi.enabled;
    bool wifi_active = wifi_on && (rt->wifi.state == ZVP_PATCH_ACTIVE);
    bool wifi_ready = wifi_on && rt->wifi.armed_only;
    const char *wf_pill = wifi_active ? ZVP_TR("已激活", "Active", "Đã kích", "有効", "ทำงาน", "Aktif", "已啟用")
                        : (wifi_ready ? ZVP_TR("已就绪", "Ready", "Sẵn sàng", "待機", "พร้อม", "Siap", "已就緒")
                        : (wifi_on    ? ZVP_TR("等待中", "Wait", "Đang chờ", "待機中", "รอ", "Tunggu", "等待中")
                                      : ZVP_TR("已关闭", "OFF", "Tắt", "無効", "ปิด", "OFF", "已關閉")));
    zvp_ui_tone_t wf_tone = wifi_active ? ZVP_UI_TONE_GREEN
                          : (wifi_on ? ZVP_UI_TONE_AMBER : ZVP_UI_TONE_NEUTRAL);
    const char *wf_sub = wifi_active ? ZVP_TR("中国区 5GHz (XR76/143) 已激活", "CN 5GHz Active", "Đã bật 5GHz", "中国 5GHz 有効", "เปิด 5GHz จีนแล้ว", "CN 5GHz Aktif", "中國區 5GHz 已啟用")
                       : (wifi_ready ? ZVP_TR("按需激活 · 启用 Wi-Fi 时生效", "Starts when Wi-Fi is used", "Bật khi dùng Wi-Fi", "Wi-Fi 起動時に自動有効化", "เปิดอัตโนมัติเมื่อใช้ Wi-Fi", "Aktif saat Wi-Fi dipakai", "按需啟用 · 啟用 Wi-Fi 時生效")
                       : (wifi_on    ? ZVP_TR("等待 NetService 加载", "Waiting for NetService", "Đang chờ NetService", "NetService 待機中", "รอโหลด NetService", "Menunggu NetService", "等待 NetService 載入")
                                     : ZVP_TR("待机 (使用原厂 2.4GHz)", "Standby (Stock 2.4G)", "Chờ (2.4G gốc)", "待機 (純正 2.4GHz)", "รอใช้งาน (2.4G เดิม)", "Siaga (2.4G Bawaan)", "待機 (使用原廠 2.4GHz)")));
    zvp_ui_v2_row_set(&s_sys.rows[ZVP_SYS_ITEM_WIFI], wifi_on, false,
                      wf_pill, wf_tone, wf_sub);
#endif

    zvp_ui_v2_row_set(&s_sys.rows[ZVP_SYS_ITEM_TEMP], rt->temp_display_enabled, false,
                      NULL, ZVP_UI_TONE_NEUTRAL, NULL);

    if (rt->rec.phase == ZVP_REC_ARMED) {
        zvp_ui_v2_row_set(&s_sys.rows[ZVP_SYS_ITEM_RESET], true, false,
                          ZVP_TR("确认!", "ARMED!", "XÁC NHẬN", "確認!", "ยืนยัน!", "KONFIRM", "確認!"),
                          ZVP_UI_TONE_RED,
                          ZVP_TR("再次按 OK 立即重置全部插件设置！", "Press OK again to RESET all settings!", "Nhấn OK lần nữa để ĐẶT LẠI!", "再度 OK で全設定を初期化！", "กด OK อีกครั้งเพื่อรีเซ็ตทั้งหมด!", "Tekan OK lagi untuk RESET semua!", "再次按 OK 立即重置全部外掛設定！"));
    } else if (rt->rec.phase == ZVP_REC_DONE) {
        zvp_ui_v2_row_set(&s_sys.rows[ZVP_SYS_ITEM_RESET], true, false,
                          ZVP_TR("完成", "Done", "Xong", "完了", "เสร็จ", "Selesai", "完成"),
                          ZVP_UI_TONE_GREEN,
                          ZVP_TR("已复位至出厂默认，建议重启相机生效", "Reset complete. Reboot camera to apply.", "Đã đặt lại. Hãy khởi động lại.", "初期化完了。再起動して反映", "รีเซ็ตเสร็จสิ้น กรุณารีสตาร์ทกล้อง", "Reset selesai. Reboot kamera.", "已復位至出廠預設，建議重啟相機生效"));
    } else {
        zvp_ui_v2_row_set(&s_sys.rows[ZVP_SYS_ITEM_RESET], false, false,
                          ZVP_TR("复位", "Reset", "Đặt lại", "初期化", "รีเซ็ต", "Reset", "復位"),
                          ZVP_UI_TONE_AMBER,
                          ZVP_TR("恢复全部默认设置 (保留 SD 卡滤镜)", "Restore all plugin defaults (keeps SD LUTs)", "Xóa cấu hình, giữ LUT SD", "設定初期化 (SD LUT保持)", "คืนค่าเดิม (คง LUT บน SD)", "Pulihkan bawaan (LUT aman)", "恢復全部預設設定 (保留 SD 卡濾鏡)"));
    }

    zvp_ui_v2_row_set(&s_sys.rows[ZVP_SYS_ITEM_INFO], false, false,
                      ZVP_TR("已激活", "Active", "Bật", "有効", "ทำงาน", "Aktif", "已啟用"),
                      ZVP_UI_TONE_GREEN, NULL);

#if ZVP_FEAT_WIFI_SHELL
    {
        char ws_buf[96];
        zvp_wifi_shell_format_status(&rt->wifi_shell, ws_buf, sizeof(ws_buf));
        zvp_ui_v2_row_set(&s_sys.rows[ZVP_SYS_ITEM_WSHELL], rt->wifi_shell.enabled, false,
                          NULL, ZVP_UI_TONE_NEUTRAL, ws_buf);
    }
#endif
}

static lv_obj_t *system_initial_focus(void)
{
    return s_sys.rows[0].row;
}

static bool system_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    (void)rt;
    return zvp_ui_v2_list_on_key(ui, s_sys.rows, (int)ZVP_SYS_ITEM_COUNT, act_mask);
}

const zvp_ui_page_ops_t g_zvp_ui_page_system = {
    .build             = system_build,
    .build_layers      = NULL,
    .refresh           = system_refresh,
    .sync_overlay      = NULL,
    .get_initial_focus = system_initial_focus,
    .on_key            = system_on_key,
    .handle_modal_key  = NULL,
    .on_leave          = NULL,
    .reset_state       = NULL,
};
