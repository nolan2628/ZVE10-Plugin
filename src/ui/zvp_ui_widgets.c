#include "zvp_ui_internal.h"

/* ============================================================================
 * 基础聚焦环与 B1 / M1 统一样式辅助
 * ========================================================================== */

void zvp_ui_apply_focus_ring(lv_obj_t *obj)
{
    if (!obj) {
        return;
    }
    /* 3px 琥珀焦框 + 1px 纯黑外描边（0 阴影，强光与暗景均可辨识） */
    lv_obj_set_style_border_width(obj, 3, LV_STATE_FOCUSED);
    lv_obj_set_style_border_color(obj, ZVP_COLOR_FOCUS_AMBER, LV_STATE_FOCUSED);
    lv_obj_set_style_border_opa(obj, LV_OPA_COVER, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_width(obj, 1, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_pad(obj, 0, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_color(obj, ZVP_COLOR_BG_BLACK, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_opa(obj, LV_OPA_COVER, LV_STATE_FOCUSED);
    lv_obj_set_style_shadow_width(obj, 0, 0);
    lv_obj_set_style_shadow_width(obj, 0, LV_STATE_FOCUSED);
}

void zvp_ui_style_frameless_item(lv_obj_t *obj)
{
    lv_obj_set_style_bg_color(obj, ZVP_COLOR_WHITE, 0);
    lv_obj_set_style_bg_opa(obj, 0, 0);
    lv_obj_set_style_bg_color(obj, ZVP_COLOR_WHITE, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(obj, ZVP_UI_OPA_B1_ACT_TINT, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_outline_width(obj, 0, 0);
    lv_obj_set_style_radius(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_shadow_width(obj, 0, 0);
    zvp_ui_apply_focus_ring(obj);
}

void zvp_ui_style_mono_btn(lv_obj_t *obj)
{
    lv_obj_set_style_bg_color(obj, ZVP_COLOR_M1_BTN_BG, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(obj, ZVP_COLOR_M1_BORDER, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_border_color(obj, ZVP_COLOR_M1_BTN_BD, 0);
    lv_obj_set_style_border_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, 4, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_shadow_width(obj, 0, 0);
    zvp_ui_apply_focus_ring(obj);
}

void zvp_ui_style_mono_panel(lv_obj_t *obj, lv_opa_t bg_opa)
{
    lv_obj_set_style_bg_color(obj, ZVP_COLOR_M1_CANVAS, 0);
    lv_obj_set_style_bg_opa(obj, bg_opa, 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_border_color(obj, ZVP_COLOR_M1_BORDER, 0);
    lv_obj_set_style_border_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, 6, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_shadow_width(obj, 0, 0);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

void zvp_ui_style_m1_card(lv_obj_t *card, bool active)
{
    lv_obj_set_style_bg_color(card, active ? ZVP_COLOR_M1_CARD_ACT : ZVP_COLOR_M1_CARD, 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(card, ZVP_COLOR_M1_BTN_BG, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_border_color(card, active ? ZVP_COLOR_FOCUS_AMBER : ZVP_COLOR_M1_BORDER, 0);
    lv_obj_set_style_border_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(card, 6, 0);
    lv_obj_set_style_pad_all(card, 0, 0);
    lv_obj_set_style_shadow_width(card, 0, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    zvp_ui_apply_focus_ring(card);
}

void zvp_ui_set_m1_card_active(lv_obj_t *card, bool active)
{
    if (!card) {
        return;
    }
    zvp_ui_set_bg_color_if_changed(card, active ? ZVP_COLOR_M1_CARD_ACT : ZVP_COLOR_M1_CARD);
    zvp_ui_set_border_color_if_changed(card, active ? ZVP_COLOR_FOCUS_AMBER : ZVP_COLOR_M1_BORDER);
}

void zvp_ui_style_m1_row(lv_obj_t *row)
{
    lv_obj_set_style_bg_color(row, ZVP_COLOR_M1_CARD, 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(row, ZVP_COLOR_M1_BTN_BG, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(row, 1, 0);
    lv_obj_set_style_border_color(row, ZVP_COLOR_M1_BORDER, 0);
    lv_obj_set_style_border_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(row, 6, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_shadow_width(row, 0, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    zvp_ui_apply_focus_ring(row);

    /* LV_STATE_USER_1 用于实体按键双向行内编辑态（翠绿高亮框） */
    lv_obj_set_style_border_width(row, 3, LV_STATE_FOCUSED | LV_STATE_USER_1);
    lv_obj_set_style_border_color(row, ZVP_COLOR_EDIT_GREEN, LV_STATE_FOCUSED | LV_STATE_USER_1);
    lv_obj_set_style_border_opa(row, LV_OPA_COVER, LV_STATE_FOCUSED | LV_STATE_USER_1);
}

void zvp_ui_set_row_editing(lv_obj_t *row, bool editing)
{
    zvp_ui_set_state_if_changed(row, LV_STATE_USER_1, editing);
}

static void resolve_tone_colors(zvp_ui_tone_t tone,
                                lv_color_t *out_bg, lv_color_t *out_bd, lv_color_t *out_fg)
{
    switch (tone) {
        case ZVP_UI_TONE_AMBER:
            *out_bg = ZVP_COLOR_TONE_AMBER_BG;
            *out_bd = ZVP_COLOR_FOCUS_AMBER;
            *out_fg = ZVP_COLOR_FOCUS_AMBER;
            break;
        case ZVP_UI_TONE_GREEN:
            *out_bg = ZVP_COLOR_TONE_GREEN_BG;
            *out_bd = ZVP_COLOR_EDIT_GREEN;
            *out_fg = ZVP_COLOR_EDIT_GREEN;
            break;
        case ZVP_UI_TONE_RED:
            *out_bg = ZVP_COLOR_TONE_RED_BG;
            *out_bd = ZVP_COLOR_DANGER_RED;
            *out_fg = ZVP_COLOR_DANGER_RED;
            break;
        case ZVP_UI_TONE_NEUTRAL:
        default:
            *out_bg = ZVP_COLOR_M1_BTN_BG;
            *out_bd = ZVP_COLOR_M1_BTN_BD;
            *out_fg = ZVP_COLOR_TEXT_SUB;
            break;
    }
}

void zvp_ui_style_m1_mini_btn(lv_obj_t *btn, zvp_ui_tone_t tone)
{
    lv_color_t bg, bd, fg;
    resolve_tone_colors(tone, &bg, &bd, &fg);
    (void)fg;
    lv_obj_set_style_bg_color(btn, bg, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(btn, ZVP_COLOR_M1_BORDER, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, bd, 0);
    lv_obj_set_style_border_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btn, 4, 0);
    lv_obj_set_style_pad_all(btn, 0, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
    zvp_ui_apply_focus_ring(btn);
}

void zvp_ui_set_mini_btn_tone(lv_obj_t *btn, zvp_ui_tone_t tone)
{
    if (!btn) {
        return;
    }
    lv_color_t bg, bd, fg;
    resolve_tone_colors(tone, &bg, &bd, &fg);
    zvp_ui_set_bg_color_if_changed(btn, bg);
    zvp_ui_set_border_color_if_changed(btn, bd);
    lv_obj_t *lbl = lv_obj_get_child(btn, 0);
    if (lbl && lv_obj_check_type(lbl, &lv_label_class)) {
        zvp_ui_set_text_color_if_changed(lbl, (tone == ZVP_UI_TONE_NEUTRAL) ? ZVP_COLOR_WHITE : fg);
    }
}

void zvp_ui_style_scrollbar_3px(lv_obj_t *list)
{
    if (!list) {
        return;
    }
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_width(list, 3, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(list, ZVP_COLOR_WHITE, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(list, 170, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(list, 0, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_right(list, 0, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_top(list, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_bottom(list, 4, LV_PART_SCROLLBAR);
}

lv_obj_t *zvp_ui_make_label(lv_obj_t *parent, const char *txt,
                            const lv_font_t *font, lv_color_t col)
{
    lv_obj_t *lbl = lv_label_create(parent);
    lv_label_set_text(lbl, txt ? txt : "");
    lv_obj_set_style_text_font(lbl, font, 0);
    lv_obj_set_style_text_color(lbl, col, 0);
    return lbl;
}

lv_obj_t *zvp_ui_make_panel(lv_obj_t *parent, int32_t x, int32_t y,
                            int32_t w, int32_t h, lv_opa_t bg_opa)
{
    lv_obj_t *p = lv_obj_create(parent);
    lv_obj_set_pos(p, x, y);
    lv_obj_set_size(p, w, h);
    zvp_ui_style_mono_panel(p, bg_opa);
    return p;
}

lv_obj_t *zvp_ui_make_divider(lv_obj_t *parent, int32_t x, int32_t y,
                              int32_t w, int32_t h, lv_opa_t opa)
{
    lv_obj_t *d = lv_obj_create(parent);
    lv_obj_set_pos(d, x, y);
    lv_obj_set_size(d, w, h);
    lv_obj_set_style_bg_color(d, ZVP_COLOR_WHITE, 0);
    lv_obj_set_style_bg_opa(d, opa, 0);
    lv_obj_set_style_border_width(d, 0, 0);
    lv_obj_set_style_radius(d, 0, 0);
    lv_obj_set_style_pad_all(d, 0, 0);
    lv_obj_clear_flag(d, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return d;
}

lv_obj_t *zvp_ui_make_m1_badge(lv_obj_t *parent, lv_obj_t **out_lbl)
{
    lv_obj_t *badge = lv_obj_create(parent);
    lv_obj_set_height(badge, 22);
    lv_obj_set_width(badge, LV_SIZE_CONTENT);
    lv_obj_set_style_min_width(badge, 46, 0);
    lv_obj_set_style_radius(badge, 4, 0);
    lv_obj_set_style_border_width(badge, 1, 0);
    lv_obj_set_style_pad_hor(badge, 6, 0);
    lv_obj_set_style_pad_ver(badge, 0, 0);
    lv_obj_set_style_shadow_width(badge, 0, 0);
    lv_obj_clear_flag(badge, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *lbl = zvp_ui_make_label(badge, "", &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_center(lbl);
    zvp_ui_set_m1_badge(badge, lbl, "", ZVP_UI_TONE_NEUTRAL);
    if (out_lbl) {
        *out_lbl = lbl;
    }
    return badge;
}

void zvp_ui_set_m1_badge(lv_obj_t *badge, lv_obj_t *lbl,
                         const char *txt, zvp_ui_tone_t tone)
{
    if (!badge || !lbl) {
        return;
    }
    lv_color_t bg, bd, fg;
    resolve_tone_colors(tone, &bg, &bd, &fg);
    zvp_ui_set_bg_color_if_changed(badge, bg);
    zvp_ui_set_bg_opa_if_changed(badge, LV_OPA_COVER);
    zvp_ui_set_border_color_if_changed(badge, bd);
    zvp_ui_set_text_color_if_changed(lbl, fg);
    zvp_ui_set_label_if_changed(lbl, txt);
}

lv_obj_t *zvp_ui_make_m1_subhead(lv_obj_t *parent, const char *title,
                                 lv_event_cb_t on_back, void *ud,
                                 lv_obj_t **out_back_btn,
                                 lv_obj_t **out_right_lbl)
{
    lv_obj_t *hdr = lv_obj_create(parent);
    lv_obj_set_pos(hdr, 0, 0);
    lv_obj_set_size(hdr, 640, 56);
    lv_obj_set_style_bg_color(hdr, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(hdr, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(hdr, 0, 0);
    lv_obj_set_style_radius(hdr, 0, 0);
    lv_obj_set_style_pad_all(hdr, 0, 0);
    lv_obj_clear_flag(hdr, LV_OBJ_FLAG_SCROLLABLE);

    /* 底边 1px #333333 分割线 */
    lv_obj_t *sep = lv_obj_create(hdr);
    lv_obj_set_pos(sep, 0, 55);
    lv_obj_set_size(sep, 640, 1);
    lv_obj_set_style_bg_color(sep, ZVP_COLOR_M1_DIVIDER, 0);
    lv_obj_set_style_bg_opa(sep, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(sep, 0, 0);
    lv_obj_clear_flag(sep, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *btn_back = lv_button_create(hdr);
    lv_obj_set_pos(btn_back, 16, 8);
    lv_obj_set_size(btn_back, 128, 44);
    zvp_ui_style_m1_mini_btn(btn_back, ZVP_UI_TONE_NEUTRAL);
    if (on_back) {
        lv_obj_add_event_cb(btn_back, on_back, LV_EVENT_CLICKED, ud);
    }
    lv_obj_t *lbl_back = zvp_ui_make_label(btn_back, ZVP_TR("< 返回", "< Back", "< Lùi", "< 戻る", "< กลับ", "< Kembali", "< 返回"),
                                           &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_center(lbl_back);

    lv_obj_t *lbl_title = zvp_ui_make_label(hdr, title, &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_set_pos(lbl_title, 154, 16);
    lv_obj_set_width(lbl_title, 230);
    lv_label_set_long_mode(lbl_title, LV_LABEL_LONG_CLIP);

    lv_obj_t *lbl_right = zvp_ui_make_label(hdr, "", &zvp_font_zh18, ZVP_COLOR_FOCUS_AMBER);
    lv_obj_set_pos(lbl_right, 390, 17);
    lv_obj_set_width(lbl_right, 234);
    lv_obj_set_style_text_align(lbl_right, LV_TEXT_ALIGN_RIGHT, 0);
    lv_label_set_long_mode(lbl_right, LV_LABEL_LONG_CLIP);

    if (out_back_btn) {
        *out_back_btn = btn_back;
    }
    if (out_right_lbl) {
        *out_right_lbl = lbl_right;
    }
    return hdr;
}

void zvp_ui_make_m1_pm_row(lv_obj_t *parent, const char *title,
                           lv_event_cb_t on_minus, lv_event_cb_t on_plus,
                           void *ud, zvp_ui_pm_row_t *out_row)
{
    memset(out_row, 0, sizeof(*out_row));
    lv_obj_t *row = lv_button_create(parent);
    lv_obj_set_size(row, 598, 50);
    zvp_ui_style_m1_row(row);

    lv_obj_t *lt = zvp_ui_make_label(row, title, &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_set_pos(lt, 14, 13);
    lv_obj_set_width(lt, 254);
    lv_label_set_long_mode(lt, LV_LABEL_LONG_CLIP);

    lv_obj_t *lv = zvp_ui_make_label(row, "", &zvp_font_zh18, ZVP_COLOR_FOCUS_AMBER);
    lv_obj_set_pos(lv, 274, 14);
    lv_obj_set_width(lv, 168);
    lv_obj_set_style_text_align(lv, LV_TEXT_ALIGN_RIGHT, 0);
    lv_label_set_long_mode(lv, LV_LABEL_LONG_CLIP);

    /* 加减触控热点直接置于行内右侧，支持单击及长按连发 */
    lv_obj_t *bm = lv_button_create(row);
    lv_obj_set_pos(bm, 452, 4);
    lv_obj_set_size(bm, 66, 40);
    zvp_ui_style_m1_mini_btn(bm, ZVP_UI_TONE_NEUTRAL);
    if (on_minus) {
        lv_obj_add_event_cb(bm, on_minus, LV_EVENT_CLICKED, ud);
        lv_obj_add_event_cb(bm, on_minus, LV_EVENT_LONG_PRESSED_REPEAT, ud);
    }
    lv_obj_t *lm = zvp_ui_make_label(bm, "-", &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_center(lm);

    lv_obj_t *bp = lv_button_create(row);
    lv_obj_set_pos(bp, 526, 4);
    lv_obj_set_size(bp, 66, 40);
    zvp_ui_style_m1_mini_btn(bp, ZVP_UI_TONE_NEUTRAL);
    if (on_plus) {
        lv_obj_add_event_cb(bp, on_plus, LV_EVENT_CLICKED, ud);
        lv_obj_add_event_cb(bp, on_plus, LV_EVENT_LONG_PRESSED_REPEAT, ud);
    }
    lv_obj_t *lp = zvp_ui_make_label(bp, "+", &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_center(lp);

    out_row->row = row;
    out_row->lbl_title = lt;
    out_row->lbl_val = lv;
    out_row->btn_minus = bm;
    out_row->btn_plus = bp;
}

void zvp_ui_set_label_if_changed(lv_obj_t *lbl, const char *txt)
{
    if (!lbl || !txt) {
        return;
    }
    const char *cur = lv_label_get_text(lbl);
    if (cur && strcmp(cur, txt) == 0) {
        return;
    }
    lv_label_set_text(lbl, txt);
}

void zvp_ui_set_hidden_if_changed(lv_obj_t *obj, bool hidden)
{
    if (!obj) {
        return;
    }
    if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN) == hidden) {
        return;
    }
    if (hidden) {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

void zvp_ui_set_state_if_changed(lv_obj_t *obj, lv_state_t state, bool on)
{
    if (!obj) {
        return;
    }
    if (lv_obj_has_state(obj, state) == on) {
        return;
    }
    if (on) {
        lv_obj_add_state(obj, state);
    } else {
        lv_obj_clear_state(obj, state);
    }
}

void zvp_ui_set_text_color_if_changed(lv_obj_t *obj, lv_color_t col)
{
    if (!obj) {
        return;
    }
    if (lv_color_eq(lv_obj_get_style_text_color(obj, 0), col)) {
        return;
    }
    lv_obj_set_style_text_color(obj, col, 0);
}

void zvp_ui_set_bg_color_if_changed(lv_obj_t *obj, lv_color_t col)
{
    if (!obj) {
        return;
    }
    if (lv_color_eq(lv_obj_get_style_bg_color(obj, 0), col)) {
        return;
    }
    lv_obj_set_style_bg_color(obj, col, 0);
}

void zvp_ui_set_bg_opa_if_changed(lv_obj_t *obj, lv_opa_t opa)
{
    if (!obj) {
        return;
    }
    if (lv_obj_get_style_bg_opa(obj, 0) == opa) {
        return;
    }
    lv_obj_set_style_bg_opa(obj, opa, 0);
}

void zvp_ui_set_border_color_if_changed(lv_obj_t *obj, lv_color_t col)
{
    if (!obj) {
        return;
    }
    if (lv_color_eq(lv_obj_get_style_border_color(obj, 0), col)) {
        return;
    }
    lv_obj_set_style_border_color(obj, col, 0);
}

void zvp_ui_set_pos_if_changed(lv_obj_t *obj, int32_t x, int32_t y)
{
    if (!obj) {
        return;
    }
    if (lv_obj_get_style_x(obj, 0) == x && lv_obj_get_style_y(obj, 0) == y) {
        return;
    }
    lv_obj_set_pos(obj, x, y);
}

void zvp_ui_set_size_if_changed(lv_obj_t *obj, int32_t w, int32_t h)
{
    if (!obj) {
        return;
    }
    if (lv_obj_get_style_width(obj, 0) == w && lv_obj_get_style_height(obj, 0) == h) {
        return;
    }
    lv_obj_set_size(obj, w, h);
}

void zvp_ui_set_badge_checked(lv_obj_t *btn, lv_obj_t *lbl,
                              bool checked, const char *opt_txt)
{
    if (lbl && opt_txt) {
        zvp_ui_set_label_if_changed(lbl, opt_txt);
    }
    if (!btn) {
        return;
    }
    zvp_ui_set_mini_btn_tone(btn, checked ? ZVP_UI_TONE_AMBER : ZVP_UI_TONE_NEUTRAL);
}

void zvp_ui_set_focus_obj(zvp_ui_t *ui, lv_obj_t *target)
{
    if (!ui || !ui->built) {
        return;
    }
    if (ui->focused_obj == target &&
        (!target || lv_obj_has_state(target, LV_STATE_FOCUSED))) {
        return;
    }
    if (ui->focused_obj && ui->focused_obj != target) {
        zvp_ui_set_state_if_changed(ui->focused_obj, LV_STATE_FOCUSED, false);
    }
    ui->focused_obj = target;
    if (!target) {
        return;
    }
    zvp_ui_set_state_if_changed(target, LV_STATE_FOCUSED, true);
    if (ui->input_group && lv_obj_get_group(target) == ui->input_group) {
        lv_group_focus_obj(target);
    }

    /* 仅当目标位于内嵌滚动容器（非顶栏/壳体根屏）时滚动入视口 */
    lv_obj_t *p = lv_obj_get_parent(target);
    while (p && p != ui->scr && p != ui->m1_shell && p != ui->m1_body && p != ui->m1_topbar) {
        if (lv_obj_has_flag(p, LV_OBJ_FLAG_SCROLLABLE)) {
            lv_obj_scroll_to_view_recursive(target, LV_ANIM_OFF);
            break;
        }
        p = lv_obj_get_parent(p);
    }
}

void zvp_ui_format_safety_frac(uint32_t numer, uint32_t denom, char *buf, size_t cap)
{
    if (!buf || cap == 0u) {
        return;
    }
    if (denom <= 1u) {
        snprintf(buf, cap, "%u\"", (unsigned)numer);
    } else {
        snprintf(buf, cap, "%u/%u", (unsigned)numer, (unsigned)denom);
    }
}

/* ============================================================================
 * 物理滚轮横向刻度尺实现（与抽屉端手势语义严格统一）
 * ========================================================================== */

static void on_ruler_touch(lv_event_t *e)
{
    zvp_ui_ruler_t *r = (zvp_ui_ruler_t *)lv_event_get_user_data(e);
    if (!r || !r->track) {
        return;
    }
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_indev_get_act();
    lv_point_t pt = {r->center_x, 0};
    if (indev) {
        lv_indev_get_point(indev, &pt);
    }

    if (code == LV_EVENT_PRESSED) {
        r->dragging = false;
        r->peeking = false;
        r->start_x = pt.x;
        r->last_x = pt.x;
        r->accum_px = 0;
        return;
    }

    if (code == LV_EVENT_PRESSING) {
        int32_t total_dx = pt.x - r->start_x;
        if (!r->dragging && abs(total_dx) >= ZVP_UI_RULER_PEEK_DX) {
            r->dragging = true;
            r->peeking = true;
            if (r->on_peek) {
                r->on_peek(true, r->user_data);
            }
        }
        if (r->dragging) {
            int32_t delta = pt.x - r->last_x;
            r->last_x = pt.x;
            r->accum_px += delta;
            /* 物理滚轮模式：左滑 (dx < 0) 数值增大，右滑 (dx > 0) 数值减小；合并单帧步进 */
            int32_t steps = 0;
            while (r->accum_px <= -r->step_px) {
                r->accum_px += r->step_px;
                steps++;
            }
            while (r->accum_px >= r->step_px) {
                r->accum_px -= r->step_px;
                steps--;
            }
            if (steps != 0 && r->on_step) {
                r->on_step(steps, r->user_data);
            }
        }
        return;
    }

    if (code == LV_EVENT_RELEASED) {
        bool was_drag = r->dragging;
        bool was_peek = r->peeking;
        r->dragging = false;
        r->peeking = false;
        if (was_peek && r->on_peek) {
            r->on_peek(false, r->user_data);
        }
        if (!was_drag && indev) {
            lv_area_t area;
            lv_obj_get_coords(r->track, &area);
            int32_t local_x = pt.x - area.x1;
            int32_t step = (local_x < r->center_x) ? -1 : 1;
            if (r->on_step) {
                r->on_step(step, r->user_data);
            }
        }
        return;
    }

    if (code == LV_EVENT_PRESS_LOST) {
        bool was_peek = r->peeking;
        r->dragging = false;
        r->peeking = false;
        if (was_peek && r->on_peek) {
            r->on_peek(false, r->user_data);
        }
    }
}

void zvp_ui_ruler_init(zvp_ui_ruler_t *r, lv_obj_t *parent,
                       int32_t x, int32_t y, int32_t w, int32_t h,
                       int32_t step_px,
                       zvp_ui_ruler_step_cb_t on_step,
                       zvp_ui_ruler_peek_cb_t on_peek,
                       void *user_data)
{
    memset(r, 0, sizeof(*r));
    r->track_w = w;
    r->center_x = w / 2;
    r->step_px = (step_px > 0) ? step_px : 20;
    r->tick_count = ZVP_UI_RULER_MAX_TICKS;
    r->on_step = on_step;
    r->on_peek = on_peek;
    r->user_data = user_data;

    r->track = lv_obj_create(parent);
    lv_obj_set_pos(r->track, x, y);
    lv_obj_set_size(r->track, w, h);
    lv_obj_set_style_bg_opa(r->track, 0, 0);
    lv_obj_set_style_border_width(r->track, 0, 0);
    lv_obj_set_style_radius(r->track, 0, 0);
    lv_obj_set_style_pad_all(r->track, 0, 0);
    lv_obj_clear_flag(r->track, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(r->track, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(r->track, on_ruler_touch, LV_EVENT_PRESSED, r);
    lv_obj_add_event_cb(r->track, on_ruler_touch, LV_EVENT_PRESSING, r);
    lv_obj_add_event_cb(r->track, on_ruler_touch, LV_EVENT_RELEASED, r);
    lv_obj_add_event_cb(r->track, on_ruler_touch, LV_EVENT_PRESS_LOST, r);

    for (int32_t i = 0; i < r->tick_count; ++i) {
        lv_obj_t *tk = lv_obj_create(r->track);
        lv_obj_set_style_border_width(tk, 0, 0);
        lv_obj_set_style_radius(tk, 0, 0);
        lv_obj_set_style_pad_all(tk, 0, 0);
        lv_obj_clear_flag(tk, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        r->ticks[i] = tk;
    }

    r->zero_dot = lv_obj_create(r->track);
    lv_obj_set_size(r->zero_dot, 4, 4);
    lv_obj_set_style_bg_color(r->zero_dot, ZVP_COLOR_FOCUS_AMBER, 0);
    lv_obj_set_style_bg_opa(r->zero_dot, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(r->zero_dot, 0, 0);
    lv_obj_set_style_radius(r->zero_dot, 0, 0);
    lv_obj_clear_flag(r->zero_dot, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    r->center_ptr = lv_obj_create(r->track);
    lv_obj_set_pos(r->center_ptr, r->center_x - 1, 3);
    lv_obj_set_size(r->center_ptr, 3, h - 6);
    lv_obj_set_style_bg_color(r->center_ptr, ZVP_COLOR_WHITE, 0);
    lv_obj_set_style_bg_opa(r->center_ptr, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(r->center_ptr, 0, 0);
    lv_obj_set_style_radius(r->center_ptr, 0, 0);
    lv_obj_clear_flag(r->center_ptr, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
}

void zvp_ui_ruler_update(zvp_ui_ruler_t *r,
                         int32_t cur_val, int32_t def_val,
                         int32_t min_val, int32_t max_val)
{
    if (!r || !r->track) {
        return;
    }
    if (r->cache_valid && r->cache_cur == cur_val && r->cache_def == def_val &&
        r->cache_min == min_val && r->cache_max == max_val) {
        return;
    }
    r->cache_valid = true;
    r->cache_cur = cur_val;
    r->cache_def = def_val;
    r->cache_min = min_val;
    r->cache_max = max_val;

    int32_t track_h = lv_obj_get_height(r->track);
    if (track_h < 20) {
        track_h = 39;
    }
    int32_t half = r->tick_count / 2;
    bool zero_visible = false;

    for (int32_t i = 0; i < r->tick_count; ++i) {
        int32_t offset = i - half;
        int32_t val = cur_val + offset;
        lv_obj_t *tk = r->ticks[i];
        int32_t cx = r->center_x + offset * r->step_px;

        if (val < min_val || val > max_val || cx < 8 || cx > r->track_w - 8) {
            zvp_ui_set_hidden_if_changed(tk, true);
            continue;
        }
        zvp_ui_set_hidden_if_changed(tk, false);

        bool is_zero = (val == def_val);
        bool is_major = ((abs(val - def_val) % 5) == 0);
        int32_t w = is_zero ? 2 : (is_major ? 2 : 1);
        int32_t h = is_zero ? 22 : (is_major ? 16 : 10);
        int32_t y = (track_h - h) / 2;

        zvp_ui_set_pos_if_changed(tk, cx - w / 2, y);
        zvp_ui_set_size_if_changed(tk, w, h);

        if (is_zero) {
            zvp_ui_set_bg_color_if_changed(tk, ZVP_COLOR_FOCUS_AMBER);
            zvp_ui_set_bg_opa_if_changed(tk, LV_OPA_COVER);
            zvp_ui_set_pos_if_changed(r->zero_dot, cx - 2, track_h - 6);
            zvp_ui_set_hidden_if_changed(r->zero_dot, false);
            zero_visible = true;
        } else if (is_major) {
            zvp_ui_set_bg_color_if_changed(tk, ZVP_COLOR_WHITE);
            zvp_ui_set_bg_opa_if_changed(tk, 204);
        } else {
            zvp_ui_set_bg_color_if_changed(tk, ZVP_COLOR_TEXT_SUB_B1);
            zvp_ui_set_bg_opa_if_changed(tk, 119);
        }
    }

    if (!zero_visible) {
        zvp_ui_set_hidden_if_changed(r->zero_dot, true);
    }
}

/* ============================================================================
 * V2 统一全屏列表 / 开关 / 子菜单组件实现
 * ========================================================================== */

static void on_v2_row_clicked(lv_event_t *e)
{
    zvp_ui_v2_row_t *r = (zvp_ui_v2_row_t *)lv_event_get_user_data(e);
    if (!r) {
        return;
    }
    if (r->locked) {
        if (r->on_locked) {
            r->on_locked(r->ud);
        }
        return;
    }
    if (r->on_press) {
        r->on_press(r->ud);
    }
}

static void on_v2_subrow_clicked(lv_event_t *e)
{
    zvp_ui_v2_subrow_t *r = (zvp_ui_v2_subrow_t *)lv_event_get_user_data(e);
    if (!r) {
        return;
    }
    if (r->locked) {
        if (r->on_locked) {
            r->on_locked(r->ud);
        }
        return;
    }
    if (r->kind == ZVP_UI_SUBROW_CYCLE) {
        if (r->on_cycle) {
            r->on_cycle(1, r->ud);
        }
    } else if (r->on_press) {
        r->on_press(r->ud);
    }
}

static void on_v2_subrow_prev(lv_event_t *e)
{
    zvp_ui_v2_subrow_t *r = (zvp_ui_v2_subrow_t *)lv_event_get_user_data(e);
    if (!r) {
        return;
    }
    if (r->locked) {
        if (r->on_locked) r->on_locked(r->ud);
        return;
    }
    if (!r->on_cycle) {
        return;
    }
    r->on_cycle(-1, r->ud);
}

static void on_v2_subrow_next(lv_event_t *e)
{
    zvp_ui_v2_subrow_t *r = (zvp_ui_v2_subrow_t *)lv_event_get_user_data(e);
    if (!r) {
        return;
    }
    if (r->locked) {
        if (r->on_locked) r->on_locked(r->ud);
        return;
    }
    if (!r->on_cycle) {
        return;
    }
    r->on_cycle(1, r->ud);
}

static void make_v2_switch(lv_obj_t *parent, int32_t cx, int32_t cy,
                           lv_obj_t **out_bg, lv_obj_t **out_knob)
{
    lv_obj_t *bg = lv_obj_create(parent);
    lv_obj_set_pos(bg, cx - 26, cy - 12);
    lv_obj_set_size(bg, 52, 24);
    lv_obj_set_style_bg_color(bg, ZVP_COLOR_M1_SWITCH_OFF, 0);
    lv_obj_set_style_bg_opa(bg, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(bg, 1, 0);
    lv_obj_set_style_border_color(bg, ZVP_COLOR_M1_BTN_BD, 0);
    lv_obj_set_style_border_opa(bg, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(bg, 12, 0);
    lv_obj_set_style_pad_all(bg, 0, 0);
    lv_obj_set_style_shadow_width(bg, 0, 0);
    lv_obj_clear_flag(bg, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *knob = lv_obj_create(bg);
    lv_obj_set_pos(knob, 2, 2);
    lv_obj_set_size(knob, 18, 18);
    lv_obj_set_style_bg_color(knob, ZVP_COLOR_M1_KNOB_OFF, 0);
    lv_obj_set_style_bg_opa(knob, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(knob, 0, 0);
    lv_obj_set_style_radius(knob, 9, 0);
    lv_obj_set_style_pad_all(knob, 0, 0);
    lv_obj_set_style_shadow_width(knob, 0, 0);
    lv_obj_clear_flag(knob, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    *out_bg = bg;
    *out_knob = knob;
}

static void update_v2_switch(lv_obj_t *bg, lv_obj_t *knob, bool on, bool locked)
{
    if (!bg || !knob) {
        return;
    }
    if (locked) {
        zvp_ui_set_bg_color_if_changed(bg, ZVP_COLOR_LOCKED_BG);
        zvp_ui_set_border_color_if_changed(bg, ZVP_COLOR_LOCKED_BORDER);
        zvp_ui_set_bg_color_if_changed(knob, ZVP_COLOR_LOCKED_TEXT);
        zvp_ui_set_pos_if_changed(knob, 2, 2);
    } else if (on) {
        zvp_ui_set_bg_color_if_changed(bg, ZVP_COLOR_TONE_GREEN_BG);
        zvp_ui_set_border_color_if_changed(bg, ZVP_COLOR_EDIT_GREEN);
        zvp_ui_set_bg_color_if_changed(knob, ZVP_COLOR_EDIT_GREEN);
        zvp_ui_set_pos_if_changed(knob, 30, 2);
    } else {
        zvp_ui_set_bg_color_if_changed(bg, ZVP_COLOR_M1_SWITCH_OFF);
        zvp_ui_set_border_color_if_changed(bg, ZVP_COLOR_M1_BTN_BD);
        zvp_ui_set_bg_color_if_changed(knob, ZVP_COLOR_M1_KNOB_OFF);
        zvp_ui_set_pos_if_changed(knob, 2, 2);
    }
}

lv_obj_t *zvp_ui_v2_list_create(lv_obj_t *parent, int32_t x, int32_t y,
                                  int32_t w, int32_t h, int32_t row_gap,
                                  bool has_scroll)
{
    lv_obj_t *list = lv_obj_create(parent);
    lv_obj_set_pos(list, x, y);
    lv_obj_set_size(list, w, h);
    lv_obj_set_style_bg_opa(list, 0, 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_radius(list, 0, 0);
    lv_obj_set_style_pad_left(list, 16, 0);
    lv_obj_set_style_pad_right(list, has_scroll ? 32 : 16, 0);
    lv_obj_set_style_pad_top(list, 10, 0);
    lv_obj_set_style_pad_bottom(list, 10, 0);
    lv_obj_set_style_pad_row(list, row_gap, 0);
    lv_obj_set_style_shadow_width(list, 0, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);

    if (has_scroll) {
        lv_obj_set_scroll_dir(list, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_style_width(list, 6, LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_color(list, ZVP_COLOR_FOCUS_AMBER, LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_opa(list, 230, LV_PART_SCROLLBAR);
        lv_obj_set_style_radius(list, 3, LV_PART_SCROLLBAR);
        lv_obj_set_style_pad_right(list, 16, LV_PART_SCROLLBAR);
        lv_obj_set_style_pad_top(list, 10, LV_PART_SCROLLBAR);
        lv_obj_set_style_pad_bottom(list, 10, LV_PART_SCROLLBAR);
    } else {
        lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
        lv_obj_clear_flag(list, LV_OBJ_FLAG_SCROLLABLE);
    }
    return list;
}

void zvp_ui_v2_make_row(lv_obj_t *list, const char *title, const char *sub,
                        bool has_switch, bool has_pill, bool has_chevron,
                        bool has_scroll,
                        void (*on_press)(void *ud),
                        void (*on_side)(int delta, void *ud),
                        void *ud, zvp_ui_v2_row_t *out)
{
    memset(out, 0, sizeof(*out));
    int32_t row_w = has_scroll ? 592 : 608;
    int32_t ctrl_cx = has_scroll ? 515 : 542;

    lv_obj_t *row = lv_button_create(list);
    lv_obj_set_size(row, row_w, 60);
    zvp_ui_style_m1_row(row);
    lv_obj_add_event_cb(row, on_v2_row_clicked, LV_EVENT_CLICKED, out);

    lv_obj_t *lt = zvp_ui_make_label(row, title ? title : "",
                                     &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_set_pos(lt, 16, 10);
    lv_obj_set_width(lt, has_scroll ? 426 : 448);
    lv_label_set_long_mode(lt, LV_LABEL_LONG_CLIP);

    lv_obj_t *ls = zvp_ui_make_label(row, sub ? sub : "",
                                     &zvp_font_zh12, ZVP_COLOR_TEXT_SUB);
    lv_obj_set_pos(ls, 16, 36);
    lv_obj_set_width(ls, has_scroll ? 426 : 448);
    lv_label_set_long_mode(ls, LV_LABEL_LONG_CLIP);

    if (has_switch) {
        make_v2_switch(row, ctrl_cx, 30, &out->sw_bg, &out->sw_knob);
    } else if (has_pill) {
        lv_obj_t *p = lv_obj_create(row);
        lv_obj_set_pos(p, ctrl_cx - 42, 16);
        lv_obj_set_size(p, 84, 28);
        lv_obj_set_style_bg_color(p, ZVP_COLOR_M1_BTN_BG, 0);
        lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(p, 1, 0);
        lv_obj_set_style_border_color(p, ZVP_COLOR_M1_BTN_BD, 0);
        lv_obj_set_style_radius(p, 5, 0);
        lv_obj_set_style_pad_all(p, 0, 0);
        lv_obj_set_style_shadow_width(p, 0, 0);
        lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *lp = zvp_ui_make_label(p, "", &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
        lv_obj_center(lp);
        out->pill = p;
        out->lbl_pill = lp;
    }

    if (has_chevron) {
        lv_obj_t *lc = zvp_ui_make_label(row, ">", &zvp_font_zh20, ZVP_COLOR_TEXT_DIS);
        lv_obj_set_pos(lc, row_w - 28, 19);
        lv_obj_set_width(lc, 16);
        lv_obj_set_style_text_align(lc, LV_TEXT_ALIGN_CENTER, 0);
        out->lbl_chev = lc;
    }

    out->row = row;
    out->lbl_title = lt;
    out->lbl_sub = ls;
    out->has_switch = has_switch;
    out->has_pill = has_pill;
    out->has_chevron = has_chevron;
    out->on_press = on_press;
    out->on_side = on_side;
    out->ud = ud;
}

void zvp_ui_v2_row_set(zvp_ui_v2_row_t *r, bool active, bool locked,
                       const char *pill_txt, zvp_ui_tone_t tone,
                       const char *sub_txt)
{
    if (!r || !r->row) {
        return;
    }
    r->active = active && !locked;
    r->locked = locked;

    if (locked) {
        zvp_ui_set_bg_color_if_changed(r->row, ZVP_COLOR_LOCKED_BG);
        zvp_ui_set_border_color_if_changed(r->row, ZVP_COLOR_LOCKED_BORDER);
        zvp_ui_set_text_color_if_changed(r->lbl_title, ZVP_COLOR_LOCKED_TEXT);
        zvp_ui_set_text_color_if_changed(r->lbl_sub, ZVP_COLOR_LOCKED_TEXT);
    } else {
        zvp_ui_set_bg_color_if_changed(r->row, active ? ZVP_COLOR_M1_CARD_ACT : ZVP_COLOR_M1_ROW_IDLE);
        zvp_ui_set_border_color_if_changed(r->row, ZVP_COLOR_M1_BORDER);
        zvp_ui_set_text_color_if_changed(r->lbl_title, ZVP_COLOR_WHITE);
        zvp_ui_set_text_color_if_changed(r->lbl_sub, ZVP_COLOR_TEXT_SUB);
    }

    if (sub_txt && r->lbl_sub) {
        zvp_ui_set_label_if_changed(r->lbl_sub, sub_txt);
    }

    if (r->has_switch) {
        update_v2_switch(r->sw_bg, r->sw_knob, active, locked);
    } else if (r->has_pill && r->pill && r->lbl_pill) {
        if (locked) {
            zvp_ui_set_bg_color_if_changed(r->pill, ZVP_COLOR_LOCKED_BG);
            zvp_ui_set_border_color_if_changed(r->pill, ZVP_COLOR_LOCKED_BORDER);
            zvp_ui_set_text_color_if_changed(r->lbl_pill, ZVP_COLOR_LOCKED_TEXT);
            if (pill_txt) {
                zvp_ui_set_label_if_changed(r->lbl_pill, pill_txt);
            }
        } else {
            zvp_ui_set_m1_badge(r->pill, r->lbl_pill, pill_txt ? pill_txt : "", tone);
        }
    }

    if (r->has_chevron && r->lbl_chev) {
        bool foc = lv_obj_has_state(r->row, LV_STATE_FOCUSED);
        zvp_ui_set_text_color_if_changed(r->lbl_chev,
                                         locked ? ZVP_COLOR_LOCKED_BORDER
                                                : (foc ? ZVP_COLOR_FOCUS_AMBER : ZVP_COLOR_TEXT_DIS));
    }
}

bool zvp_ui_v2_list_on_key(zvp_ui_t *ui, zvp_ui_v2_row_t *rows, int count,
                           uint32_t act_mask)
{
    if (!ui || !rows || count <= 0) {
        return false;
    }
    int cur = -1;
    for (int i = 0; i < count; ++i) {
        if (ui->focused_obj == rows[i].row) {
            cur = i;
            break;
        }
    }
    if (cur < 0) {
        return false;
    }

    if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
        if (cur == 0 && (act_mask & ZVP_ACT_NAV_UP)) {
            zvp_ui_shell_focus_active_tab(ui);
        } else {
            int nxt = (cur - 1 + count) % count;
            zvp_ui_set_focus_obj(ui, rows[nxt].row);
        }
        return true;
    }
    if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
        int nxt = (cur + 1) % count;
        zvp_ui_set_focus_obj(ui, rows[nxt].row);
        return true;
    }
    if (act_mask & ZVP_ACT_NAV_LEFT) {
        if (rows[cur].locked) {
            if (rows[cur].on_side && rows[cur].on_locked) {
                rows[cur].on_locked(rows[cur].ud);
                return true;
            }
            return false;
        }
        if (rows[cur].on_side) {
            rows[cur].on_side(-1, rows[cur].ud);
            return true;
        }
        return false;
    }
    if (act_mask & ZVP_ACT_NAV_RIGHT) {
        if (rows[cur].locked) {
            if (rows[cur].on_side && rows[cur].on_locked) {
                rows[cur].on_locked(rows[cur].ud);
                return true;
            }
            return false;
        }
        if (rows[cur].on_side) {
            rows[cur].on_side(1, rows[cur].ud);
            return true;
        }
        return false;
    }
    if (act_mask & ZVP_ACT_NAV_ENTER) {
        if (rows[cur].locked) {
            if (rows[cur].on_locked) {
                rows[cur].on_locked(rows[cur].ud);
            }
        } else if (rows[cur].on_press) {
            rows[cur].on_press(rows[cur].ud);
        }
        return true;
    }
    return false;
}

lv_obj_t *zvp_ui_v2_subhead_create(lv_obj_t *parent, const char *title,
                                   lv_event_cb_t on_back, void *ud,
                                   lv_obj_t **out_back_btn,
                                   lv_obj_t **out_title_lbl)
{
    lv_obj_t *hdr = lv_obj_create(parent);
    lv_obj_set_pos(hdr, 0, 0);
    lv_obj_set_size(hdr, 640, 45);
    lv_obj_set_style_bg_color(hdr, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(hdr, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(hdr, 0, 0);
    lv_obj_set_style_radius(hdr, 0, 0);
    lv_obj_set_style_pad_all(hdr, 0, 0);
    lv_obj_clear_flag(hdr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *sep = lv_obj_create(hdr);
    lv_obj_set_pos(sep, 0, 44);
    lv_obj_set_size(sep, 640, 1);
    lv_obj_set_style_bg_color(sep, ZVP_COLOR_M1_DIVIDER, 0);
    lv_obj_set_style_bg_opa(sep, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(sep, 0, 0);
    lv_obj_clear_flag(sep, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *btn_back = lv_button_create(hdr);
    lv_obj_set_pos(btn_back, 16, 5);
    lv_obj_set_size(btn_back, 88, 34);
    zvp_ui_style_m1_mini_btn(btn_back, ZVP_UI_TONE_NEUTRAL);
    if (on_back) {
        lv_obj_add_event_cb(btn_back, on_back, LV_EVENT_CLICKED, ud);
    }
    lv_obj_t *lbl_back = zvp_ui_make_label(btn_back, ZVP_TR("< 返回", "< Back", "< Lùi", "< 戻る", "< กลับ", "< Kembali", "< 返回"),
                                           &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_center(lbl_back);

    lv_obj_t *lbl_title = zvp_ui_make_label(hdr, title ? title : "",
                                            &zvp_font_zh20, ZVP_COLOR_FOCUS_AMBER);
    lv_obj_set_pos(lbl_title, 114, 11);
    lv_obj_set_width(lbl_title, 412);
    lv_obj_set_style_text_align(lbl_title, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(lbl_title, LV_LABEL_LONG_CLIP);

    if (out_back_btn) *out_back_btn = btn_back;
    if (out_title_lbl) *out_title_lbl = lbl_title;
    return hdr;
}

void zvp_ui_v2_make_subrow(lv_obj_t *list, const char *title, const char *sub,
                           zvp_ui_subrow_kind_t kind, bool has_scroll,
                           void (*on_press)(void *ud),
                           void (*on_cycle)(int delta, void *ud),
                           void *ud, zvp_ui_v2_subrow_t *out)
{
    memset(out, 0, sizeof(*out));
    int32_t row_w = has_scroll ? 594 : 608;
    int32_t ctrl_cx = has_scroll ? 518 : 532;
    int32_t text_w = (kind == ZVP_UI_SUBROW_CYCLE) ? (row_w - 196) : (row_w - 144);

    lv_obj_t *row = lv_button_create(list);
    lv_obj_set_size(row, row_w, 52);
    zvp_ui_style_m1_row(row);
    lv_obj_add_event_cb(row, on_v2_subrow_clicked, LV_EVENT_CLICKED, out);

    lv_obj_t *lt = zvp_ui_make_label(row, title ? title : "",
                                     &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_set_width(lt, text_w);
    lv_label_set_long_mode(lt, LV_LABEL_LONG_CLIP);
    if (sub && sub[0]) {
        lv_obj_set_pos(lt, 16, 7);
        lv_obj_t *ls = zvp_ui_make_label(row, sub, &zvp_font_zh12, ZVP_COLOR_TEXT_SUB);
        lv_obj_set_pos(ls, 16, 30);
        lv_obj_set_width(ls, text_w);
        lv_label_set_long_mode(ls, LV_LABEL_LONG_CLIP);
        out->lbl_sub = ls;
    } else {
        lv_obj_set_pos(lt, 16, 14);
    }

    if (kind == ZVP_UI_SUBROW_SWITCH) {
        make_v2_switch(row, ctrl_cx, 26, &out->sw_bg, &out->sw_knob);
    } else if (kind == ZVP_UI_SUBROW_CYCLE) {
        lv_obj_t *bp = lv_button_create(row);
        lv_obj_set_pos(bp, row_w - 180, 6);
        lv_obj_set_size(bp, 26, 40);
        lv_obj_set_style_bg_opa(bp, 0, 0);
        lv_obj_set_style_border_width(bp, 0, 0);
        lv_obj_set_style_shadow_width(bp, 0, 0);
        lv_obj_clear_flag(bp, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(bp, on_v2_subrow_prev, LV_EVENT_CLICKED, out);
        lv_obj_t *lprev = zvp_ui_make_label(bp, "<", &zvp_font_zh18, ZVP_COLOR_TEXT_DIS);
        lv_obj_center(lprev);

        lv_obj_t *lv = zvp_ui_make_label(row, "", &zvp_font_zh18, ZVP_COLOR_WHITE);
        lv_obj_set_pos(lv, row_w - 154, 15);
        lv_obj_set_width(lv, 124);
        lv_obj_set_style_text_align(lv, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_long_mode(lv, LV_LABEL_LONG_CLIP);

        lv_obj_t *bn = lv_button_create(row);
        lv_obj_set_pos(bn, row_w - 30, 6);
        lv_obj_set_size(bn, 26, 40);
        lv_obj_set_style_bg_opa(bn, 0, 0);
        lv_obj_set_style_border_width(bn, 0, 0);
        lv_obj_set_style_shadow_width(bn, 0, 0);
        lv_obj_clear_flag(bn, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(bn, on_v2_subrow_next, LV_EVENT_CLICKED, out);
        lv_obj_t *lnext = zvp_ui_make_label(bn, ">", &zvp_font_zh18, ZVP_COLOR_TEXT_DIS);
        lv_obj_center(lnext);

        out->btn_prev = bp;
        out->lbl_prev = lprev;
        out->lbl_val = lv;
        out->btn_next = bn;
        out->lbl_next = lnext;
    } else {
        int32_t pw = (kind == ZVP_UI_SUBROW_ACTION) ? 112 : 104;
        lv_obj_t *p = lv_obj_create(row);
        lv_obj_set_pos(p, row_w - 12 - pw, 11);
        lv_obj_set_size(p, pw, 30);
        lv_obj_set_style_bg_color(p, ZVP_COLOR_M1_BTN_BG, 0);
        lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(p, 1, 0);
        lv_obj_set_style_border_color(p, ZVP_COLOR_M1_BTN_BD, 0);
        lv_obj_set_style_radius(p, 5, 0);
        lv_obj_set_style_pad_all(p, 0, 0);
        lv_obj_set_style_shadow_width(p, 0, 0);
        lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *lp = zvp_ui_make_label(p, "", &zvp_font_zh18, ZVP_COLOR_WHITE);
        lv_obj_center(lp);
        out->pill = p;
        out->lbl_pill = lp;
    }

    out->row = row;
    out->lbl_title = lt;
    out->kind = kind;
    out->on_press = on_press;
    out->on_cycle = on_cycle;
    out->ud = ud;
}

void zvp_ui_v2_subrow_set(zvp_ui_v2_subrow_t *r, bool active, bool locked,
                          const char *val_txt, zvp_ui_tone_t tone,
                          const char *sub_txt)
{
    if (!r || !r->row) {
        return;
    }
    r->active = active && !locked;
    r->locked = locked;

    if (locked) {
        zvp_ui_set_bg_color_if_changed(r->row, ZVP_COLOR_LOCKED_BG);
        zvp_ui_set_border_color_if_changed(r->row, ZVP_COLOR_LOCKED_BORDER);
        zvp_ui_set_text_color_if_changed(r->lbl_title, ZVP_COLOR_LOCKED_TEXT);
        if (r->lbl_sub) zvp_ui_set_text_color_if_changed(r->lbl_sub, ZVP_COLOR_LOCKED_TEXT);
    } else {
        zvp_ui_set_bg_color_if_changed(r->row, active ? ZVP_COLOR_M1_CARD_ACT : ZVP_COLOR_M1_ROW_IDLE);
        zvp_ui_set_border_color_if_changed(r->row, ZVP_COLOR_M1_BORDER);
        zvp_ui_set_text_color_if_changed(r->lbl_title, ZVP_COLOR_WHITE);
        if (r->lbl_sub) zvp_ui_set_text_color_if_changed(r->lbl_sub, ZVP_COLOR_TEXT_SUB);
    }

    if (sub_txt && r->lbl_sub) {
        zvp_ui_set_label_if_changed(r->lbl_sub, sub_txt);
    }

    if (r->kind == ZVP_UI_SUBROW_SWITCH) {
        update_v2_switch(r->sw_bg, r->sw_knob, active, locked);
    } else if (r->kind == ZVP_UI_SUBROW_CYCLE) {
        if (val_txt && r->lbl_val) {
            zvp_ui_set_label_if_changed(r->lbl_val, val_txt);
        }
        lv_color_t fg = locked ? ZVP_COLOR_LOCKED_TEXT
                               : ((tone == ZVP_UI_TONE_GREEN) ? ZVP_COLOR_EDIT_GREEN
                                 : (tone == ZVP_UI_TONE_AMBER) ? ZVP_COLOR_FOCUS_AMBER
                                 : (tone == ZVP_UI_TONE_RED) ? ZVP_COLOR_DANGER_RED
                                 : ZVP_COLOR_WHITE);
        if (r->lbl_val) zvp_ui_set_text_color_if_changed(r->lbl_val, fg);
        if (r->lbl_prev) zvp_ui_set_text_color_if_changed(r->lbl_prev, locked ? ZVP_COLOR_LOCKED_BORDER : ZVP_COLOR_TEXT_DIS);
        if (r->lbl_next) zvp_ui_set_text_color_if_changed(r->lbl_next, locked ? ZVP_COLOR_LOCKED_BORDER : ZVP_COLOR_TEXT_DIS);
    } else if (r->pill && r->lbl_pill) {
        if (locked) {
            zvp_ui_set_bg_color_if_changed(r->pill, ZVP_COLOR_LOCKED_BG);
            zvp_ui_set_border_color_if_changed(r->pill, ZVP_COLOR_LOCKED_BORDER);
            zvp_ui_set_text_color_if_changed(r->lbl_pill, ZVP_COLOR_LOCKED_TEXT);
            if (val_txt) zvp_ui_set_label_if_changed(r->lbl_pill, val_txt);
        } else {
            zvp_ui_set_m1_badge(r->pill, r->lbl_pill, val_txt ? val_txt : "", tone);
        }
    }
}

bool zvp_ui_v2_sub_on_key(zvp_ui_t *ui, lv_obj_t *btn_back,
                          zvp_ui_v2_subrow_t *rows, int count,
                          uint32_t act_mask, void (*on_exit_fn)(zvp_ui_t *))
{
    if (!ui || count <= 0) {
        return false;
    }
    if (act_mask & ZVP_ACT_CLOSE_MENU) {
        if (on_exit_fn) on_exit_fn(ui);
        return true;
    }
    if (ui->focused_obj == btn_back) {
        if (act_mask & ZVP_ACT_NAV_ENTER) {
            if (on_exit_fn) on_exit_fn(ui);
            return true;
        }
        if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT | ZVP_ACT_NAV_RIGHT)) {
            zvp_ui_set_focus_obj(ui, rows[0].row);
            return true;
        }
        return true;
    }

    int cur = -1;
    for (int i = 0; i < count; ++i) {
        if (ui->focused_obj == rows[i].row) {
            cur = i;
            break;
        }
    }
    if (cur < 0) {
        if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_NAV_DOWN)) {
            zvp_ui_set_focus_obj(ui, rows[0].row);
            return true;
        }
        return false;
    }

    if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_PREV)) {
        if (cur == 0 && (act_mask & ZVP_ACT_NAV_UP) && btn_back) {
            zvp_ui_set_focus_obj(ui, btn_back);
        } else {
            int nxt = (cur - 1 + count) % count;
            zvp_ui_set_focus_obj(ui, rows[nxt].row);
        }
        return true;
    }
    if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT)) {
        int nxt = (cur + 1) % count;
        zvp_ui_set_focus_obj(ui, rows[nxt].row);
        return true;
    }
    if (act_mask & ZVP_ACT_NAV_LEFT) {
        if (rows[cur].locked) {
            if (rows[cur].kind == ZVP_UI_SUBROW_CYCLE && rows[cur].on_locked) {
                rows[cur].on_locked(rows[cur].ud);
            }
            return true;
        }
        if (rows[cur].kind == ZVP_UI_SUBROW_CYCLE && rows[cur].on_cycle) {
            rows[cur].on_cycle(-1, rows[cur].ud);
            return true;
        }
        return true;
    }
    if (act_mask & ZVP_ACT_NAV_RIGHT) {
        if (rows[cur].locked) {
            if (rows[cur].kind == ZVP_UI_SUBROW_CYCLE && rows[cur].on_locked) {
                rows[cur].on_locked(rows[cur].ud);
            }
            return true;
        }
        if (rows[cur].kind == ZVP_UI_SUBROW_CYCLE && rows[cur].on_cycle) {
            rows[cur].on_cycle(1, rows[cur].ud);
            return true;
        }
        return true;
    }
    if (act_mask & ZVP_ACT_NAV_ENTER) {
        if (rows[cur].locked) {
            if (rows[cur].on_locked) {
                rows[cur].on_locked(rows[cur].ud);
            }
        } else {
            if (rows[cur].kind == ZVP_UI_SUBROW_CYCLE && rows[cur].on_cycle) {
                rows[cur].on_cycle(1, rows[cur].ud);
            } else if (rows[cur].on_press) {
                rows[cur].on_press(rows[cur].ud);
            }
        }
        return true;
    }
    return false;
}

lv_obj_t *zvp_ui_v2_make_sub_status(lv_obj_t *parent, lv_obj_t **out_lbl)
{
    lv_obj_t *box = zvp_ui_make_panel(parent, 16, 355, 608, 34, LV_OPA_COVER);
    lv_obj_set_style_bg_color(box, ZVP_COLOR_M1_ROW_IDLE, 0);
    lv_obj_set_style_radius(box, 5, 0);
    lv_obj_t *lbl = zvp_ui_make_label(box, "", &zvp_font_zh12, ZVP_COLOR_EDIT_GREEN);
    lv_obj_set_pos(lbl, 14, 9);
    lv_obj_set_width(lbl, 580);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_CLIP);
    if (out_lbl) *out_lbl = lbl;
    return box;
}

void zvp_ui_v2_set_sub_status(lv_obj_t *box, lv_obj_t *lbl,
                              const char *txt, zvp_ui_tone_t tone)
{
    (void)box;
    if (!lbl) return;
    lv_color_t fg = (tone == ZVP_UI_TONE_GREEN) ? ZVP_COLOR_EDIT_GREEN
                  : (tone == ZVP_UI_TONE_AMBER) ? ZVP_COLOR_FOCUS_AMBER
                  : (tone == ZVP_UI_TONE_RED)   ? ZVP_COLOR_DANGER_RED
                  : ZVP_COLOR_TEXT_SUB;
    zvp_ui_set_text_color_if_changed(lbl, fg);
    zvp_ui_set_label_if_changed(lbl, txt ? txt : "");
}

void zvp_ui_v2_style_grid_btn(lv_obj_t *btn, lv_obj_t *lbl,
                              bool active, bool locked)
{
    if (!btn) return;
    if (locked) {
        zvp_ui_set_bg_color_if_changed(btn, ZVP_COLOR_LOCKED_BG);
        zvp_ui_set_border_color_if_changed(btn, ZVP_COLOR_LOCKED_BORDER);
        if (lbl) zvp_ui_set_text_color_if_changed(lbl, ZVP_COLOR_LOCKED_TEXT);
    } else {
        zvp_ui_set_bg_color_if_changed(btn, active ? ZVP_COLOR_TONE_GREEN_BG : ZVP_COLOR_M1_ROW_IDLE);
        zvp_ui_set_border_color_if_changed(btn, active ? ZVP_COLOR_EDIT_GREEN : ZVP_COLOR_M1_BORDER);
        if (lbl) zvp_ui_set_text_color_if_changed(lbl, active ? ZVP_COLOR_EDIT_GREEN : ZVP_COLOR_WHITE);
    }
}

bool zvp_ui_v2_grid_on_key(zvp_ui_t *ui, lv_obj_t *btn_back,
                           lv_obj_t **btns, int count, int cols,
                           uint32_t act_mask, void (*on_exit_fn)(zvp_ui_t *))
{
    if (!ui || !btns || count <= 0 || cols <= 0) {
        return false;
    }
    if (act_mask & ZVP_ACT_CLOSE_MENU) {
        if (on_exit_fn) on_exit_fn(ui);
        return true;
    }
    if (ui->focused_obj == btn_back) {
        if (act_mask & ZVP_ACT_NAV_ENTER) {
            if (on_exit_fn) on_exit_fn(ui);
            return true;
        }
        if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_NEXT | ZVP_ACT_NAV_RIGHT)) {
            zvp_ui_set_focus_obj(ui, btns[0]);
            return true;
        }
        return true;
    }
    int cur = -1;
    for (int i = 0; i < count; ++i) {
        if (ui->focused_obj == btns[i]) {
            cur = i;
            break;
        }
    }
    if (cur < 0) {
        zvp_ui_set_focus_obj(ui, btns[0]);
        return true;
    }
    if (act_mask & ZVP_ACT_NAV_ENTER) {
        lv_obj_send_event(btns[cur], LV_EVENT_CLICKED, NULL);
        return true;
    }
    int nxt = cur;
    if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_DIAL_PREV)) {
        nxt = (cur - 1 + count) % count;
    } else if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT)) {
        nxt = (cur + 1) % count;
    } else if (act_mask & ZVP_ACT_NAV_UP) {
        if (cur < cols && btn_back) {
            zvp_ui_set_focus_obj(ui, btn_back);
            return true;
        }
        nxt = cur - cols;
        if (nxt < 0) nxt = cur;
    } else if (act_mask & ZVP_ACT_NAV_DOWN) {
        if (cur + cols < count) nxt = cur + cols;
    }
    zvp_ui_set_focus_obj(ui, btns[nxt]);
    return true;
}

/* ============================================================================
 * V2 互斥锁定说明弹窗（含红色警示说明 + 一键切换操作）
 * ========================================================================== */

typedef struct zvp_v2_lock_popup_ctx {
    lv_obj_t  *backdrop;
    lv_obj_t  *card;
    lv_obj_t  *lbl_title;
    lv_obj_t  *lbl_why;
    lv_obj_t  *lbl_guide_hdr;
    lv_obj_t  *lbl_guide1;
    lv_obj_t  *lbl_guide2;
    lv_obj_t  *lbl_note_red;
    lv_obj_t  *btn_close;
    lv_obj_t  *lbl_close;
    lv_obj_t  *btn_action;
    lv_obj_t  *lbl_action;
    lv_obj_t  *prev_focus;
    bool       open;
    bool       has_action;
    void     (*on_action)(void *ud);
    void      *ud;
} zvp_v2_lock_popup_ctx_t;

static zvp_v2_lock_popup_ctx_t s_lock_pop;

static void on_lock_pop_close(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    zvp_ui_v2_hide_lock_popup(rt ? &rt->ui : NULL);
}

static void on_lock_pop_action(lv_event_t *e)
{
    (void)e;
    void (*fn)(void *) = s_lock_pop.on_action;
    void *ud = s_lock_pop.ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    zvp_ui_v2_hide_lock_popup(rt ? &rt->ui : NULL);
    if (fn) {
        fn(ud);
    }
}

static void ensure_lock_popup_built(zvp_ui_t *ui)
{
    if (s_lock_pop.backdrop || !ui || !ui->m1_shell) {
        return;
    }

    lv_obj_t *bd = lv_obj_create(ui->m1_shell);
    lv_obj_set_pos(bd, 0, 0);
    lv_obj_set_size(bd, ZVP_SCREEN_WIDTH, ZVP_SCREEN_HEIGHT);
    lv_obj_set_style_bg_color(bd, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(bd, 180, 0);
    lv_obj_set_style_border_width(bd, 0, 0);
    lv_obj_set_style_radius(bd, 0, 0);
    lv_obj_set_style_pad_all(bd, 0, 0);
    lv_obj_add_flag(bd, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(bd, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(bd, on_lock_pop_close, LV_EVENT_CLICKED, NULL);
    lv_obj_add_flag(bd, LV_OBJ_FLAG_HIDDEN);
    s_lock_pop.backdrop = bd;

    /* Modal card (70, 96, 500x288) */
    lv_obj_t *card = lv_obj_create(bd);
    lv_obj_set_pos(card, 70, 96);
    lv_obj_set_size(card, 500, 288);
    lv_obj_set_style_bg_color(card, ZVP_COLOR_M1_CANVAS, 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(card, 2, 0);
    lv_obj_set_style_border_color(card, ZVP_COLOR_FOCUS_AMBER, 0);
    lv_obj_set_style_radius(card, 8, 0);
    lv_obj_set_style_pad_all(card, 0, 0);
    lv_obj_set_style_shadow_width(card, 0, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE); /* stop clicks reaching backdrop */
    s_lock_pop.card = card;

    /* Header bar (0, 0, 496, 44) */
    lv_obj_t *hdr = lv_obj_create(card);
    lv_obj_set_pos(hdr, 0, 0);
    lv_obj_set_size(hdr, 496, 44);
    lv_obj_set_style_bg_color(hdr, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(hdr, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(hdr, 0, 0);
    lv_obj_set_style_radius(hdr, 0, 0);
    lv_obj_set_style_pad_all(hdr, 0, 0);
    lv_obj_clear_flag(hdr, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *sep = zvp_ui_make_divider(card, 0, 44, 496, 1, LV_OPA_COVER);
    lv_obj_set_style_bg_color(sep, ZVP_COLOR_M1_DIVIDER, 0);

    s_lock_pop.lbl_title = zvp_ui_make_label(hdr, "", &zvp_font_zh20, ZVP_COLOR_FOCUS_AMBER);
    lv_obj_set_pos(s_lock_pop.lbl_title, 18, 11);
    lv_obj_set_width(s_lock_pop.lbl_title, 368);
    lv_label_set_long_mode(s_lock_pop.lbl_title, LV_LABEL_LONG_CLIP);

    lv_obj_t *lbl_badge = NULL;
    lv_obj_t *badge = zvp_ui_make_m1_badge(hdr, &lbl_badge);
    lv_obj_set_pos(badge, 396, 9);
    lv_obj_set_size(badge, 84, 26);
    zvp_ui_set_m1_badge(badge, lbl_badge,
                        ZVP_TR("已锁定", "LOCKED", "ĐÃ KHÓA", "ロック", "ล็อก", "TERKUNCI", "已鎖定"),
                        ZVP_UI_TONE_RED);

    /* Why summary */
    s_lock_pop.lbl_why = zvp_ui_make_label(card, "", &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_set_pos(s_lock_pop.lbl_why, 18, 54);
    lv_obj_set_width(s_lock_pop.lbl_why, 460);
    lv_label_set_long_mode(s_lock_pop.lbl_why, LV_LABEL_LONG_WRAP);

    /* Guide box (18, 98, 460x124) */
    lv_obj_t *gbox = zvp_ui_make_panel(card, 18, 98, 460, 124, LV_OPA_COVER);
    lv_obj_set_style_bg_color(gbox, ZVP_COLOR_M1_CARD, 0);
    lv_obj_set_style_border_color(gbox, ZVP_COLOR_M1_BORDER, 0);
    lv_obj_set_style_radius(gbox, 6, 0);

    s_lock_pop.lbl_guide_hdr = zvp_ui_make_label(gbox, "", &zvp_font_zh18, ZVP_COLOR_EDIT_GREEN);
    lv_obj_set_pos(s_lock_pop.lbl_guide_hdr, 12, 8);
    lv_obj_set_width(s_lock_pop.lbl_guide_hdr, 436);
    lv_label_set_long_mode(s_lock_pop.lbl_guide_hdr, LV_LABEL_LONG_CLIP);

    s_lock_pop.lbl_guide1 = zvp_ui_make_label(gbox, "", &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_set_pos(s_lock_pop.lbl_guide1, 12, 34);
    lv_obj_set_width(s_lock_pop.lbl_guide1, 436);
    lv_label_set_long_mode(s_lock_pop.lbl_guide1, LV_LABEL_LONG_CLIP);

    s_lock_pop.lbl_guide2 = zvp_ui_make_label(gbox, "", &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_set_pos(s_lock_pop.lbl_guide2, 12, 60);
    lv_obj_set_width(s_lock_pop.lbl_guide2, 436);
    lv_label_set_long_mode(s_lock_pop.lbl_guide2, LV_LABEL_LONG_CLIP);

    s_lock_pop.lbl_note_red = zvp_ui_make_label(gbox, "", &zvp_font_zh18, ZVP_COLOR_DANGER_RED);
    lv_obj_set_pos(s_lock_pop.lbl_note_red, 12, 88);
    lv_obj_set_width(s_lock_pop.lbl_note_red, 436);
    lv_label_set_long_mode(s_lock_pop.lbl_note_red, LV_LABEL_LONG_CLIP);

    /* Action buttons row (y=232, h=40) */
    s_lock_pop.btn_close = lv_button_create(card);
    lv_obj_set_pos(s_lock_pop.btn_close, 18, 232);
    lv_obj_set_size(s_lock_pop.btn_close, 176, 40);
    zvp_ui_style_m1_mini_btn(s_lock_pop.btn_close, ZVP_UI_TONE_NEUTRAL);
    lv_obj_add_event_cb(s_lock_pop.btn_close, on_lock_pop_close, LV_EVENT_CLICKED, NULL);
    s_lock_pop.lbl_close = zvp_ui_make_label(s_lock_pop.btn_close,
                                             ZVP_TR("关闭", "Close", "Đóng", "閉じる", "ปิด", "Tutup", "關閉"),
                                             &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_center(s_lock_pop.lbl_close);

    s_lock_pop.btn_action = lv_button_create(card);
    lv_obj_set_pos(s_lock_pop.btn_action, 206, 232);
    lv_obj_set_size(s_lock_pop.btn_action, 272, 40);
    zvp_ui_style_m1_mini_btn(s_lock_pop.btn_action, ZVP_UI_TONE_AMBER);
    lv_obj_add_event_cb(s_lock_pop.btn_action, on_lock_pop_action, LV_EVENT_CLICKED, NULL);
    s_lock_pop.lbl_action = zvp_ui_make_label(s_lock_pop.btn_action, "", &zvp_font_zh18, ZVP_COLOR_FOCUS_AMBER);
    lv_obj_set_width(s_lock_pop.lbl_action, 256);
    lv_obj_set_style_text_align(s_lock_pop.lbl_action, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(s_lock_pop.lbl_action, LV_LABEL_LONG_CLIP);
    lv_obj_center(s_lock_pop.lbl_action);
}

void zvp_ui_v2_show_lock_popup(zvp_ui_t *ui, const zvp_ui_v2_lock_desc_t *desc)
{
    if (!ui || !desc) {
        return;
    }
    ensure_lock_popup_built(ui);
    if (!s_lock_pop.backdrop) {
        return;
    }
    s_lock_pop.prev_focus = ui->focused_obj;
    s_lock_pop.on_action = desc->on_action;
    s_lock_pop.ud = desc->ud;
    s_lock_pop.has_action = (desc->on_action != NULL && desc->action_lbl && desc->action_lbl[0]);

    zvp_ui_set_label_if_changed(s_lock_pop.lbl_title, desc->title ? desc->title : "");
    zvp_ui_set_label_if_changed(s_lock_pop.lbl_why, desc->why ? desc->why : "");
    zvp_ui_set_label_if_changed(s_lock_pop.lbl_guide_hdr, desc->guide_hdr ? desc->guide_hdr : "");
    zvp_ui_set_label_if_changed(s_lock_pop.lbl_guide1, desc->guide1 ? desc->guide1 : "");
    zvp_ui_set_label_if_changed(s_lock_pop.lbl_guide2, desc->guide2 ? desc->guide2 : "");
    zvp_ui_set_label_if_changed(s_lock_pop.lbl_note_red, desc->note_red ? desc->note_red : "");

    if (s_lock_pop.has_action) {
        zvp_ui_set_label_if_changed(s_lock_pop.lbl_action, desc->action_lbl);
        lv_obj_clear_flag(s_lock_pop.btn_action, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(s_lock_pop.btn_close, 18, 232);
        lv_obj_set_size(s_lock_pop.btn_close, 176, 40);
    } else {
        lv_obj_add_flag(s_lock_pop.btn_action, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(s_lock_pop.btn_close, 150, 232);
        lv_obj_set_size(s_lock_pop.btn_close, 196, 40);
    }

    s_lock_pop.open = true;
    lv_obj_clear_flag(s_lock_pop.backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_lock_pop.backdrop);
    zvp_ui_set_focus_obj(ui, s_lock_pop.has_action ? s_lock_pop.btn_action : s_lock_pop.btn_close);
}

void zvp_ui_v2_show_simple_lock(zvp_ui_t *ui, const char *title, const char *why,
                                const char *guide1, const char *guide2,
                                const char *note_red)
{
    zvp_ui_v2_lock_desc_t d;
    memset(&d, 0, sizeof(d));
    d.title = title;
    d.why = why;
    d.guide_hdr = ZVP_TR("使用说明：", "How to resolve:", "Cách sử dụng:", "対処方法:", "วิธีแก้ไข:", "Cara membuka:", "使用說明：");
    d.guide1 = guide1;
    d.guide2 = guide2;
    d.note_red = note_red;
    zvp_ui_v2_show_lock_popup(ui, &d);
}

void zvp_ui_v2_hide_lock_popup(zvp_ui_t *ui)
{
    if (!s_lock_pop.open && !s_lock_pop.backdrop) {
        return;
    }
    s_lock_pop.open = false;
    if (s_lock_pop.backdrop) {
        lv_obj_add_flag(s_lock_pop.backdrop, LV_OBJ_FLAG_HIDDEN);
    }
    if (ui && s_lock_pop.prev_focus) {
        zvp_ui_set_focus_obj(ui, s_lock_pop.prev_focus);
    }
    s_lock_pop.prev_focus = NULL;
}

bool zvp_ui_v2_lock_popup_is_open(void)
{
    return s_lock_pop.open;
}

bool zvp_ui_v2_lock_popup_on_key(zvp_ui_t *ui, uint32_t act_mask)
{
    if (!s_lock_pop.open || !ui) {
        return false;
    }
    if (act_mask & ZVP_ACT_CLOSE_MENU) {
        zvp_ui_v2_hide_lock_popup(ui);
        return true;
    }
    if (s_lock_pop.has_action && (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_PREV | ZVP_ACT_DIAL_NEXT))) {
        lv_obj_t *nxt = (ui->focused_obj == s_lock_pop.btn_close) ? s_lock_pop.btn_action : s_lock_pop.btn_close;
        zvp_ui_set_focus_obj(ui, nxt);
        return true;
    }
    if (act_mask & ZVP_ACT_NAV_ENTER) {
        if (s_lock_pop.has_action && ui->focused_obj == s_lock_pop.btn_action) {
            on_lock_pop_action(NULL);
        } else {
            zvp_ui_v2_hide_lock_popup(ui);
        }
        return true;
    }
    return true;
}
