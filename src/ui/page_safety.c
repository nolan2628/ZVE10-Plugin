#include "zvp_ui_internal.h"
#include "zvp_safety_shutter.h"

#define ZVP_SAFETY_UI_ROW_COUNT 6

typedef struct zvp_safety_ui_ctx {
    lv_obj_t           *root;
    lv_obj_t           *btn_back;
    zvp_ui_v2_subrow_t  rows[ZVP_SAFETY_UI_ROW_COUNT];
    lv_obj_t           *status_box;
    lv_obj_t           *status_lbl;
    void              (*on_exit)(zvp_ui_t *ui);
} zvp_safety_ui_ctx_t;

typedef struct zvp_safety_toast_ctx {
    lv_obj_t *win;
    lv_obj_t *lbl;
} zvp_safety_toast_ctx_t;

static zvp_safety_ui_ctx_t    s_saf;
static zvp_safety_toast_ctx_t s_saf_toast;

static uint32_t safety_wrap_step(uint32_t cur, uint32_t count, int delta)
{
    if (count == 0u) {
        return 0u;
    }
    int32_t v = ((int32_t)cur + (delta % (int32_t)count) + (int32_t)count) % (int32_t)count;
    return (uint32_t)v;
}

static void trigger_safety_step(zvp_runtime_t *rt, uint32_t row_idx, int delta, const char *src)
{
    if (!rt || row_idx >= ZVP_SAFETY_UI_ROW_COUNT) {
        return;
    }
    switch (row_idx) {
    case 0u:
        rt->safety.preset = (zvp_safety_preset_t)safety_wrap_step(
            (uint32_t)rt->safety.preset, (uint32_t)ZVP_SAFETY_PRESET_COUNT, delta);
        break;
    case 1u:
        rt->safety.manual_focal_idx = (uint8_t)safety_wrap_step(
            rt->safety.manual_focal_idx, zvp_safety_focal_count(), delta);
        break;
    case 2u:
        rt->safety.mult_idx = (uint8_t)safety_wrap_step(
            rt->safety.mult_idx, zvp_safety_mult_count(), delta);
        break;
    case 3u:
        rt->safety.crop_15x = !rt->safety.crop_15x;
        break;
    case 4u:
        rt->safety.steady_speed_idx = (uint8_t)safety_wrap_step(
            rt->safety.steady_speed_idx, zvp_safety_speed_count(), delta);
        rt->safety.preset = ZVP_SAFETY_PRESET_STEADY;
        break;
    case 5u:
        rt->safety.action_speed_idx = (uint8_t)safety_wrap_step(
            rt->safety.action_speed_idx, zvp_safety_speed_count(), delta);
        rt->safety.preset = ZVP_SAFETY_PRESET_ACTION;
        break;
    default:
        break;
    }

    int rc = zvp_safety_apply(&rt->safety);
    zvp_runtime_save_prefs();
    zvp_logf("[safety] %s row=%u delta=%d preset=%u rc=%d",
             src ? src : "?", (unsigned)row_idx, delta,
             (unsigned)rt->safety.preset, rc);
    zvp_ui_refresh(&rt->ui);
}

static void on_safety_back_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt && s_saf.on_exit) {
        s_saf.on_exit(&rt->ui);
    }
}

static void on_safety_subrow_press(void *ud)
{
    uint32_t row_idx = (uint32_t)(uintptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || row_idx >= ZVP_SAFETY_UI_ROW_COUNT) {
        return;
    }
    zvp_ui_set_focus_obj(&rt->ui, s_saf.rows[row_idx].row);
    trigger_safety_step(rt, row_idx, 1, "press");
}

static void on_safety_subrow_cycle(int delta, void *ud)
{
    uint32_t row_idx = (uint32_t)(uintptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || row_idx >= ZVP_SAFETY_UI_ROW_COUNT) {
        return;
    }
    zvp_ui_set_focus_obj(&rt->ui, s_saf.rows[row_idx].row);
    trigger_safety_step(rt, row_idx, delta, "cycle");
}

void zvp_ui_safety_subpage_build(zvp_ui_t *ui, lv_obj_t *parent,
                                 void (*on_exit)(zvp_ui_t *ui))
{
    (void)ui;
    memset(&s_saf, 0, sizeof(s_saf));
    s_saf.root = parent;
    s_saf.on_exit = on_exit;

    (void)zvp_ui_v2_subhead_create(
        parent,
        ZVP_TR("安全快门", "Safety Shutter", "Tốc độ an toàn", "安全シャッター", "ชัตเตอร์ปลอดภัย", "Rana Aman", "安全快門"),
        on_safety_back_clicked, NULL,
        &s_saf.btn_back, NULL);

    lv_obj_t *list = zvp_ui_v2_list_create(parent, 0, 45, 640, 304, 6, true);

    static const char *const k_row_titles[ZVP_SAFETY_UI_ROW_COUNT] = {
        ZVP_TR("预设模式", "Preset Mode", "Chế độ", "プリセット", "โหมดพรีเซ็ต", "Mode Preset", "預設模式"),
        ZVP_TR("手动焦距 (无触点)", "Manual Focal", "Tiêu cự tay", "手動焦点距離", "ทางยาวโฟกัส (มือหมุน)", "Fokal Manual", "手動焦距 (無觸點)"),
        ZVP_TR("安全倍率系数", "Safety Mult", "Hệ số an toàn", "安全倍率係数", "ตัวคูณความเร็ว", "Pengali Aman", "安全倍率係數"),
        ZVP_TR("APS-C 1.5x 系数", "1.5x Crop Factor", "Hệ số 1.5x", "APS-C 1.5x 換算", "ตัวคูณ 1.5x APS-C", "Faktor Crop 1.5x", "APS-C 1.5x 係數"),
        ZVP_TR("稳妥固定速度", "Steady Speed", "Tốc độ ổn định", "手ブレ防止速度", "ความเร็วกันสั่น", "Kecepatan Stabil", "穩妥固定速度"),
        ZVP_TR("抓拍固定速度", "Action Speed", "Tốc độ hành động", "動体撮影速度", "ความเร็วแอ็กชัน", "Kecepatan Aksi", "抓拍固定速度"),
    };

    static const char *const k_row_subs[ZVP_SAFETY_UI_ROW_COUNT] = {
        ZVP_TR("自动镜头焦距或固定底线速度", "Auto lens focal floor or fixed speed", "Chọn tự động theo ống kính hay cố định", "レンズ自動連動 / 固定下限", "อิงเลนส์อัตโนมัติหรือล็อคค่าคงที่", "Otomatis lensa atau kecepatan tetap", "自動鏡頭焦距或固定底線速度"),
        ZVP_TR("用于无电子触点手动镜头", "Fallback focal length for manual lens", "Tiêu cự cho ống kính quay tay", "電子接点なしレンズ用", "ใช้สำหรับเลนส์มือหมุนไร้ขั้วไฟฟ้า", "Fokal untuk lensa manual tanpa kontak", "用於無電子觸點手動鏡頭"),
        ZVP_TR("相对安全快门倒数的倍数", "Multiplier over 1/focal floor", "Hệ số nhân cho tốc độ an toàn", "1/焦点距離 に対する倍率", "ตัวคูณเพิ่มจาก 1/ทางยาวโฟกัส", "Pengali batas rana aman", "相對安全快門倒數的倍數"),
        ZVP_TR("按 APS-C 等效 1.5x 焦距计算", "Apply 1.5x APS-C equivalent crop", "Tính theo tiêu cự quy đổi 1.5x", "APS-C 1.5x 換算を適用", "คำนวณตามระยะเทียบเท่า 1.5x", "Terapkan faktor crop 1.5x APS-C", "按 APS-C 等效 1.5x 焦距計算"),
        ZVP_TR("选择后自动切换至稳妥预设", "Selecting activates Steady preset", "Chọn sẽ bật chế độ ổn định", "選択で手ブレ防止モードへ切替", "เลือกเพื่อเปิดโหมดกันสั่น", "Otomatis aktifkan preset Stabil", "選擇後自動切換至穩妥預設"),
        ZVP_TR("选择后自动切换至抓拍预设", "Selecting activates Action preset", "Chọn sẽ bật chế độ hành động", "選択で動体撮影モードへ切替", "เลือกเพื่อเปิดโหมดแอ็กชัน", "Otomatis aktifkan preset Aksi", "選擇後自動切換至抓拍預設"),
    };

    for (uint32_t i = 0u; i < ZVP_SAFETY_UI_ROW_COUNT; ++i) {
        if (i == 3u) {
            zvp_ui_v2_make_subrow(list, k_row_titles[i], k_row_subs[i],
                                  ZVP_UI_SUBROW_SWITCH, true,
                                  on_safety_subrow_press, NULL,
                                  (void *)(uintptr_t)i, &s_saf.rows[i]);
        } else {
            zvp_ui_v2_make_subrow(list, k_row_titles[i], k_row_subs[i],
                                  ZVP_UI_SUBROW_CYCLE, true,
                                  on_safety_subrow_press, on_safety_subrow_cycle,
                                  (void *)(uintptr_t)i, &s_saf.rows[i]);
        }
    }

    s_saf.status_box = zvp_ui_v2_make_sub_status(parent, &s_saf.status_lbl);
}

void zvp_ui_safety_subpage_refresh(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    (void)ui;
    if (!rt || !s_saf.rows[0].row) {
        return;
    }

    const zvp_safety_shutter_ctx_t *sc = &rt->safety;
    const int ui_lang = ZVP_TR(1, 0, 2, 3, 4, 5, 6);
    uint16_t mf = zvp_safety_focal_at(sc->manual_focal_idx);

    char vbuf[40];
    bool preset_on = (sc->preset != ZVP_SAFETY_PRESET_OFF);
    zvp_ui_v2_subrow_set(&s_saf.rows[0], preset_on, false,
                         zvp_safety_preset_label(sc->preset, ui_lang),
                         preset_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);

    snprintf(vbuf, sizeof(vbuf), "%umm", (unsigned)mf);
    bool manual_active = (!sc->has_electronic_lens && sc->preset == ZVP_SAFETY_PRESET_AUTO_LENS);
    zvp_ui_v2_subrow_set(&s_saf.rows[1], manual_active, false, vbuf,
                         manual_active ? ZVP_UI_TONE_AMBER : ZVP_UI_TONE_NEUTRAL, NULL);

    bool mult_custom = (sc->mult_idx != 2u);
    zvp_ui_v2_subrow_set(&s_saf.rows[2], false, false,
                         zvp_safety_mult_label(sc->mult_idx, ui_lang),
                         mult_custom ? ZVP_UI_TONE_AMBER : ZVP_UI_TONE_NEUTRAL, NULL);

    zvp_ui_v2_subrow_set(&s_saf.rows[3], sc->crop_15x, false, NULL, ZVP_UI_TONE_GREEN, NULL);

    const zvp_safety_speed_item_t *st_sp = zvp_safety_speed_at(sc->steady_speed_idx);
    bool steady_on = (sc->preset == ZVP_SAFETY_PRESET_STEADY);
    zvp_ui_v2_subrow_set(&s_saf.rows[4], steady_on, false,
                         st_sp ? st_sp->label : "--",
                         steady_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);

    const zvp_safety_speed_item_t *ac_sp = zvp_safety_speed_at(sc->action_speed_idx);
    bool action_on = (sc->preset == ZVP_SAFETY_PRESET_ACTION);
    zvp_ui_v2_subrow_set(&s_saf.rows[5], action_on, false,
                         ac_sp ? ac_sp->label : "--",
                         action_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);

    if (s_saf.status_box && s_saf.status_lbl) {
        char stbuf[128], sspd[24];
        zvp_ui_format_safety_frac(sc->eff_still_numer, sc->eff_still_denom, sspd, sizeof(sspd));
        if (!preset_on) {
            snprintf(stbuf, sizeof(stbuf), "%s",
                     ZVP_TR("当前: 已关闭 · 原厂自动快门逻辑",
                            "Active: OFF · Stock auto shutter",
                            "Đang tắt · Màn trập gốc",
                            "現在: 切 · 純正シャッター制御",
                            "สถานะ: ปิด · ใช้ค่าชัตเตอร์เดิม",
                            "Aktif: OFF · Rana otomatis bawaan",
                            "目前: 已關閉 · 原廠自動快門邏輯"));
            zvp_ui_v2_set_sub_status(s_saf.status_box, s_saf.status_lbl, stbuf, ZVP_UI_TONE_NEUTRAL);
        } else if (sc->has_electronic_lens && sc->live_focal_x10 > 0u) {
            snprintf(stbuf, sizeof(stbuf),
                     ZVP_TR("当前: %u.%umm(电子) · 底线 %s (%s)",
                            "Active: %u.%umm (E-Lens) · Floor %s (%s)",
                            "Hiện tại: %u.%umm · Sàn %s (%s)",
                            "現在: %u.%umm(電子) · 下限 %s (%s)",
                            "ใช้งาน: %u.%umm · ขั้นต่ำ %s (%s)",
                            "Aktif: %u.%umm (Lensa-E) · Min %s (%s)",
                            "目前: %u.%umm(電子) · 底線 %s (%s)"),
                     (unsigned)(sc->live_focal_x10 / 10u),
                     (unsigned)(sc->live_focal_x10 % 10u),
                     sspd, zvp_safety_preset_label(sc->preset, ui_lang));
            zvp_ui_v2_set_sub_status(s_saf.status_box, s_saf.status_lbl, stbuf, ZVP_UI_TONE_GREEN);
        } else {
            snprintf(stbuf, sizeof(stbuf),
                     ZVP_TR("当前: %umm · 底线 %s (%s)",
                            "Active: %umm · Floor %s (%s)",
                            "Hiện tại: %umm · Sàn %s (%s)",
                            "現在: %umm · 下限 %s (%s)",
                            "ใช้งาน: %umm · ขั้นต่ำ %s (%s)",
                            "Aktif: %umm · Min %s (%s)",
                            "目前: %umm · 底線 %s (%s)"),
                     (unsigned)mf, sspd, zvp_safety_preset_label(sc->preset, ui_lang));
            zvp_ui_v2_set_sub_status(s_saf.status_box, s_saf.status_lbl, stbuf, ZVP_UI_TONE_GREEN);
        }
    }
}

lv_obj_t *zvp_ui_safety_subpage_initial_focus(void)
{
    return s_saf.rows[0].row ? s_saf.rows[0].row : s_saf.btn_back;
}

bool zvp_ui_safety_subpage_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    (void)rt;
    if (!ui || !s_saf.rows[0].row) {
        return false;
    }
    return zvp_ui_v2_sub_on_key(ui, s_saf.btn_back, s_saf.rows, ZVP_SAFETY_UI_ROW_COUNT,
                                act_mask, s_saf.on_exit);
}

void zvp_ui_safety_format_summary(const zvp_runtime_t *rt, char *buf, size_t cap, bool *out_active)
{
    if (!rt || !buf || cap == 0u) {
        return;
    }
    const zvp_safety_shutter_ctx_t *sc = &rt->safety;
    const int ui_lang = ZVP_TR(1, 0, 2, 3, 4, 5, 6);
    char sspd[24];
    zvp_ui_format_safety_frac(sc->eff_still_numer, sc->eff_still_denom, sspd, sizeof(sspd));
    if (out_active) {
        *out_active = (sc->preset != ZVP_SAFETY_PRESET_OFF);
    }
    if (sc->preset == ZVP_SAFETY_PRESET_OFF) {
        snprintf(buf, cap, "%s", ZVP_TR("已关闭 · 原厂逻辑", "OFF · Stock", "Tắt · Gốc", "切 · 純正制御", "ปิด · ค่าเดิม", "OFF · Bawaan", "已關閉 · 原廠邏輯"));
    } else if (sc->has_electronic_lens && sc->live_focal_x10 > 0u) {
        snprintf(buf, cap, "%u.%umm · %s (%s)",
                 (unsigned)(sc->live_focal_x10 / 10u),
                 (unsigned)(sc->live_focal_x10 % 10u),
                 sspd, zvp_safety_preset_label(sc->preset, ui_lang));
    } else {
        snprintf(buf, cap, "%umm · %s (%s)",
                 (unsigned)zvp_safety_focal_at(sc->manual_focal_idx),
                 sspd, zvp_safety_preset_label(sc->preset, ui_lang));
    }
}

void zvp_ui_safety_reset_state(void)
{
}

/* ============================================================================
 * 快捷键循环安全快门时顶部 B1 Toast 浮标
 * ========================================================================== */

void zvp_ui_safety_toast_build(zvp_ui_t *ui, lv_obj_t *scr)
{
    (void)ui;
    memset(&s_saf_toast, 0, sizeof(s_saf_toast));

    s_saf_toast.win = lv_obj_create(scr);
    lv_obj_set_pos(s_saf_toast.win, 140, 14);
    lv_obj_set_size(s_saf_toast.win, 360, 42);
    lv_obj_set_style_bg_color(s_saf_toast.win, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(s_saf_toast.win, ZVP_UI_OPA_B1_DEEP, 0);
    lv_obj_set_style_border_width(s_saf_toast.win, 1, 0);
    lv_obj_set_style_border_color(s_saf_toast.win, ZVP_COLOR_WHITE, 0);
    lv_obj_set_style_border_opa(s_saf_toast.win, ZVP_UI_OPA_B1_DIVIDER, 0);
    lv_obj_set_style_radius(s_saf_toast.win, 0, 0);
    lv_obj_set_style_shadow_width(s_saf_toast.win, 0, 0);
    lv_obj_set_style_pad_hor(s_saf_toast.win, 12, 0);
    lv_obj_set_style_pad_ver(s_saf_toast.win, 0, 0);
    lv_obj_set_scrollbar_mode(s_saf_toast.win, LV_SCROLLBAR_MODE_OFF);
    lv_obj_clear_flag(s_saf_toast.win, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    s_saf_toast.lbl = zvp_ui_make_label(s_saf_toast.win, "", &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_set_width(s_saf_toast.lbl, 336);
    lv_label_set_long_mode(s_saf_toast.lbl, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(s_saf_toast.lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(s_saf_toast.lbl);
    lv_obj_add_flag(s_saf_toast.win, LV_OBJ_FLAG_HIDDEN);
}

void zvp_ui_safety_toast_hide(void)
{
    if (s_saf_toast.win) {
        lv_obj_add_flag(s_saf_toast.win, LV_OBJ_FLAG_HIDDEN);
    }
}

void zvp_ui_show_safety_toast(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    if (!ui || !ui->built || !s_saf_toast.win || !s_saf_toast.lbl || !rt) {
        return;
    }
    bool show = (!rt->input.menu_visible && !rt->input.lut_drawer_open) &&
                (rt->safety_toast_until_ms != 0u);
    if (!show) {
        lv_obj_add_flag(s_saf_toast.win, LV_OBJ_FLAG_HIDDEN);
        return;
    }

    const zvp_safety_shutter_ctx_t *sc = &rt->safety;
    const int ui_lang = ZVP_TR(1, 0, 2, 3, 4, 5, 6);
    char sspd[24], tbuf[96];
    zvp_ui_format_safety_frac(sc->eff_still_numer, sc->eff_still_denom, sspd, sizeof(sspd));
    if (sc->preset == ZVP_SAFETY_PRESET_OFF) {
        snprintf(tbuf, sizeof(tbuf), "%s", ZVP_TR("安全快门: 已关闭 (原厂)", "Safety: OFF (Stock)", "An toàn: Tắt", "安全SS: 切 (純正)", "ชัตเตอร์ปลอดภัย: ปิด", "Rana Aman: OFF (Bawaan)", "安全快門: 已關閉 (原廠)"));
    } else {
        snprintf(tbuf, sizeof(tbuf), ZVP_TR("安全快门: %s (%s)", "Safety: %s (%s)", "An toàn: %s (%s)", "安全SS: %s (%s)", "ชัตเตอร์ปลอดภัย: %s (%s)", "Rana Aman: %s (%s)", "安全快門: %s (%s)"),
                 zvp_safety_preset_label(sc->preset, ui_lang), sspd);
    }
    zvp_ui_set_label_if_changed(s_saf_toast.lbl, tbuf);
    lv_obj_clear_flag(s_saf_toast.win, LV_OBJ_FLAG_HIDDEN);
}
