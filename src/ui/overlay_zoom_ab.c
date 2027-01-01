#include "zvp_ui_internal.h"

#if ZVP_FEAT_ZOOM_LEVER

/* ============================================================================
 * 底部无焦点透明悬浮工具条：A-B 自动变焦（Optical / Clear Image / Digital）
 * 注意：此窗口永远不接收按键焦点，拍照按键/拨盘始终透传给 Sony 原厂视图；
 * 仅响应点击（Set A / Set B / Go A<->B / Mode / Speed / Hide）。
 * ========================================================================== */
typedef struct zvp_abz_ui {
    bool      built;
    lv_obj_t *win;
    lv_obj_t *lbl_live;
    lv_obj_t *btn_mode;
    lv_obj_t *lbl_mode;
    lv_obj_t *btn_spd;
    lv_obj_t *lbl_spd;
    lv_obj_t *btn_close;
    lv_obj_t *btn_a;
    lv_obj_t *lbl_a_title;
    lv_obj_t *lbl_a_val;
    lv_obj_t *btn_b;
    lv_obj_t *lbl_b_title;
    lv_obj_t *lbl_b_val;
    lv_obj_t *btn_go;
    lv_obj_t *lbl_go_title;
    lv_obj_t *lbl_go_val;
} zvp_abz_ui_t;

static zvp_abz_ui_t s_abz;

void zvp_ui_abz_fmt_mag(int32_t mag_x100, bool valid, char *buf, size_t cap)
{
    if (!buf || cap == 0u) return;
    if (!valid || mag_x100 < 100) {
        snprintf(buf, cap, "--");
        return;
    }
    int32_t whole = mag_x100 / 100;
    int32_t frac = mag_x100 % 100;
    if ((frac % 10) == 0) {
        snprintf(buf, cap, "%d.%dx", (int)whole, (int)(frac / 10));
    } else {
        snprintf(buf, cap, "%d.%02dx", (int)whole, (int)frac);
    }
}

static void on_abz_set_a_clicked(lv_event_t *e)
{
    (void)e;
    zvp_abz_set_point(zvp_runtime_get(), false);
}

static void on_abz_set_b_clicked(lv_event_t *e)
{
    (void)e;
    zvp_abz_set_point(zvp_runtime_get(), true);
}

static void on_abz_go_clicked(lv_event_t *e)
{
    (void)e;
    zvp_abz_trigger_pull(zvp_runtime_get(), 0u);
}

static void on_abz_mode_clicked(lv_event_t *e)
{
    (void)e;
    zvp_abz_cycle_mode(zvp_runtime_get());
}

static void on_abz_spd_clicked(lv_event_t *e)
{
    (void)e;
    zvp_abz_cycle_speed(zvp_runtime_get());
}

static void on_abz_close_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    if (rt->abz_running) {
        zvp_abz_stop(rt, 0u);
    }
    rt->abz_hud_visible = false;
    zvp_logf("[abz] hud close clicked");
    zvp_ui_refresh(&rt->ui);
    zvp_ui_sync_overlay(&rt->ui);
}

static lv_obj_t *make_hud_btn(lv_obj_t *parent, int32_t x, int32_t y,
                              int32_t w, int32_t h, zvp_ui_tone_t tone,
                              lv_event_cb_t cb,
                              lv_obj_t **out_title, lv_obj_t **out_main)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_size(btn, w, h);
    zvp_ui_style_m1_mini_btn(btn, tone);
    lv_obj_set_style_radius(btn, 6, 0);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *tl = zvp_ui_make_label(btn, "", &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_set_pos(tl, 6, 10);
    lv_obj_set_width(tl, w - 12);
    lv_obj_set_style_text_align(tl, LV_TEXT_ALIGN_CENTER, 0);
    if (out_title) *out_title = tl;

    lv_obj_t *ml = zvp_ui_make_label(btn, "", &zvp_font_zh24, ZVP_COLOR_WHITE);
    lv_obj_set_pos(ml, 6, 40);
    lv_obj_set_width(ml, w - 12);
    lv_obj_set_style_text_align(ml, LV_TEXT_ALIGN_CENTER, 0);
    if (out_main) *out_main = ml;
    return btn;
}

void zvp_ui_overlay_abz_build(zvp_ui_t *ui, lv_obj_t *scr)
{
    (void)ui;
    if (s_abz.built || !scr) return;

    s_abz.win = lv_obj_create(scr);
    lv_obj_set_pos(s_abz.win, ZVP_ABZ_HUD_X, ZVP_ABZ_HUD_Y);
    lv_obj_set_size(s_abz.win, ZVP_ABZ_HUD_W, ZVP_ABZ_HUD_H);
    lv_obj_clear_flag(s_abz.win, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(s_abz.win, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(s_abz.win, 170, 0);
    lv_obj_set_style_border_width(s_abz.win, 1, 0);
    lv_obj_set_style_border_color(s_abz.win, ZVP_COLOR_WHITE, 0);
    lv_obj_set_style_border_opa(s_abz.win, ZVP_UI_OPA_B1_DIVIDER, 0);
    lv_obj_set_style_radius(s_abz.win, 8, 0);
    lv_obj_set_style_shadow_width(s_abz.win, 0, 0);
    lv_obj_set_style_pad_all(s_abz.win, 0, 0);

    s_abz.lbl_live = zvp_ui_make_label(s_abz.win, "Zoom: --", &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_set_pos(s_abz.lbl_live, 14, 14);
    lv_obj_set_width(s_abz.lbl_live, 206);
    lv_label_set_long_mode(s_abz.lbl_live, LV_LABEL_LONG_CLIP);

    s_abz.btn_mode = lv_button_create(s_abz.win);
    lv_obj_set_pos(s_abz.btn_mode, 224, 8);
    lv_obj_set_size(s_abz.btn_mode, 146, 36);
    zvp_ui_style_m1_mini_btn(s_abz.btn_mode, ZVP_UI_TONE_AMBER);
    lv_obj_add_event_cb(s_abz.btn_mode, on_abz_mode_clicked, LV_EVENT_CLICKED, NULL);
    s_abz.lbl_mode = zvp_ui_make_label(s_abz.btn_mode, "ClearImage", &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_center(s_abz.lbl_mode);

    s_abz.btn_spd = lv_button_create(s_abz.win);
    lv_obj_set_pos(s_abz.btn_spd, 378, 8);
    lv_obj_set_size(s_abz.btn_spd, 136, 36);
    zvp_ui_style_m1_mini_btn(s_abz.btn_spd, ZVP_UI_TONE_NEUTRAL);
    lv_obj_add_event_cb(s_abz.btn_spd, on_abz_spd_clicked, LV_EVENT_CLICKED, NULL);
    s_abz.lbl_spd = zvp_ui_make_label(s_abz.btn_spd, "Speed: Slower", &zvp_font_zh18, ZVP_COLOR_FOCUS_AMBER);
    lv_obj_center(s_abz.lbl_spd);

    s_abz.btn_close = lv_button_create(s_abz.win);
    lv_obj_set_pos(s_abz.btn_close, 522, 8);
    lv_obj_set_size(s_abz.btn_close, 74, 36);
    zvp_ui_style_m1_mini_btn(s_abz.btn_close, ZVP_UI_TONE_NEUTRAL);
    lv_obj_add_event_cb(s_abz.btn_close, on_abz_close_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lc = zvp_ui_make_label(s_abz.btn_close,
                                     ZVP_TR("收起", "Hide", "An", "隠す", "ซ่อน", "Tutup", "收起"),
                                     &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_center(lc);

    s_abz.btn_a = make_hud_btn(s_abz.win, 12, 54, 186, 92, ZVP_UI_TONE_NEUTRAL,
                               on_abz_set_a_clicked, &s_abz.lbl_a_title, &s_abz.lbl_a_val);
    s_abz.btn_b = make_hud_btn(s_abz.win, 211, 54, 186, 92, ZVP_UI_TONE_NEUTRAL,
                               on_abz_set_b_clicked, &s_abz.lbl_b_title, &s_abz.lbl_b_val);
    s_abz.btn_go = make_hud_btn(s_abz.win, 410, 54, 186, 92, ZVP_UI_TONE_AMBER,
                                on_abz_go_clicked, &s_abz.lbl_go_title, &s_abz.lbl_go_val);

    lv_obj_add_flag(s_abz.win, LV_OBJ_FLAG_HIDDEN);
    s_abz.built = true;
}

void zvp_ui_overlay_abz_refresh(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    (void)ui;
    if (!s_abz.built || !rt) return;

    const zvp_label_lang_t lang = (zvp_label_lang_t)ZVP_TR(1, 0, 2, 3, 4, 5, 6);
    char cur_buf[16], a_buf[16], b_buf[16], line[64], mode_buf[40], spd_buf[40];
    zvp_ui_abz_fmt_mag(rt->abz_live_mag, rt->abz_live_mag_valid, cur_buf, sizeof(cur_buf));
    zvp_ui_abz_fmt_mag(rt->abz_a_mag, rt->abz_a_valid, a_buf, sizeof(a_buf));
    zvp_ui_abz_fmt_mag(rt->abz_b_mag, rt->abz_b_valid, b_buf, sizeof(b_buf));

    lv_color_t live_col = ZVP_COLOR_WHITE;
    if (rt->abz_state == 7u) {
        snprintf(line, sizeof(line), "%s",
                 ZVP_TR("请先设 A 和 B", "Set A & B first", "Dat A & B truoc",
                        "A/B を先に登録", "ตั้ง A & B ก่อน", "Atur A & B dulu", "請先設 A 和 B"));
        live_col = ZVP_COLOR_DANGER_RED;
    } else if (rt->abz_state == 4u) {
        snprintf(line, sizeof(line), "%s",
                 ZVP_TR("无法变焦", "Zoom unavailable", "Khong dung zoom duoc",
                        "ズーム不可", "ซูมไม่พร้อมใช้งาน", "Zoom tidak tersedia", "無法變焦"));
        live_col = ZVP_COLOR_DANGER_RED;
    } else if (rt->abz_state == 3u) {
        snprintf(line, sizeof(line), "%s",
                 ZVP_TR("无光学变焦(定焦)", "Optical N/A (Prime)", "Prime: dung CIZ/Dgt",
                        "光学ズーム不可(単焦点)", "เลนส์ไม่มีซูม(ใช้ CIZ)", "Tanpa Optical (Prime)", "無光學變焦(定焦)"));
        live_col = ZVP_COLOR_DANGER_RED;
    } else if (rt->abz_running) {
        const char *t_str = (rt->abz_target == 1u) ? "A" : "B";
        const char *t_val = (rt->abz_target == 1u) ? a_buf : b_buf;
        snprintf(line, sizeof(line), "-> %s %s (%s)", t_str, t_val, cur_buf);
        live_col = ZVP_COLOR_EDIT_GREEN;
    } else if (rt->abz_state == 2u) {
        const char *t_str = (rt->abz_last_target == 1u) ? "A" : "B";
        snprintf(line, sizeof(line), "%s %s (%s)",
                 ZVP_TR("到位", "At", "Den", "到達", "ถึง", "Tiba", "到位"),
                 t_str, cur_buf);
        live_col = ZVP_COLOR_EDIT_GREEN;
    } else if (rt->abz_state == 5u) {
        snprintf(line, sizeof(line), "%s (%s)",
                 ZVP_TR("已达变焦极限", "Zoom limit hit", "Cham gioi han",
                        "ズーム端到達", "สุดระยะซูม", "Batas zoom", "已達變焦極限"),
                 cur_buf);
        live_col = ZVP_COLOR_DANGER_RED;
    } else if (rt->abz_state == 6u) {
        snprintf(line, sizeof(line), "Zoom err %d", rt->abz_err);
        live_col = ZVP_COLOR_DANGER_RED;
    } else if (rt->abz_a_valid && rt->abz_b_valid && !rt->abz_live_mag_valid) {
        snprintf(line, sizeof(line), "%s  [%s <-> %s]",
                 ZVP_TR("就绪", "Ready", "San sang", "待機", "พร้อม", "Siap", "就緒"),
                 a_buf, b_buf);
        live_col = ZVP_COLOR_FOCUS_AMBER;
    } else {
        snprintf(line, sizeof(line), "%s %s",
                 ZVP_TR("倍率:", "Zoom:", "Zoom:", "倍率:", "ซูม:", "Zoom:", "倍率:"),
                 cur_buf);
        live_col = rt->abz_live_mag_valid ? ZVP_COLOR_WHITE : ZVP_COLOR_TEXT_SUB;
    }
    zvp_ui_set_label_if_changed(s_abz.lbl_live, line);
    lv_obj_set_style_text_color(s_abz.lbl_live, live_col, 0);

    snprintf(mode_buf, sizeof(mode_buf), "%s",
             zvp_abz_mode_label(rt->abz_mode, (uint8_t)lang));
    zvp_ui_set_label_if_changed(s_abz.lbl_mode, mode_buf);

    snprintf(spd_buf, sizeof(spd_buf), "%s %s",
             ZVP_TR("速度:", "Speed:", "Toc:", "速度:", "ความเร็ว:", "Kec:", "速度:"),
             zvp_zoom_focus_speed_label(rt->abz_speed, lang));
    zvp_ui_set_label_if_changed(s_abz.lbl_spd, spd_buf);

    zvp_ui_set_mini_btn_tone(s_abz.btn_a,
                             rt->abz_a_valid ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL);
    zvp_ui_set_label_if_changed(s_abz.lbl_a_title,
                                ZVP_TR("1. 保存起点 A", "1. Save Point A", "1. Luu diem A",
                                       "1. 点 A 登録", "1. บันทึกจุด A", "1. Simpan Titik A", "1. 儲存起點 A"));
    zvp_ui_set_label_if_changed(s_abz.lbl_a_val, a_buf);
    lv_obj_set_style_text_color(s_abz.lbl_a_val,
                                rt->abz_a_valid ? ZVP_COLOR_EDIT_GREEN : ZVP_COLOR_TEXT_SUB, 0);

    zvp_ui_set_mini_btn_tone(s_abz.btn_b,
                             rt->abz_b_valid ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL);
    zvp_ui_set_label_if_changed(s_abz.lbl_b_title,
                                ZVP_TR("2. 保存终点 B", "2. Save Point B", "2. Luu diem B",
                                       "2. 点 B 登録", "2. บันทึกจุด B", "2. Simpan Titik B", "2. 儲存終點 B"));
    zvp_ui_set_label_if_changed(s_abz.lbl_b_val, b_buf);
    lv_obj_set_style_text_color(s_abz.lbl_b_val,
                                rt->abz_b_valid ? ZVP_COLOR_EDIT_GREEN : ZVP_COLOR_TEXT_SUB, 0);

    bool ab_ready = rt->abz_a_valid && rt->abz_b_valid;
    if (rt->abz_running) {
        zvp_ui_set_mini_btn_tone(s_abz.btn_go, ZVP_UI_TONE_RED);
        zvp_ui_set_label_if_changed(s_abz.lbl_go_title,
                                    (rt->abz_target == 1u)
                                        ? ZVP_TR("正在变焦 -> A", "Zooming -> A", "Dang zoom -> A",
                                                 "A へズーム中", "กำลังซูม -> A", "Zooming -> A", "正在變焦 -> A")
                                        : ZVP_TR("正在变焦 -> B", "Zooming -> B", "Dang zoom -> B",
                                                 "B へズーム中", "กำลังซูม -> B", "Zooming -> B", "正在變焦 -> B"));
        zvp_ui_set_label_if_changed(s_abz.lbl_go_val,
                                    ZVP_TR("停止", "STOP", "DUNG", "停止", "หยุด", "STOP", "停止"));
        lv_obj_set_style_text_color(s_abz.lbl_go_val, ZVP_COLOR_DANGER_RED, 0);
    } else if (ab_ready) {
        bool next_a = (rt->abz_last_target == 2u);
        zvp_ui_set_mini_btn_tone(s_abz.btn_go, ZVP_UI_TONE_AMBER);
        zvp_ui_set_label_if_changed(s_abz.lbl_go_title,
                                    ZVP_TR("3. A <-> B 变焦", "3. Go A <-> B", "3. Chay A <-> B",
                                           "3. A <-> B ズーム", "3. ซูม A <-> B", "3. Jalan A <-> B", "3. A <-> B 變焦"));
        zvp_ui_set_label_if_changed(s_abz.lbl_go_val,
                                    next_a
                                        ? ZVP_TR("推拉 -> A", "Zoom -> A", "Zoom -> A",
                                                 "A へズーム", "ซูม -> A", "Zoom -> A", "推拉 -> A")
                                        : ZVP_TR("推拉 -> B", "Zoom -> B", "Zoom -> B",
                                                 "B へズーム", "ซูม -> B", "Zoom -> B", "推拉 -> B"));
        lv_obj_set_style_text_color(s_abz.lbl_go_val, ZVP_COLOR_FOCUS_AMBER, 0);
    } else {
        zvp_ui_set_mini_btn_tone(s_abz.btn_go, ZVP_UI_TONE_NEUTRAL);
        zvp_ui_set_label_if_changed(s_abz.lbl_go_title,
                                    ZVP_TR("3. A <-> B 变焦", "3. Go A <-> B", "3. Chay A <-> B",
                                           "3. A <-> B ズーム", "3. ซูม A <-> B", "3. Jalan A <-> B", "3. A <-> B 變焦"));
        zvp_ui_set_label_if_changed(s_abz.lbl_go_val,
                                    ZVP_TR("需设 A/B", "Set A & B", "Dat A & B",
                                           "A/B 未設定", "ตั้ง A & B", "Atur A & B", "需設 A/B"));
        lv_obj_set_style_text_color(s_abz.lbl_go_val, ZVP_COLOR_TEXT_SUB, 0);
    }
}

void zvp_ui_overlay_abz_sync(zvp_ui_t *ui, bool show_abz)
{
    (void)ui;
    if (!s_abz.built || !s_abz.win) return;
    zvp_ui_set_hidden_if_changed(s_abz.win, !show_abz);
}

#endif /* ZVP_FEAT_ZOOM_LEVER */
