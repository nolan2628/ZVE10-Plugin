#include "zvp_ui_internal.h"
#if ZVP_FEAT_DOUBLE_EXP
#include <stdlib.h>

#define ZVP_DEXP_SUB_ROW_COUNT 6

typedef struct zvp_dexp_sub_ctx {
    lv_obj_t           *root;
    lv_obj_t           *btn_back;
    zvp_ui_v2_subrow_t  rows[ZVP_DEXP_SUB_ROW_COUNT];
    lv_obj_t           *status_box;
    lv_obj_t           *status_lbl;
    void              (*on_exit)(zvp_ui_t *ui);
} zvp_dexp_sub_ctx_t;

typedef struct zvp_dexp_hud_ctx {
    lv_obj_t *win;
    lv_obj_t *lbl_progress;
    lv_obj_t *btn_rewind;
    lv_obj_t *lbl_rewind;
    lv_obj_t *btn_exit;
    lv_obj_t *lbl_exit;
} zvp_dexp_hud_ctx_t;

typedef struct zvp_dexp_ghost_ctx {
    lv_obj_t *img;
    lv_image_dsc_t dsc;
    uint32_t shown_generation;
    uint8_t  shown_alpha;
    bool src_attached;
} zvp_dexp_ghost_ctx_t;

static zvp_dexp_sub_ctx_t s_dexp_sub;
static zvp_dexp_hud_ctx_t s_dexp_hud;
static zvp_dexp_ghost_ctx_t s_dexp_ghost;

/* ============================================================================
 * 全屏「双重曝光合成成片预览」模态页（640x480）
 *   - 仅浏览已合成输出到 ZVP/DOUBLE/ 的成品 JPG，按时间/文件名降序最新排第 1 张
 *   - 整屏 640x480 舞台尽可能放大展示（横幅 640x360 满宽，竖拍 270x480 满高）
 *   - 左上角半透明 [ 返回 ] 按钮，右上角半透明文件名徽章，拨轮/左右滑动切图
 * ========================================================================== */
typedef struct dexp_preview_ctx {
    lv_obj_t       *modal;
    lv_obj_t       *stage;
    lv_obj_t       *img;
    lv_obj_t       *lbl_badge;
    lv_obj_t       *lbl_status;
    lv_obj_t       *lbl_empty;
    lv_image_dsc_t  dsc;
    uint16_t       *disp_565;
    int             w;
    int             h;
    int32_t         press_x;
    bool            pressing;
    bool            open;
    int             idx;
    char            photo_list[ZVP_DEXP_MAX_LIST_JPGS][ZVP_DEXP_PATH_MAX];
    int             photo_cnt;
} dexp_preview_ctx_t;

static dexp_preview_ctx_t s_pv;

static const char *dexp_basename(const char *path)
{
    if (!path || !path[0]) return "-";
    const char *p = strrchr(path, '/');
    return p ? (p + 1) : path;
}

static void dexp_preview_free_bufs(void)
{
    if (s_pv.img) {
        lv_image_set_src(s_pv.img, NULL);
    }
    free(s_pv.disp_565);
    s_pv.disp_565 = NULL;
    s_pv.w = 0;
    s_pv.h = 0;
}

static void dexp_preview_sync_ui(void)
{
    if (!s_pv.open) return;
    if (s_pv.lbl_empty) zvp_ui_set_hidden_if_changed(s_pv.lbl_empty, s_pv.photo_cnt > 0);
    if (s_pv.lbl_badge) {
        char hb[160];
        if (s_pv.photo_cnt > 0 && s_pv.idx >= 0 && s_pv.idx < s_pv.photo_cnt) {
            snprintf(hb, sizeof(hb), "%s  (%d/%d)",
                     dexp_basename(s_pv.photo_list[s_pv.idx]),
                     s_pv.idx + 1, s_pv.photo_cnt);
        } else {
            snprintf(hb, sizeof(hb), "%s",
                     ZVP_TR("双重曝光成片预览", "DoubleExp Gallery", "Ảnh phơi kép", "多重露光プレビュー", "ดูภาพซ้อน", "Pratinjau Ganda", "雙重曝光成片預覽"));
        }
        zvp_ui_set_label_if_changed(s_pv.lbl_badge, hb);
    }
}

static void dexp_preview_load_idx(zvp_runtime_t *rt, int idx)
{
    if (!s_pv.open || !rt || s_pv.photo_cnt <= 0) {
        dexp_preview_sync_ui();
        return;
    }
    if (idx < 0) idx = s_pv.photo_cnt - 1;
    if (idx >= s_pv.photo_cnt) idx = 0;
    s_pv.idx = idx;
    if (s_pv.lbl_status) {
        zvp_ui_set_label_if_changed(s_pv.lbl_status,
                                    ZVP_TR("加载中...", "Loading...", "Đang tải...", "読込中...", "กำลังโหลด...", "Memuat...", "載入中..."));
        lv_obj_set_style_text_color(s_pv.lbl_status, ZVP_COLOR_TEXT_SUB, 0);
    }
    dexp_preview_free_bufs();

    uint8_t *rgb = NULL;
    int w = 0, h = 0;
    uint8_t orient = 1u;
    int rc = zvp_dexp_preview_load(&rt->dexp, s_pv.photo_list[idx], 640, 480, &rgb, &w, &h, &orient);
    if (rc == 0 && rgb && w > 0 && h > 0) {
        size_t px = (size_t)w * (size_t)h;
        s_pv.disp_565 = (uint16_t *)malloc(px * 2u);
        if (s_pv.disp_565) {
            /* 复用带 4x4 Bayer 有序抖动的 RGB565 转换，消除 RGBA4444 色带 */
            zvp_dexp_preview_render_rgb565(rgb, w, h, NULL, 0, 0,
                                           ZVP_DEXP_BLEND_SCREEN, 1, s_pv.disp_565);
            s_pv.w = w;
            s_pv.h = h;
            memset(&s_pv.dsc, 0, sizeof(s_pv.dsc));
            s_pv.dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
            s_pv.dsc.header.cf = LV_COLOR_FORMAT_RGB565;
            s_pv.dsc.header.w = (uint32_t)w;
            s_pv.dsc.header.h = (uint32_t)h;
            s_pv.dsc.header.stride = (uint32_t)w * 2u;
            s_pv.dsc.data_size = (uint32_t)(px * 2u);
            s_pv.dsc.data = (const uint8_t *)s_pv.disp_565;
            lv_image_set_src(s_pv.img, &s_pv.dsc);
            lv_obj_set_pos(s_pv.img, (640 - w) / 2, (480 - h) / 2);
            lv_obj_set_size(s_pv.img, w, h);
            lv_obj_invalidate(s_pv.img);
            if (s_pv.lbl_status) zvp_ui_set_label_if_changed(s_pv.lbl_status, "");
        } else if (s_pv.lbl_status) {
            zvp_ui_set_label_if_changed(s_pv.lbl_status,
                                        ZVP_TR("内存不足", "Out of Memory", "Thiếu RAM", "メモリ不足", "หน่วยความจำไม่พอ", "Memori Penuh", "記憶體不足"));
            lv_obj_set_style_text_color(s_pv.lbl_status, ZVP_COLOR_FOCUS_AMBER, 0);
        }
    } else if (s_pv.lbl_status) {
        zvp_ui_set_label_if_changed(s_pv.lbl_status,
                                    ZVP_TR("加载失败", "Load Failed", "Tải lỗi", "読込失敗", "โหลดไม่สำเร็จ", "Gagal Muat", "載入失敗"));
        lv_obj_set_style_text_color(s_pv.lbl_status, ZVP_COLOR_FOCUS_AMBER, 0);
    }
    free(rgb);
    dexp_preview_sync_ui();
}

static void dexp_preview_switch_photo(zvp_runtime_t *rt, int delta)
{
    if (!s_pv.open || !rt || s_pv.photo_cnt <= 1) return;
    int next = (s_pv.idx + delta) % s_pv.photo_cnt;
    if (next < 0) next += s_pv.photo_cnt;
    dexp_preview_load_idx(rt, next);
}

static void dexp_preview_close(void)
{
    if (!s_pv.open) return;
    dexp_preview_free_bufs();
    if (s_pv.modal) {
        lv_obj_delete(s_pv.modal);
    }
    memset(&s_pv, 0, sizeof(s_pv));
}

static void on_pv_back_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    dexp_preview_close();
    if (rt) zvp_ui_refresh(&rt->ui);
}

static void on_pv_stage_touch(lv_event_t *e)
{
    if (!s_pv.open || s_pv.photo_cnt <= 1) return;
    lv_indev_t *indev = lv_indev_active();
    if (!indev) return;
    lv_point_t pt;
    lv_indev_get_point(indev, &pt);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        s_pv.press_x = pt.x;
        s_pv.pressing = true;
    } else if (code == LV_EVENT_RELEASED && s_pv.pressing) {
        s_pv.pressing = false;
        int32_t dx = pt.x - s_pv.press_x;
        if (dx <= -40) {
            dexp_preview_switch_photo(zvp_runtime_get(), 1);  /* 左滑 -> 下一张 */
        } else if (dx >= 40) {
            dexp_preview_switch_photo(zvp_runtime_get(), -1); /* 右滑 -> 上一张 */
        }
    }
}

static void dexp_preview_open(zvp_runtime_t *rt)
{
    if (!rt) return;
    if (s_pv.open) dexp_preview_close();
    memset(&s_pv, 0, sizeof(s_pv));
    s_pv.open = true;
    s_pv.idx = 0;

    s_pv.modal = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(s_pv.modal, 0, 0);
    lv_obj_set_size(s_pv.modal, 640, 480);
    lv_obj_set_style_bg_color(s_pv.modal, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(s_pv.modal, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_pv.modal, 0, 0);
    lv_obj_set_style_radius(s_pv.modal, 0, 0);
    lv_obj_set_style_pad_all(s_pv.modal, 0, 0);
    lv_obj_clear_flag(s_pv.modal, LV_OBJ_FLAG_SCROLLABLE);

    /* 全屏 640x480 纯净看图舞台，支持左右滑动切换 */
    lv_obj_t *stage = lv_obj_create(s_pv.modal);
    lv_obj_set_pos(stage, 0, 0);
    lv_obj_set_size(stage, 640, 480);
    lv_obj_set_style_bg_color(stage, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(stage, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(stage, 0, 0);
    lv_obj_set_style_pad_all(stage, 0, 0);
    lv_obj_clear_flag(stage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(stage, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(stage, on_pv_stage_touch, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(stage, on_pv_stage_touch, LV_EVENT_RELEASED, NULL);
    s_pv.stage = stage;

    s_pv.img = lv_image_create(stage);
    lv_obj_clear_flag(s_pv.img, LV_OBJ_FLAG_CLICKABLE);

    s_pv.lbl_empty = zvp_ui_make_label(stage,
                                       ZVP_TR("暂无双重曝光合成照片，请先拍摄", "No Double Exposure photos yet", "Chưa có ảnh phơi sáng kép", "多重露光の写真がありません", "ยังไม่มีภาพซ้อน", "Belum ada foto eksposur ganda", "暫無雙重曝光合成照片"),
                                       &zvp_font_zh20, ZVP_COLOR_TEXT_SUB);
    lv_obj_center(s_pv.lbl_empty);

    /* 左上角浮层 [ 返回 ] 按钮 */
    lv_obj_t *b_back = lv_button_create(stage);
    lv_obj_set_pos(b_back, 10, 8);
    lv_obj_set_size(b_back, 88, 36);
    lv_obj_set_style_bg_color(b_back, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(b_back, LV_OPA_60, 0);
    lv_obj_set_style_bg_color(b_back, lv_color_hex(0x3A4354), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(b_back, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_opa(b_back, LV_OPA_30, 0);
    lv_obj_set_style_border_width(b_back, 1, 0);
    lv_obj_set_style_radius(b_back, 8, 0);
    lv_obj_set_style_pad_all(b_back, 0, 0);
    lv_obj_add_event_cb(b_back, on_pv_back_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lb = zvp_ui_make_label(b_back,
                                     ZVP_TR("返回", "Back", "Về", "戻る", "กลับ", "Kembali", "返回"),
                                     &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_center(lb);

    /* 右上角浮层文件名与序号徽章 */
    lv_obj_t *badge_bg = lv_obj_create(stage);
    lv_obj_set_pos(badge_bg, 250, 8);
    lv_obj_set_size(badge_bg, 380, 36);
    lv_obj_set_style_bg_color(badge_bg, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(badge_bg, LV_OPA_60, 0);
    lv_obj_set_style_border_width(badge_bg, 0, 0);
    lv_obj_set_style_radius(badge_bg, 8, 0);
    lv_obj_set_style_pad_all(badge_bg, 0, 0);
    lv_obj_clear_flag(badge_bg, LV_OBJ_FLAG_CLICKABLE);
    s_pv.lbl_badge = zvp_ui_make_label(badge_bg,
                                       ZVP_TR("扫描合成照片中...", "Scanning photos...", "Đang quét ảnh...", "写真スキャン中...", "กำลังสแกนภาพ...", "Memindai foto...", "掃描合成照片中..."),
                                       &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_set_pos(s_pv.lbl_badge, 12, 8);
    lv_obj_set_width(s_pv.lbl_badge, 356);
    lv_obj_set_style_text_align(s_pv.lbl_badge, LV_TEXT_ALIGN_RIGHT, 0);
    lv_label_set_long_mode(s_pv.lbl_badge, LV_LABEL_LONG_CLIP);

    s_pv.lbl_status = zvp_ui_make_label(stage, "", &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_set_pos(s_pv.lbl_status, 220, 444);
    lv_obj_set_width(s_pv.lbl_status, 200);
    lv_obj_set_style_text_align(s_pv.lbl_status, LV_TEXT_ALIGN_CENTER, 0);

    /* 扫描 ZVP/DOUBLE/ 下的合成成片（最新排第 1 张） */
    s_pv.photo_cnt = zvp_dexp_list_jpgs(&rt->dexp, s_pv.photo_list, (int)ZVP_DEXP_MAX_LIST_JPGS);
    if (s_pv.photo_cnt > 0) {
        dexp_preview_load_idx(rt, 0);
    } else {
        dexp_preview_sync_ui();
    }
}

static const char *dexp_blend_ui_name(uint8_t mode)
{
    switch ((zvp_dexp_blend_t)mode) {
    case ZVP_DEXP_BLEND_LIGHTEN:
        return ZVP_TR("变亮", "Lighten", "Sáng hơn", "比較(明)", "สว่างกว่า", "Terang", "變亮");
    case ZVP_DEXP_BLEND_AVERAGE:
        return ZVP_TR("平均", "Average", "Trung bình", "平均", "เฉลี่ย", "Rata-rata", "平均");
    case ZVP_DEXP_BLEND_WEIGHTED:
        return ZVP_TR("加权", "Weighted", "Gia trọng", "加重平均", "ถ่วงน้ำหนัก", "Berbobot", "加權");
    case ZVP_DEXP_BLEND_MULTIPLY:
        return ZVP_TR("正片叠底", "Multiply", "Nhân", "乗算", "คูณ", "Kali", "正片疊底");
    case ZVP_DEXP_BLEND_SCREEN:
    default:
        return ZVP_TR("滤色", "Screen", "Màn hình", "スクリーン", "สกรีน", "Layar", "濾色");
    }
}

static const char *dexp_quality_ui_name(uint8_t q)
{
    if ((zvp_dexp_quality_t)q == ZVP_DEXP_QUALITY_HD) {
        return ZVP_TR("高清 (半幅)", "HD (Half-Res)", "Nét (1/2)", "高画質 (1/2)", "HD (ครึ่งขนาด)", "HD (Setengah)", "高畫質 (半幅)");
    }
    return ZVP_TR("标准 (预览图)", "Std (Preview)", "Chuẩn (Xem)", "標準 (プレビュー)", "มาตรฐาน (พรีวิว)", "Std (Pratinjau)", "標準 (預覽圖)");
}

static void dexp_alpha_format_pct(uint8_t pct, char *buf, size_t cap)
{
    if (!buf || cap == 0u) return;
    if (pct == 0u) {
        snprintf(buf, cap, "%s", ZVP_TR("关闭 (0%)", "Off (0%)", "Tắt (0%)", "切 (0%)", "ปิด (0%)", "Mati (0%)", "關閉 (0%)"));
    } else {
        snprintf(buf, cap, "%u%%", (unsigned)pct);
    }
}

static lv_opa_t dexp_alpha_pct_to_lv_opa(uint8_t pct)
{
    if (pct == 0u) return LV_OPA_TRANSP;
    if (pct >= 100u) return LV_OPA_COVER;
    return (lv_opa_t)(((uint32_t)pct * 255u + 50u) / 100u);
}

static void dexp_cycle_config(zvp_runtime_t *rt, uint32_t which, int delta, const char *src)
{
    if (!rt) return;
    if (zvp_dexp_is_active(&rt->dexp)) return;
    zvp_dexp_config_t cfg = rt->dexp.cfg;
    if (which == 0u) {
        int n = (int)ZVP_DEXP_BLEND_COUNT;
        int v = ((int)cfg.blend_mode + delta) % n;
        if (v < 0) v += n;
        cfg.blend_mode = (uint8_t)v;
    } else if (which == 1u) {
        int n = (int)ZVP_DEXP_QUALITY_COUNT;
        int v = ((int)cfg.quality + delta) % n;
        if (v < 0) v += n;
        cfg.quality = (uint8_t)v;
    } else {
        return;
    }
    zvp_dexp_set_config(&rt->dexp, &cfg);
    zvp_runtime_save_prefs();
    zvp_logf("[dexp] %s tile=%u -> blend=%u alpha_pct=%u q=%u",
             src ? src : "?", (unsigned)which,
             (unsigned)cfg.blend_mode, (unsigned)cfg.ghost_alpha_pct, (unsigned)cfg.quality);
    zvp_ui_refresh(&rt->ui);
}

static void dexp_set_alpha_pct(zvp_runtime_t *rt, int pct, bool save_now)
{
    if (!rt) return;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    zvp_dexp_config_t cfg = rt->dexp.cfg;
    cfg.ghost_alpha_pct = (uint8_t)pct;
    zvp_dexp_set_config(&rt->dexp, &cfg);
    if (save_now) {
        zvp_runtime_save_prefs();
        zvp_logf("[dexp] alpha_pct -> %d%%", pct);
    }
    /* 若正处于 ARMED_2，实时刷新取景鬼影透明度 */
    if (rt->dexp.state == ZVP_DEXP_ARMED_2) {
        zvp_ui_sync_overlay(&rt->ui);
    }
    if (s_dexp_sub.rows[2].row) {
        zvp_ui_refresh(&rt->ui);
    }
}

void zvp_ui_dexp_toggle_arm(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    if (zvp_dexp_is_active(&rt->dexp)) {
        (void)zvp_dexp_cancel(&rt->dexp, ZVP_DEXP_ERR_CANCELED);
        zvp_logf("[dexp] disarmed by %s", src ? src : "?");
        zvp_ui_refresh(&rt->ui);
        zvp_ui_sync_overlay(&rt->ui);
        return;
    }
    int rc = zvp_dexp_arm(&rt->dexp, zvp_monotonic_ms());
    if (rc == 0) {
        zvp_logf("[dexp] armed by %s", src ? src : "?");
        rt->input.menu_visible = false;
        zvp_ui_set_visible(&rt->ui, false);
    } else {
        zvp_logf("[dexp] arm refused by %s rc=%d err=%s(%d)",
                 src ? src : "?", rc,
                 zvp_dexp_err_name(rt->dexp.last_err), (int)rt->dexp.last_err);
        zvp_ui_refresh(&rt->ui);
    }
}

static void dexp_rewind_action(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    if (rt->dexp.state != ZVP_DEXP_ARMED_2 && rt->dexp.state != ZVP_DEXP_DECODE_GHOST) {
        return;
    }
    int rc = zvp_dexp_rewind_first(&rt->dexp, zvp_monotonic_ms());
    zvp_logf("[dexp] rewind1 by %s rc=%d", src ? src : "?", rc);
    zvp_ui_refresh(&rt->ui);
    zvp_ui_sync_overlay(&rt->ui);
}

static void on_dexp_back_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt && s_dexp_sub.on_exit) {
        s_dexp_sub.on_exit(&rt->ui);
    }
}

static void on_dexp_sub_press(void *ud)
{
    uint32_t r = (uint32_t)(uintptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || r >= ZVP_DEXP_SUB_ROW_COUNT) return;
    zvp_ui_set_focus_obj(&rt->ui, s_dexp_sub.rows[r].row);
    if (r == 0u) {
        zvp_ui_dexp_toggle_arm(rt, "sub_arm");
    } else if (r == 4u) {
        dexp_preview_open(rt);
    } else if (r == 5u) {
        dexp_rewind_action(rt, "sub_rewind");
    }
}

static void on_dexp_sub_cycle(int delta, void *ud)
{
    uint32_t r = (uint32_t)(uintptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || r < 1u || r > 3u) return;
    zvp_ui_set_focus_obj(&rt->ui, s_dexp_sub.rows[r].row);
    if (r == 1u) {
        dexp_cycle_config(rt, 0u, delta, "sub_cycle");
    } else if (r == 2u) {
        int next = (int)rt->dexp.cfg.ghost_alpha_pct + delta * 10;
        if (next < 0) next = 100;
        else if (next > 100) next = 0;
        dexp_set_alpha_pct(rt, next, true);
    } else if (r == 3u) {
        dexp_cycle_config(rt, 1u, delta, "sub_cycle");
    }
}

static void on_dexp_sub_locked(void *ud)
{
    uint32_t r = (uint32_t)(uintptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || r >= ZVP_DEXP_SUB_ROW_COUNT) return;
    zvp_ui_set_focus_obj(&rt->ui, s_dexp_sub.rows[r].row);
    if (r == 5u) {
        zvp_ui_v2_show_simple_lock(
            &rt->ui,
            ZVP_TR("无底片可重拍", "No Base Shot Yet", "Chưa có ảnh 1", "1枚目が未撮影です", "ยังไม่มีภาพตั้งต้น", "Belum Ada Foto 1", "無底片可重拍"),
            ZVP_TR("仅在拍完第 1 张底片后才可重拍底片。", "Retake Shot 1 is only available after shooting Frame 1.", "Chỉ dùng được sau khi đã chụp ảnh 1.", "1枚目を撮影した後に再撮影できます。", "ใช้ได้หลังจากถ่ายภาพแรกเสร็จแล้วเท่านั้น", "Hanya tersedia setelah mengambil Foto 1.", "僅在拍完第 1 張後可重拍。"),
            ZVP_TR("1. 先打开上方“武装双重曝光”开关。", "1. Arm Double Exposure switch above.", "1. Bật Phơi kép ở trên.", "1. 上の多重露光を有効化してください。", "1. เปิดสวิตช์ภาพซ้อนด้านบน", "1. Aktifkan Eksposur Ganda di atas.", "1. 先開啟上方雙重曝光開關。"),
            ZVP_TR("2. 拍完第 1 张进入叠影后再按此键可重拍。", "2. Capture Frame 1 to enter Ghost preview first.", "2. Chụp ảnh 1 để vào xem trước bóng ma.", "2. 1枚目撮影後にここを押すと撮り直せます。", "2. ถ่ายภาพ 1 เพื่อเข้าโหมดภาพซ้อนก่อน", "2. Ambil foto 1 untuk masuk pratinjau.", "2. 拍完第 1 張後即可重拍。"),
            ZVP_TR("提示: 当前处于未拍摄第 1 张状态。", "Note: Shoot Frame 1 first using the shutter button.", "Lưu ý: Hãy chụp ảnh 1 trước.", "注意: まず1枚目を撮影してください。", "หมายเหตุ: ถ่ายภาพ 1 ด้วยปุ่มชัตเตอร์ก่อน", "Catatan: Potret Foto 1 dulu.", "提示: 請先拍攝第 1 張底片。"));
    } else if (zvp_dexp_is_active(&rt->dexp)) {
        zvp_ui_v2_show_simple_lock(
            &rt->ui,
            ZVP_TR("双重曝光武装中", "Double Exposure Armed", "Phơi kép đang bật", "多重露光待機中", "ภาพซ้อนพร้อมทำงานอยู่", "Eksposur Ganda Siaga", "雙重曝光武裝中"),
            ZVP_TR("武装期间暂锁合成参数更改。", "Parameters are locked while Double Exposure is armed.", "Không thể sửa thông số khi đang bật.", "待機中は設定を変更できません。", "ล็อกค่าขณะเปิดพร้อมถ่ายภาพซ้อน", "Parameter dikunci saat siaga.", "武裝期間暫鎖參數修改。"),
            ZVP_TR("1. 请先关闭上方“武装双重曝光”开关。", "1. Toggle Arm Double Exposure OFF above first.", "1. Tắt Phơi kép ở trên trước.", "1. 上のスイッチをオフにしてください。", "1. ปิดสวิตช์ด้านบนก่อน", "1. Matikan sakelar di atas dulu.", "1. 請先關閉上方開關。"),
            ZVP_TR("2. 修改混合/透明度/画质后再重新武装。", "2. Adjust blend/opacity/quality and re-arm.", "2. Đổi thông số rồi bật lại.", "2. 設定変更後に再有効化してください。", "2. แก้ไขค่าแล้วค่อยเปิดใหม่", "2. Ubah lalu aktifkan lagi.", "2. 修改後重新武裝。"),
            ZVP_TR("提示: 已武装时缓存分配已锁定。", "Note: Overlay buffers are locked while armed.", "Lưu ý: Bộ nhớ đệm đã khóa khi đang bật.", "注意: 待機中はバッファが固定されます。", "หมายเหตุ: บัฟเฟอร์ถูกล็อกขณะเปิดใช้งาน", "Catatan: Buffer dikunci saat siaga.", "提示: 武裝期間緩衝區已鎖定。"));
    } else {
        zvp_ui_v2_show_simple_lock(
            &rt->ui,
            ZVP_TR("无法武装: 互斥模式启用中", "Cannot Arm: Conflict Active", "Xung đột tính năng", "待機不可: 排他機能有効", "เปิดไม่ได้: มีโหมดอื่นเปิดอยู่", "Konflik Aktif", "無法武裝: 互斥模式啟用中"),
            ZVP_TR("当前正使用姿势引导或包围拍摄工具。", "Pose Guide or Bracketing is currently active.", "Pose Guide hoặc Bracketing đang bật.", "ポーズガイドまたはブラケット機能が有効です。", "Pose Guide หรือถ่ายคร่อมเปิดอยู่", "Panduan Pose / Bracket aktif.", "目前正使用姿勢引導或包圍拍攝。"),
            ZVP_TR("1. 先关闭 Display->姿势引导 或 Tools->包围。", "1. Turn OFF Display->Pose Guide or active Bracketing.", "1. Tắt Pose Guide hoặc Bracketing đang bật.", "1. ポーズガイドやブラケットをオフにしてください。", "1. ปิด Pose Guide หรือการถ่ายคร่อมก่อน", "1. Matikan Panduan Pose / Bracket dulu.", "1. 請先關閉姿勢引導或包圍工具。"),
            ZVP_TR("2. 返回本页即可武装双重曝光。", "2. Return here to arm Double Exposure.", "2. Quay lại đây để bật Phơi kép.", "2. その後多重露光を有効化できます。", "2. กลับมาเปิดใช้หน้านี้ได้ทันที", "2. Kembali ke sini untuk mengaktifkan.", "2. 關閉後即可開啟。"),
            ZVP_TR("提示: 双重曝光与姿势引导共用 1.23MB 叠影缓存。", "Note: Shares the 1.23MB full-screen overlay buffer with Pose Guide.", "Lưu ý: Dùng chung bộ nhớ phủ với Pose Guide.", "注意: ポーズガイドと1.23MBバッファを共有します。", "หมายเหตุ: ใช้หน่วยความจำเลเยอร์ร่วมกับ Pose Guide", "Catatan: Berbagi buffer 1.23MB dengan Panduan Pose.", "提示: 與姿勢引導共用疊影緩衝。"));
    }
}

void zvp_ui_dexp_subpage_build(zvp_ui_t *ui, lv_obj_t *parent,
                               void (*on_exit)(zvp_ui_t *ui))
{
    (void)ui;
    memset(&s_dexp_sub, 0, sizeof(s_dexp_sub));
    s_dexp_sub.root = parent;
    s_dexp_sub.on_exit = on_exit;

    (void)zvp_ui_v2_subhead_create(
        parent,
        ZVP_TR("双重曝光", "Double Exposure", "Phơi kép", "多重露光", "ถ่ายภาพซ้อน", "Eksposur Ganda", "雙重曝光"),
        on_dexp_back_clicked, NULL, &s_dexp_sub.btn_back, NULL);

    lv_obj_t *list = zvp_ui_v2_list_create(parent, 0, 45, 640, 304, 6, true);

    zvp_ui_v2_make_subrow(
        list,
        ZVP_TR("武装双重曝光", "Arm Double Exposure", "Bật phơi kép", "多重露光待機", "เปิดภาพซ้อน", "Siagakan Eksposur Ganda", "武裝雙重曝光"),
        ZVP_TR("拍 1 张底片 + 叠影构图拍第 2 张合成", "Shoot 1st base frame, compose & blend 2nd", "Chụp ảnh 1 rồi ghép ảnh 2 trực tiếp", "1枚目撮影後ライブ重ね合わせで2枚目合成", "ถ่ายภาพแรกแล้วซ้อนภาพที่ 2 สดๆ", "Potret foto 1 lalu gabung foto 2", "拍第 1 張後疊影拍攝第 2 張合成"),
        ZVP_UI_SUBROW_SWITCH, true, on_dexp_sub_press, NULL, (void *)(uintptr_t)0u, &s_dexp_sub.rows[0]);

    zvp_ui_v2_make_subrow(
        list,
        ZVP_TR("混合模式", "Blend Mode", "Chế độ trộn", "合成モード", "โหมดผสาน", "Mode Campur", "混合模式"),
        NULL, ZVP_UI_SUBROW_CYCLE, true, NULL, on_dexp_sub_cycle, (void *)(uintptr_t)1u, &s_dexp_sub.rows[1]);

    zvp_ui_v2_make_subrow(
        list,
        ZVP_TR("鬼影透明度", "Ghost Opacity", "Độ mờ bóng ma", "ガイド透過度", "ความทึบภาพเงา", "Opasitas Bayangan", "鬼影透明度"),
        NULL, ZVP_UI_SUBROW_CYCLE, true, NULL, on_dexp_sub_cycle, (void *)(uintptr_t)2u, &s_dexp_sub.rows[2]);

    zvp_ui_v2_make_subrow(
        list,
        ZVP_TR("输出画质", "Output Quality", "Chất lượng xuất", "出力画質", "คุณภาพไฟล์", "Kualitas Output", "輸出畫質"),
        NULL, ZVP_UI_SUBROW_CYCLE, true, NULL, on_dexp_sub_cycle, (void *)(uintptr_t)3u, &s_dexp_sub.rows[3]);

    zvp_ui_v2_make_subrow(
        list,
        ZVP_TR("查看合成照片", "View Blended", "Xem ảnh ghép", "合成写真を見る", "ดูภาพซ้อน", "Lihat Gabungan", "檢視合成照片"),
        NULL, ZVP_UI_SUBROW_ACTION, true, on_dexp_sub_press, NULL, (void *)(uintptr_t)4u, &s_dexp_sub.rows[4]);

    zvp_ui_v2_make_subrow(
        list,
        ZVP_TR("重拍第 1 张", "Retake Shot 1", "Chụp lại ảnh 1", "1枚目を撮り直す", "ถ่ายภาพ 1 ใหม่", "Ulang Foto 1", "重拍第 1 張"),
        NULL, ZVP_UI_SUBROW_ACTION, true, on_dexp_sub_press, NULL, (void *)(uintptr_t)5u, &s_dexp_sub.rows[5]);

    for (int i = 0; i < ZVP_DEXP_SUB_ROW_COUNT; ++i) {
        s_dexp_sub.rows[i].on_locked = on_dexp_sub_locked;
    }

    s_dexp_sub.status_box = zvp_ui_v2_make_sub_status(parent, &s_dexp_sub.status_lbl);
}

void zvp_ui_dexp_subpage_refresh(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    (void)ui;
    if (!rt || !s_dexp_sub.rows[0].row) return;
    const zvp_dexp_ctx_t *dx = &rt->dexp;
    bool active = zvp_dexp_is_active(dx);
    bool fb_running = false;
    bool fbrk_active = false;
    bool pose_active = false;
#if ZVP_FEAT_FOCUS_BRACKET
    fb_running = zvp_fb_is_running(&rt->fb);
#endif
#if ZVP_FEAT_FILM_BRACKET
    fbrk_active = zvp_fbrk_is_active(&rt->fbrk);
#endif
#if ZVP_FEAT_POSE_GUIDE
    pose_active = zvp_pose_is_active(&rt->pose);
#endif
    bool lock_arm = !active && (fb_running || fbrk_active || pose_active);

    zvp_ui_v2_subrow_set(&s_dexp_sub.rows[0], active, lock_arm, NULL, ZVP_UI_TONE_GREEN,
                         (!active && pose_active) ? ZVP_TR("已锁定: 姿势引导启用中", "Locked: Pose Guide active", "Khoa: Pose Guide dang bat", "ロック中: ポーズガイド有効", "ล็อก: ไกด์ท่าโพสเปิดอยู่", "Terkunci: Panduan Pose aktif", "已鎖定: 姿勢引導啟用中")
                         : (!active && (fb_running || fbrk_active)) ? ZVP_TR("已锁定: 包围拍摄启用中", "Locked: Bracketing active", "Khoa: Bracketing dang bat", "ロック中: ブラケット有効", "ล็อก: ถ่ายคร่อมเปิดอยู่", "Terkunci: Bracket aktif", "已鎖定: 包圍拍攝啟用中")
                         : NULL);

    char ab[32];
    dexp_alpha_format_pct(dx->cfg.ghost_alpha_pct, ab, sizeof(ab));
    zvp_ui_v2_subrow_set(&s_dexp_sub.rows[1], false, active, dexp_blend_ui_name(dx->cfg.blend_mode),
                         ZVP_UI_TONE_AMBER, NULL);
    zvp_ui_v2_subrow_set(&s_dexp_sub.rows[2], false, active, ab,
                         ZVP_UI_TONE_AMBER, NULL);
    zvp_ui_v2_subrow_set(&s_dexp_sub.rows[3], false, active, dexp_quality_ui_name(dx->cfg.quality),
                         ZVP_UI_TONE_NEUTRAL, NULL);
    zvp_ui_v2_subrow_set(&s_dexp_sub.rows[4], false, false,
                         ZVP_TR("预览", "Preview", "Xem", "プレビュー", "พรีวิว", "Pratinjau", "預覽"),
                         ZVP_UI_TONE_GREEN, NULL);

    bool can_retake = (dx->state == ZVP_DEXP_ARMED_2 || dx->state == ZVP_DEXP_DECODE_GHOST);
    zvp_ui_v2_subrow_set(&s_dexp_sub.rows[5], false, !can_retake,
                         can_retake ? ZVP_TR("重拍 1", "Retake 1", "Chụp 1", "再撮 1", "ถ่าย 1 ใหม่", "Ulang 1", "重拍 1")
                                    : ZVP_TR("无底片", "No Shot 1", "Chưa có 1", "1枚目なし", "ยังไม่มี 1", "Kosong", "無底片"),
                         can_retake ? ZVP_UI_TONE_AMBER : ZVP_UI_TONE_NEUTRAL, NULL);

    if (s_dexp_sub.status_box && s_dexp_sub.status_lbl) {
        char sb[160];
        zvp_ui_tone_t tone = ZVP_UI_TONE_NEUTRAL;
        if (active) {
            snprintf(sb, sizeof(sb), "%s",
                     ZVP_TR("已武装：拍第 1 张后可切滤镜再拍第 2 张",
                            "Armed: shoot 1st, switch filter, shoot 2nd",
                            "Đã bật: chụp ảnh 1, đổi lọc, chụp ảnh 2",
                            "待機中: 1枚目撮影後にフィルタ切替可",
                            "พร้อม: ถ่ายใบ 1 เปลี่ยนฟิลเตอร์ แล้วถ่ายใบ 2", "Siaga: foto 1, ganti filter, foto 2", "已武裝：拍第 1 張後可切濾鏡再拍第 2 張"));
            tone = ZVP_UI_TONE_GREEN;
        } else if (dx->toast_msg[0] && dx->toast_until_ms != 0u) {
            snprintf(sb, sizeof(sb), "%s", dx->toast_msg);
            tone = (dx->last_err == ZVP_DEXP_ERR_NONE) ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_AMBER;
        } else if (lock_arm) {
            snprintf(sb, sizeof(sb), "%s",
                     pose_active ? ZVP_TR("姿势引导开启中，双重曝光已锁定", "Pose Guide active; Double Exposure locked", "Khoa: Pose Guide dang bat", "ポーズガイド有効中はロック", "ล็อกระหว่างเปิดไกด์ท่าโพส", "Panduan Pose aktif; terkunci", "姿勢引導開啟中，已鎖定")
                                 : ZVP_TR("包围拍摄运行中，双重曝光已锁定", "Bracketing active; Double Exposure locked", "Khoa: Bracketing dang bat", "ブラケット有効中はロック", "ล็อกระหว่างถ่ายคร่อม", "Bracket aktif; terkunci", "包圍拍攝執行中，已鎖定"));
            tone = ZVP_UI_TONE_AMBER;
        } else if (dx->last_err == ZVP_DEXP_ERR_IN_PLAYBACK || dx->last_err == ZVP_DEXP_ERR_RECORDING) {
            snprintf(sb, sizeof(sb), "%s",
                     ZVP_TR("当前处于回放/录像状态，无法开启",
                            "Playback/recording active, cannot arm",
                            "Đang phát lại/quay, không thể bật",
                            "再生/録画中は開始できません",
                            "ไม่สามารถเปิดขณะดูภาพหรืออัดวิดีโอ", "Mode putar/rekam aktif, tidak bisa siaga", "當前處於重播/錄影狀態，無法開啟"));
            tone = ZVP_UI_TONE_AMBER;
        } else {
            snprintf(sb, sizeof(sb), "%s",
                     ZVP_TR("第 1 张硬件滤镜直出，第 2 张可切滤镜实时叠加",
                            "Shot 1 uses hardware filter; switch filter before shot 2",
                            "Ảnh 1 qua lọc phần cứng; đổi lọc trước ảnh 2",
                            "1枚目はHWフィルタ直出し、2枚目で切替合成",
                            "ใบ 1 ใช้ฟิลเตอร์จริง ใบ 2 สลับฟิลเตอร์ซ้อนได้", "Foto 1 pakai filter; ganti filter sebelum foto 2", "第 1 張硬體濾鏡直出，第 2 張可切濾鏡疊加"));
        }
        zvp_ui_v2_set_sub_status(s_dexp_sub.status_box, s_dexp_sub.status_lbl, sb, tone);
    }
    if (s_pv.open) {
        dexp_preview_sync_ui();
    }
}

lv_obj_t *zvp_ui_dexp_subpage_initial_focus(void)
{
    return s_dexp_sub.rows[0].row ? s_dexp_sub.rows[0].row : s_dexp_sub.btn_back;
}

bool zvp_ui_dexp_subpage_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    if (!ui || !s_dexp_sub.rows[0].row) return false;
    if (s_pv.open) {
        if (act_mask & (ZVP_ACT_CLOSE_MENU | ZVP_ACT_NAV_ENTER)) {
            dexp_preview_close();
            zvp_ui_refresh(ui);
            return true;
        }
        if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_DIAL_PREV | ZVP_ACT_NAV_UP)) {
            if (rt && s_pv.photo_cnt > 1) dexp_preview_switch_photo(rt, -1);
            else { dexp_preview_close(); zvp_ui_refresh(ui); }
            return true;
        }
        if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT | ZVP_ACT_NAV_DOWN)) {
            if (rt && s_pv.photo_cnt > 1) dexp_preview_switch_photo(rt, 1);
            return true;
        }
        return true;
    }
    return zvp_ui_v2_sub_on_key(ui, s_dexp_sub.btn_back, s_dexp_sub.rows, ZVP_DEXP_SUB_ROW_COUNT,
                                act_mask, s_dexp_sub.on_exit);
}

/* ============================================================================
 * 取景态半透明鬼影图层（LVGL ARGB8888 图像，随统一 rot180 blit 自动镜像）
 * ========================================================================== */

void zvp_ui_dexp_ghost_build(zvp_ui_t *ui, lv_obj_t *scr)
{
    (void)ui;
    memset(&s_dexp_ghost, 0, sizeof(s_dexp_ghost));
    if (!scr) return;
    s_dexp_ghost.img = lv_image_create(scr);
    lv_obj_set_pos(s_dexp_ghost.img, 0, 0);
    lv_obj_set_size(s_dexp_ghost.img, ZVP_SCREEN_WIDTH, ZVP_SCREEN_HEIGHT);
    lv_obj_set_style_bg_opa(s_dexp_ghost.img, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_dexp_ghost.img, 0, 0);
    lv_obj_set_style_pad_all(s_dexp_ghost.img, 0, 0);
    lv_obj_clear_flag(s_dexp_ghost.img, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_image_set_inner_align(s_dexp_ghost.img, LV_IMAGE_ALIGN_TOP_LEFT);
    /* 鬼影必须位于构图遮罩/HUD/调色盘/抽屉/菜单之下 */
    lv_obj_move_background(s_dexp_ghost.img);
    lv_obj_add_flag(s_dexp_ghost.img, LV_OBJ_FLAG_HIDDEN);
}

void zvp_ui_dexp_ghost_detach(void)
{
    if (!s_dexp_ghost.img) return;
    if (s_dexp_ghost.src_attached) {
        lv_image_set_src(s_dexp_ghost.img, NULL);
        s_dexp_ghost.src_attached = false;
        s_dexp_ghost.shown_generation = 0u;
        s_dexp_ghost.shown_alpha = 0xFFu;
    }
    memset(&s_dexp_ghost.dsc, 0, sizeof(s_dexp_ghost.dsc));
    lv_obj_add_flag(s_dexp_ghost.img, LV_OBJ_FLAG_HIDDEN);
}

void zvp_ui_dexp_ghost_sync(zvp_ui_t *ui, bool show_ghost)
{
    (void)ui;
    if (!s_dexp_ghost.img) return;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_dexp_ctx_t *dx = &rt->dexp;
    bool can_show = show_ghost && zvp_dexp_ghost_visible(dx) &&
                    dx->ghost_buf != NULL && dx->ghost_w > 0u && dx->ghost_h > 0u;
    if (!can_show) {
        zvp_ui_dexp_ghost_detach();
        return;
    }
    if (!s_dexp_ghost.src_attached || s_dexp_ghost.shown_generation != dx->ghost_generation) {
        memset(&s_dexp_ghost.dsc, 0, sizeof(s_dexp_ghost.dsc));
        s_dexp_ghost.dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
        s_dexp_ghost.dsc.header.cf = LV_COLOR_FORMAT_RGB565;
        s_dexp_ghost.dsc.header.w = dx->ghost_w;
        s_dexp_ghost.dsc.header.h = dx->ghost_h;
        s_dexp_ghost.dsc.header.stride = (uint32_t)dx->ghost_w * 2u;
        s_dexp_ghost.dsc.data_size = (uint32_t)dx->ghost_w * (uint32_t)dx->ghost_h * 2u;
        s_dexp_ghost.dsc.data = (const uint8_t *)dx->ghost_buf;
        lv_obj_set_pos(s_dexp_ghost.img, dx->ghost_x, dx->ghost_y);
        lv_obj_set_size(s_dexp_ghost.img, dx->ghost_w, dx->ghost_h);
        lv_image_set_src(s_dexp_ghost.img, &s_dexp_ghost.dsc);
        s_dexp_ghost.src_attached = true;
        s_dexp_ghost.shown_generation = dx->ghost_generation;
        s_dexp_ghost.shown_alpha = 0xFFu;
        lv_obj_invalidate(s_dexp_ghost.img);
    }
    if (s_dexp_ghost.shown_alpha != dx->cfg.ghost_alpha_pct) {
        lv_obj_set_style_image_opa(s_dexp_ghost.img, dexp_alpha_pct_to_lv_opa(dx->cfg.ghost_alpha_pct), 0);
        s_dexp_ghost.shown_alpha = dx->cfg.ghost_alpha_pct;
        lv_obj_invalidate(s_dexp_ghost.img);
    }
    lv_obj_clear_flag(s_dexp_ghost.img, LV_OBJ_FLAG_HIDDEN);
}

/* ============================================================================
 * 顶部 B1 状态胶囊（双曝 1/2 · 滤色 + [重拍1] + [退出]）
 * ========================================================================== */

static void on_dexp_hud_rewind_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    dexp_rewind_action(rt, "hud_rewind");
}

static void on_dexp_hud_exit_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    if (zvp_dexp_is_active(&rt->dexp)) {
        (void)zvp_dexp_cancel(&rt->dexp, ZVP_DEXP_ERR_CANCELED);
        zvp_logf("[dexp] hud exit clicked");
        zvp_ui_refresh(&rt->ui);
        zvp_ui_sync_overlay(&rt->ui);
    }
}

void zvp_ui_dexp_hud_build(zvp_ui_t *ui, lv_obj_t *scr)
{
    (void)ui;
    memset(&s_dexp_hud, 0, sizeof(s_dexp_hud));
    if (!scr) return;

    s_dexp_hud.win = lv_obj_create(scr);
    lv_obj_set_pos(s_dexp_hud.win, ZVP_DEXP_HUD_X, ZVP_DEXP_HUD_Y);
    lv_obj_set_size(s_dexp_hud.win, ZVP_DEXP_HUD_W, ZVP_DEXP_HUD_H);
    lv_obj_set_style_bg_color(s_dexp_hud.win, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(s_dexp_hud.win, ZVP_UI_OPA_B1_DEEP, 0);
    lv_obj_set_style_border_width(s_dexp_hud.win, 1, 0);
    lv_obj_set_style_border_color(s_dexp_hud.win, ZVP_COLOR_WHITE, 0);
    lv_obj_set_style_border_opa(s_dexp_hud.win, ZVP_UI_OPA_B1_DIVIDER, 0);
    lv_obj_set_style_radius(s_dexp_hud.win, 0, 0);
    lv_obj_set_style_shadow_width(s_dexp_hud.win, 0, 0);
    lv_obj_set_style_pad_all(s_dexp_hud.win, 0, 0);
    lv_obj_clear_flag(s_dexp_hud.win, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_dexp_hud.win, LV_OBJ_FLAG_CLICKABLE);

    s_dexp_hud.lbl_progress = zvp_ui_make_label(s_dexp_hud.win, "", &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_set_pos(s_dexp_hud.lbl_progress, 10, 9);
    lv_obj_set_width(s_dexp_hud.lbl_progress, 188);
    lv_label_set_long_mode(s_dexp_hud.lbl_progress, LV_LABEL_LONG_CLIP);

    (void)zvp_ui_make_divider(s_dexp_hud.win, 202, 6, 1, 30, ZVP_UI_OPA_B1_DIVIDER);

    s_dexp_hud.btn_rewind = lv_button_create(s_dexp_hud.win);
    lv_obj_set_pos(s_dexp_hud.btn_rewind, 204, 1);
    lv_obj_set_size(s_dexp_hud.btn_rewind, 94, 40);
    zvp_ui_style_frameless_item(s_dexp_hud.btn_rewind);
    lv_obj_add_event_cb(s_dexp_hud.btn_rewind, on_dexp_hud_rewind_clicked, LV_EVENT_CLICKED, NULL);
    s_dexp_hud.lbl_rewind = zvp_ui_make_label(s_dexp_hud.btn_rewind,
                                               ZVP_TR("重拍1", "Retake1", "Lại 1", "再撮1", "ถ่ายใหม่1", "Ulang 1", "重拍1"),
                                               &zvp_font_zh18, ZVP_COLOR_FOCUS_AMBER);
    lv_obj_center(s_dexp_hud.lbl_rewind);

    s_dexp_hud.btn_exit = lv_button_create(s_dexp_hud.win);
    lv_obj_set_pos(s_dexp_hud.btn_exit, 300, 1);
    lv_obj_set_size(s_dexp_hud.btn_exit, 98, 40);
    zvp_ui_style_frameless_item(s_dexp_hud.btn_exit);
    lv_obj_add_event_cb(s_dexp_hud.btn_exit, on_dexp_hud_exit_clicked, LV_EVENT_CLICKED, NULL);
    s_dexp_hud.lbl_exit = zvp_ui_make_label(s_dexp_hud.btn_exit,
                                            ZVP_TR("退出(OK)", "Exit(OK)", "Thoát", "終了(OK)", "ออก(OK)", "Keluar(OK)", "退出(OK)"),
                                            &zvp_font_zh18, ZVP_COLOR_DANGER_RED);
    lv_obj_center(s_dexp_hud.lbl_exit);

    lv_obj_add_flag(s_dexp_hud.win, LV_OBJ_FLAG_HIDDEN);
}

void zvp_ui_dexp_hud_refresh(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    (void)ui;
    if (!rt || !s_dexp_hud.lbl_progress) return;
    const zvp_dexp_ctx_t *dx = &rt->dexp;
    char pbuf[160];
    if (dx->toast_until_ms != 0u && dx->toast_msg[0] != '\0') {
        /* 合成完成文件名+耗时 / RAW 无 JPG 提示优先占据 HUD 文案栏 */
        snprintf(pbuf, sizeof(pbuf), "%s", dx->toast_msg);
    } else if (dx->state == ZVP_DEXP_BLENDING) {
        snprintf(pbuf, sizeof(pbuf), "%s", ZVP_TR("合成中...", "Blending...", "Đang ghép...", "合成中...", "กำลังผสาน...", "Menggabung...", "合成中..."));
    } else if (dx->state == ZVP_DEXP_DECODE_GHOST) {
        snprintf(pbuf, sizeof(pbuf), "%s",
                 ZVP_TR("重曝 · 提取鬼影", "2x · Ghost...", "Kép · Đọc...", "多重 · ガイド作成", "ซ้อน · อ่านเงา", "2x · Bayangan...", "重曝 · 提取鬼影"));
    } else if (dx->state == ZVP_DEXP_ARMED_1) {
        snprintf(pbuf, sizeof(pbuf), ZVP_TR("重曝 待拍1 · %s", "2x Ready1 · %s", "Kép Chờ1 · %s", "多重 1枚目待機 · %s", "ซ้อน รอใบ 1 · %s", "2x Siap 1 · %s", "重曝 待拍1 · %s"),
                 dexp_blend_ui_name(dx->cfg.blend_mode));
    } else {
        snprintf(pbuf, sizeof(pbuf), ZVP_TR("重曝 待拍2 · %s", "2x Ready2 · %s", "Kép Chờ2 · %s", "多重 2枚目待機 · %s", "ซ้อน รอใบ 2 · %s", "2x Siap 2 · %s", "重曝 待拍2 · %s"),
                 dexp_blend_ui_name(dx->cfg.blend_mode));
    }
    zvp_ui_set_label_if_changed(s_dexp_hud.lbl_progress, pbuf);
    bool can_rewind = (dx->state == ZVP_DEXP_ARMED_2 || dx->state == ZVP_DEXP_DECODE_GHOST);
    zvp_ui_set_hidden_if_changed(s_dexp_hud.btn_rewind, !can_rewind);
    if (s_dexp_hud.btn_rewind && s_dexp_hud.lbl_progress) {
        lv_obj_set_width(s_dexp_hud.lbl_progress, can_rewind ? 188 : 284);
    }
}

void zvp_ui_dexp_hud_sync(zvp_ui_t *ui, bool show_hud)
{
    (void)ui;
    if (!s_dexp_hud.win) return;
    if (show_hud) {
        zvp_ui_dexp_hud_refresh(ui, zvp_runtime_get());
        lv_obj_clear_flag(s_dexp_hud.win, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_dexp_hud.win, LV_OBJ_FLAG_HIDDEN);
    }
}

bool zvp_ui_dexp_hud_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    (void)ui;
    if (!rt || !(act_mask & ZVP_ACT_NAV_ENTER)) return false;
    if (zvp_dexp_is_active(&rt->dexp)) {
        (void)zvp_dexp_cancel(&rt->dexp, ZVP_DEXP_ERR_CANCELED);
        zvp_logf("[dexp] hud exit by OK key");
        zvp_ui_refresh(&rt->ui);
        zvp_ui_sync_overlay(&rt->ui);
        return true;
    }
    return false;
}

void zvp_ui_dexp_format_summary(const zvp_runtime_t *rt, char *buf, size_t cap, bool *out_active)
{
    if (!rt || !buf || cap == 0u) return;
    const zvp_dexp_ctx_t *dx = &rt->dexp;
    bool active = zvp_dexp_is_active(dx);
    if (out_active) *out_active = active;
    char ab[16];
    if (dx->cfg.ghost_alpha_pct == 0u) snprintf(ab, sizeof(ab), "%s", ZVP_TR("关", "Off", "Tắt", "切", "ปิด", "Mati", "關"));
    else snprintf(ab, sizeof(ab), "%u%%", (unsigned)dx->cfg.ghost_alpha_pct);
    if (active) {
        snprintf(buf, cap, ZVP_TR("已武装 · %s · %s",
                                  "Armed · %s · %s",
                                  "Đã bật · %s · %s",
                                  "待機中 · %s · %s",
                                  "พร้อม · %s · %s", "Siaga · %s · %s", "已武裝 · %s · %s"),
                 dexp_blend_ui_name(dx->cfg.blend_mode), ab);
    } else {
        snprintf(buf, cap, ZVP_TR("未启用 · %s · %s",
                                  "Idle · %s · %s",
                                  "Tắt · %s · %s",
                                  "停止 · %s · %s",
                                  "ปิด · %s · %s", "Nonaktif · %s · %s", "未啟用 · %s · %s"),
                 dexp_blend_ui_name(dx->cfg.blend_mode), ab);
    }
}

void zvp_ui_dexp_reset_state(void)
{
    dexp_preview_close();
}

#endif /* ZVP_FEAT_DOUBLE_EXP */
