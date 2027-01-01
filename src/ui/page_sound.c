#include "zvp_ui_internal.h"
#include <errno.h>
#if ZVP_FEAT_FOCUS_BRACKET
#include "zvp_focus_bracket.h"
#endif
#if ZVP_FEAT_LIVE_PHOTO
#include "../hal/zvp_hal.h"
#endif

typedef enum {
    ZVP_TOOL_SUB_MAIN = 0,
#if ZVP_FEAT_ZOOM_LEVER
    ZVP_TOOL_SUB_AB_ZOOM,
#endif
#if ZVP_FEAT_RACK_FOCUS
    ZVP_TOOL_SUB_AB_FOCUS,
#endif
#if ZVP_FEAT_FOCUS_BRACKET
    ZVP_TOOL_SUB_FB_CFG,
#endif
#if ZVP_FEAT_FILM_BRACKET
    ZVP_TOOL_SUB_FBRK_CFG,
#endif
#if ZVP_FEAT_DOUBLE_EXP
    ZVP_TOOL_SUB_DEXP_CFG,
#endif
#if ZVP_FEAT_SOUND
    ZVP_TOOL_SUB_SOUND,
#endif
#if ZVP_FEAT_LIVE_PHOTO
    ZVP_TOOL_SUB_LIVE,
#endif
#if ZVP_FEAT_FILE_SHARE
    ZVP_TOOL_SUB_SHARE,
#endif
} zvp_tool_sub_t;

typedef enum {
    ZVP_TOOL_KIND_AB_ZOOM = 0,
    ZVP_TOOL_KIND_AB_FOCUS,
    ZVP_TOOL_KIND_FOCUS_BRACKET,
    ZVP_TOOL_KIND_FILM_BRACKET,
    ZVP_TOOL_KIND_DOUBLE_EXP,
    ZVP_TOOL_KIND_LIVE_PHOTO,
    ZVP_TOOL_KIND_SOUND,
    ZVP_TOOL_KIND_SHARE,
} zvp_tool_row_kind_t;

#define ZVP_TOOL_MAX_MAIN_ROWS 8

typedef struct zvp_tools_ui_ctx {
    lv_obj_t            *page;
    zvp_tool_sub_t       submode;
    lv_obj_t            *main_list;
    zvp_ui_v2_row_t      main_rows[ZVP_TOOL_MAX_MAIN_ROWS];
    zvp_tool_row_kind_t  main_kinds[ZVP_TOOL_MAX_MAIN_ROWS];
    int                  main_count;
    lv_obj_t            *last_main_focus;

#if ZVP_FEAT_ZOOM_LEVER
    lv_obj_t           *sub_abz;
    lv_obj_t           *btn_abz_back;
    zvp_ui_v2_subrow_t  abz_rows[6];
    lv_obj_t           *abz_status_box;
    lv_obj_t           *abz_status_lbl;

#endif
#if ZVP_FEAT_RACK_FOCUS
    lv_obj_t           *sub_rack;
    lv_obj_t           *btn_rack_back;
    zvp_ui_v2_subrow_t  rack_rows[5];
    lv_obj_t           *rack_status_box;
    lv_obj_t           *rack_status_lbl;
#endif

#if ZVP_FEAT_FOCUS_BRACKET
    lv_obj_t *sub_fb;
#endif
#if ZVP_FEAT_FILM_BRACKET
    lv_obj_t *sub_fbrk;
#endif
#if ZVP_FEAT_DOUBLE_EXP
    lv_obj_t *sub_dexp;
#endif
#if ZVP_FEAT_SOUND
    lv_obj_t           *sub_snd;
    lv_obj_t           *btn_snd_back;
    zvp_ui_v2_subrow_t  snd_rows[4];
    lv_obj_t           *snd_status_box;
    lv_obj_t           *snd_status_lbl;
#if ZVP_FEAT_LIVE_PHOTO
    lv_obj_t           *sub_live;
    lv_obj_t           *btn_live_back;
    zvp_ui_v2_subrow_t  live_rows[3];
    lv_obj_t           *live_status_box;
    lv_obj_t           *live_status_lbl;
#endif
#endif
} zvp_tools_ui_ctx_t;

static zvp_tools_ui_ctx_t s_tools;

/* ============================================================================
 * 对外导出接口（供左上角快门音浮窗 overlay_mini_shutter.c 调用）
 * ========================================================================== */
#if ZVP_FEAT_SOUND

void zvp_ui_sound_trigger_step(int delta, const char *src)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    if (delta < 0) {
        zvp_sound_prev(&rt->sound);
    } else {
        zvp_sound_next(&rt->sound);
    }
    if (rt->shutter_sound_enabled) {
        (void)zvp_sound_prepare_current(&rt->sound);
    }
    zvp_runtime_save_prefs();
    zvp_logf("ui sound_step(%s) -> %s", src ? src : "?",
             rt->sound.selected_name[0] ? rt->sound.selected_name : "default");
    zvp_ui_refresh(&rt->ui);
}

void zvp_ui_sound_trigger_play(const char *src)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    bool ok = zvp_sound_play(&rt->sound, zvp_monotonic_ms());
    zvp_logf("ui sound_play(%s) -> ok=%d name=%s err=%d",
             src ? src : "?", ok ? 1 : 0,
             rt->sound.selected_name[0] ? rt->sound.selected_name : "default",
             (int)rt->sound.last_error);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_shutter_sound_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    rt->shutter_sound_enabled = !rt->shutter_sound_enabled;
    if (rt->shutter_sound_enabled) {
        (void)zvp_sound_prepare_current(&rt->sound);
    }
    zvp_runtime_save_prefs();
    zvp_logf("ui shutter_sound -> %d src=%s", rt->shutter_sound_enabled ? 1 : 0, src ? src : "?");
    zvp_ui_refresh(&rt->ui);
}

static void trigger_mini_widget_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    rt->mini_widget_enabled = !rt->mini_widget_enabled;
    zvp_runtime_save_prefs();
    zvp_logf("ui mini_widget -> %d src=%s", rt->mini_widget_enabled ? 1 : 0, src ? src : "?");
    zvp_ui_refresh(&rt->ui);
}
#endif /* ZVP_FEAT_SOUND */

/* ============================================================================
 * 子页切换与 A-B 动作回调
 * ========================================================================== */

#if ZVP_FEAT_ZOOM_LEVER
static void trigger_rack_hud_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    rt->rack_hud_visible = !rt->rack_hud_visible;
    if (rt->rack_hud_visible) {
        rt->abz_hud_visible = false;
    }
    zvp_logf("[rack] hud(%s) -> %d", src ? src : "?", rt->rack_hud_visible ? 1 : 0);
    if (rt->rack_hud_visible) {
        rt->input.menu_visible = false;
        zvp_ui_set_visible(&rt->ui, false);
    } else {
        zvp_ui_refresh(&rt->ui);
        zvp_ui_sync_overlay(&rt->ui);
    }
}

static void trigger_abz_hud_toggle(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    rt->abz_hud_visible = !rt->abz_hud_visible;
    if (rt->abz_hud_visible) {
        rt->rack_hud_visible = false;
    }
    zvp_logf("[abz] hud(%s) -> %d", src ? src : "?", rt->abz_hud_visible ? 1 : 0);
    if (rt->abz_hud_visible) {
        rt->input.menu_visible = false;
        zvp_ui_set_visible(&rt->ui, false);
    } else {
        zvp_ui_refresh(&rt->ui);
        zvp_ui_sync_overlay(&rt->ui);
    }
}
#endif

static lv_obj_t *tools_initial_focus(void)
{
#if ZVP_FEAT_ZOOM_LEVER
    if (s_tools.submode == ZVP_TOOL_SUB_AB_ZOOM) {
        return s_tools.abz_rows[0].row ? s_tools.abz_rows[0].row : s_tools.btn_abz_back;
    }
    if (s_tools.submode == ZVP_TOOL_SUB_AB_FOCUS) {
        return s_tools.rack_rows[0].row ? s_tools.rack_rows[0].row : s_tools.btn_rack_back;
    }
#endif
#if ZVP_FEAT_FOCUS_BRACKET
    if (s_tools.submode == ZVP_TOOL_SUB_FB_CFG) return zvp_ui_fb_subpage_initial_focus();
#endif
#if ZVP_FEAT_FILM_BRACKET
    if (s_tools.submode == ZVP_TOOL_SUB_FBRK_CFG) return zvp_ui_fbrk_subpage_initial_focus();
#endif
#if ZVP_FEAT_DOUBLE_EXP
    if (s_tools.submode == ZVP_TOOL_SUB_DEXP_CFG) return zvp_ui_dexp_subpage_initial_focus();
#endif
#if ZVP_FEAT_SOUND
    if (s_tools.submode == ZVP_TOOL_SUB_SOUND) {
        return s_tools.snd_rows[0].row ? s_tools.snd_rows[0].row : s_tools.btn_snd_back;
    }
#endif
#if ZVP_FEAT_LIVE_PHOTO
    if (s_tools.submode == ZVP_TOOL_SUB_LIVE) return s_tools.live_rows[0].row ? s_tools.live_rows[0].row : s_tools.btn_live_back;
#endif
#if ZVP_FEAT_FILE_SHARE
    if (s_tools.submode == ZVP_TOOL_SUB_SHARE) return zvp_ui_share_subpage_initial_focus();
#endif
    if (s_tools.last_main_focus) return s_tools.last_main_focus;
    return (s_tools.main_count > 0) ? s_tools.main_rows[0].row : NULL;
}

static void tools_enter_subpage(zvp_ui_t *ui, zvp_tool_sub_t sub)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    s_tools.submode = sub;
    if (s_tools.main_list) {
        if (sub == ZVP_TOOL_SUB_MAIN) lv_obj_clear_flag(s_tools.main_list, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_tools.main_list, LV_OBJ_FLAG_HIDDEN);
    }
#if ZVP_FEAT_ZOOM_LEVER
    if (s_tools.sub_abz) {
        if (sub == ZVP_TOOL_SUB_AB_ZOOM) lv_obj_clear_flag(s_tools.sub_abz, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_tools.sub_abz, LV_OBJ_FLAG_HIDDEN);
    }
#endif
#if ZVP_FEAT_RACK_FOCUS
    if (s_tools.sub_rack) {
        if (sub == ZVP_TOOL_SUB_AB_FOCUS) lv_obj_clear_flag(s_tools.sub_rack, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_tools.sub_rack, LV_OBJ_FLAG_HIDDEN);
    }
#endif
#if ZVP_FEAT_LIVE_PHOTO
    if (s_tools.sub_live) {
        if (sub == ZVP_TOOL_SUB_LIVE) lv_obj_clear_flag(s_tools.sub_live, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_tools.sub_live, LV_OBJ_FLAG_HIDDEN);
    }
#endif
#if ZVP_FEAT_FOCUS_BRACKET
    if (s_tools.sub_fb) {
        if (sub == ZVP_TOOL_SUB_FB_CFG) lv_obj_clear_flag(s_tools.sub_fb, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_tools.sub_fb, LV_OBJ_FLAG_HIDDEN);
    }
#endif
#if ZVP_FEAT_FILM_BRACKET
    if (s_tools.sub_fbrk) {
        if (sub == ZVP_TOOL_SUB_FBRK_CFG) lv_obj_clear_flag(s_tools.sub_fbrk, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_tools.sub_fbrk, LV_OBJ_FLAG_HIDDEN);
    }
#endif
#if ZVP_FEAT_DOUBLE_EXP
    if (s_tools.sub_dexp) {
        if (sub == ZVP_TOOL_SUB_DEXP_CFG) lv_obj_clear_flag(s_tools.sub_dexp, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_tools.sub_dexp, LV_OBJ_FLAG_HIDDEN);
    }
#endif
#if ZVP_FEAT_SOUND
    if (s_tools.sub_snd) {
        if (sub == ZVP_TOOL_SUB_SOUND) {
            if (rt && !rt->sound.scanned) {
                zvp_sound_scan(&rt->sound);
                if (rt->sound.selected_name[0]) {
                    (void)zvp_sound_select_by_name(&rt->sound, rt->sound.selected_name);
                }
            }
            lv_obj_clear_flag(s_tools.sub_snd, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(s_tools.sub_snd, LV_OBJ_FLAG_HIDDEN);
        }
    }
#endif
#if ZVP_FEAT_FILE_SHARE
    zvp_ui_share_subpage_show(ui, rt, sub == ZVP_TOOL_SUB_SHARE);
#endif

    zvp_ui_shell_set_submode(ui, sub != ZVP_TOOL_SUB_MAIN);
    if (sub == ZVP_TOOL_SUB_MAIN) {
        lv_obj_t *ret = s_tools.last_main_focus ? s_tools.last_main_focus
                                                : ((s_tools.main_count > 0) ? s_tools.main_rows[0].row : NULL);
        if (ret) zvp_ui_set_focus_obj(ui, ret);
    } else {
        lv_obj_t *init = tools_initial_focus();
        if (init) zvp_ui_set_focus_obj(ui, init);
    }
    zvp_ui_refresh(ui);
}

static void tools_exit_to_main(zvp_ui_t *ui)
{
    tools_enter_subpage(ui, ZVP_TOOL_SUB_MAIN);
}

static void on_tool_sub_back(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt) tools_exit_to_main(&rt->ui);
}

/* ============================================================================
 * Main Tab Click Dispatch & Subpage Handlers
 * ========================================================================== */

static void on_tool_main_press(void *ud)
{
    int idx = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || idx < 0 || idx >= s_tools.main_count) return;
    if (s_tools.main_rows[idx].locked) return;

    s_tools.last_main_focus = s_tools.main_rows[idx].row;
    zvp_ui_set_focus_obj(&rt->ui, s_tools.main_rows[idx].row);

    switch (s_tools.main_kinds[idx]) {
#if ZVP_FEAT_ZOOM_LEVER
    case ZVP_TOOL_KIND_AB_ZOOM:       tools_enter_subpage(&rt->ui, ZVP_TOOL_SUB_AB_ZOOM); break;
#endif
#if ZVP_FEAT_RACK_FOCUS
    case ZVP_TOOL_KIND_AB_FOCUS:      tools_enter_subpage(&rt->ui, ZVP_TOOL_SUB_AB_FOCUS); break;
#endif
#if ZVP_FEAT_LIVE_PHOTO
    case ZVP_TOOL_KIND_LIVE_PHOTO:    tools_enter_subpage(&rt->ui, ZVP_TOOL_SUB_LIVE); break;
#endif
#if ZVP_FEAT_FOCUS_BRACKET
    case ZVP_TOOL_KIND_FOCUS_BRACKET: tools_enter_subpage(&rt->ui, ZVP_TOOL_SUB_FB_CFG); break;
#endif
#if ZVP_FEAT_FILM_BRACKET
    case ZVP_TOOL_KIND_FILM_BRACKET:  tools_enter_subpage(&rt->ui, ZVP_TOOL_SUB_FBRK_CFG); break;
#endif
#if ZVP_FEAT_DOUBLE_EXP
    case ZVP_TOOL_KIND_DOUBLE_EXP:    tools_enter_subpage(&rt->ui, ZVP_TOOL_SUB_DEXP_CFG); break;
#endif
#if ZVP_FEAT_SOUND
    case ZVP_TOOL_KIND_SOUND:         tools_enter_subpage(&rt->ui, ZVP_TOOL_SUB_SOUND); break;
#endif
#if ZVP_FEAT_FILE_SHARE
    case ZVP_TOOL_KIND_SHARE:         tools_enter_subpage(&rt->ui, ZVP_TOOL_SUB_SHARE); break;
#endif
    default: break;
    }
}

#if ZVP_FEAT_LIVE_PHOTO
#define ZVP_LIVE_PV_MAX_JPGS   64
#define ZVP_LIVE_PV_READ_CAP   (512u * 1024u)

typedef struct live_preview_ctx {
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
    char            photo_list[ZVP_LIVE_PV_MAX_JPGS][ZVP_DEXP_PATH_MAX];
    int             photo_cnt;
} live_preview_ctx_t;

static live_preview_ctx_t s_lpv;

static const char *lpv_basename(const char *path)
{
    if (!path || !path[0]) return "-";
    const char *p = strrchr(path, '/');
    return p ? (p + 1) : path;
}

static void lpv_free_bufs(void)
{
    if (s_lpv.img) lv_image_set_src(s_lpv.img, NULL);
    free(s_lpv.disp_565);
    s_lpv.disp_565 = NULL;
    s_lpv.w = 0;
    s_lpv.h = 0;
}

static void lpv_sync_ui(void)
{
    if (!s_lpv.open) return;
    if (s_lpv.lbl_empty) zvp_ui_set_hidden_if_changed(s_lpv.lbl_empty, s_lpv.photo_cnt > 0);
    if (s_lpv.lbl_badge) {
        char hb[160];
        if (s_lpv.photo_cnt > 0 && s_lpv.idx >= 0 && s_lpv.idx < s_lpv.photo_cnt) {
            snprintf(hb, sizeof(hb), "%s  (%d/%d)",
                     lpv_basename(s_lpv.photo_list[s_lpv.idx]),
                     s_lpv.idx + 1, s_lpv.photo_cnt);
        } else {
            snprintf(hb, sizeof(hb), "%s",
                     ZVP_TR("实况封面预览", "Live Preview", "Xem Live", "ライブ確認", "ดูภาพ Live", "Pratinjau Live", "實況封面預覽"));
        }
        zvp_ui_set_label_if_changed(s_lpv.lbl_badge, hb);
    }
}

static size_t lpv_find_jpeg_end(const uint8_t *buf, size_t len)
{
    /* 扫描封面 JPEG 到首个 EOI (FF D9)，避免误读尾部 MP4 数据 */
    if (!buf || len < 4u || buf[0] != 0xFFu || buf[1] != 0xD8u) return 0u;
    size_t i = 2u;
    while (i + 1u < len) {
        if (buf[i] != 0xFFu) {
            i++;
            continue;
        }
        while (i + 1u < len && buf[i + 1u] == 0xFFu) i++;
        if (i + 1u >= len) break;
        uint8_t m = buf[i + 1u];
        if (m == 0xD9u) {
            return i + 2u;
        }
        if (m == 0xDAu) {
            /* 进入 SOS 熵编码区后直接线性寻找 FF D9（跳过 FF 00 填充） */
            for (size_t j = i + 2u; j + 1u < len; ++j) {
                if (buf[j] == 0xFFu && buf[j + 1u] == 0xD9u) {
                    return j + 2u;
                }
            }
            return len;
        }
        if (m == 0x00u || m == 0x01u || (m >= 0xD0u && m <= 0xD7u)) {
            i += 2u;
            continue;
        }
        if (i + 3u >= len) break;
        size_t seg = ((size_t)buf[i + 2u] << 8) | (size_t)buf[i + 3u];
        if (seg < 2u) break;
        i += 2u + seg;
    }
    return len;
}

static void lpv_load_idx(zvp_runtime_t *rt, int idx)
{
    if (!s_lpv.open || !rt || s_lpv.photo_cnt <= 0) {
        lpv_sync_ui();
        return;
    }
    if (idx < 0) idx = s_lpv.photo_cnt - 1;
    if (idx >= s_lpv.photo_cnt) idx = 0;
    s_lpv.idx = idx;
    if (s_lpv.lbl_status) {
        zvp_ui_set_label_if_changed(s_lpv.lbl_status,
                                    ZVP_TR("加载中...", "Loading...", "Đang tải...", "読込中...", "กำลังโหลด...", "Memuat...", "載入中..."));
        lv_obj_set_style_text_color(s_lpv.lbl_status, ZVP_COLOR_TEXT_SUB, 0);
    }
    lpv_free_bufs();

    uint8_t *jbuf = (uint8_t *)malloc(ZVP_LIVE_PV_READ_CAP);
    uint8_t *rgb = NULL;
    int rw = 0, rh = 0;
    if (!jbuf) {
        if (s_lpv.lbl_status) {
            zvp_ui_set_label_if_changed(s_lpv.lbl_status,
                                        ZVP_TR("内存不足", "Out of Memory", "Thiếu RAM", "メモリ不足", "หน่วยความจำไม่พอ", "Memori Penuh", "記憶體不足"));
            lv_obj_set_style_text_color(s_lpv.lbl_status, ZVP_COLOR_FOCUS_AMBER, 0);
        }
        lpv_sync_ui();
        return;
    }
    size_t got = 0u;
    int rc = zvp_hal_read_sd_range(s_lpv.photo_list[idx], 0u, jbuf, ZVP_LIVE_PV_READ_CAP, &got);
    if (rc == 0 && got > 4u && jbuf[0] == 0xFFu && jbuf[1] == 0xD8u) {
        size_t jend = lpv_find_jpeg_end(jbuf, got);
        if (jend > 4u) {
            /* 1280x720 封面 scale=1 直解 640x360，满宽无缩放伪影 */
            rc = zvp_dexp_decode_jpeg_rgb(jbuf, jend, 1, &rgb, &rw, &rh);
            if (rc != 0 || !rgb || rw <= 0 || rh <= 0) {
                if (rgb) { free(rgb); rgb = NULL; }
                rc = zvp_dexp_decode_jpeg_rgb(jbuf, jend, 2, &rgb, &rw, &rh);
            }
        } else {
            rc = -EIO;
        }
    } else {
        rc = -EIO;
    }
    free(jbuf);

    if (rc == 0 && rgb && rw > 0 && rh > 0) {
        size_t px = (size_t)rw * (size_t)rh;
        s_lpv.disp_565 = (uint16_t *)malloc(px * 2u);
        if (s_lpv.disp_565) {
            zvp_dexp_preview_render_rgb565(rgb, rw, rh, NULL, 0, 0,
                                           ZVP_DEXP_BLEND_SCREEN, 1, s_lpv.disp_565);
            s_lpv.w = rw;
            s_lpv.h = rh;
            memset(&s_lpv.dsc, 0, sizeof(s_lpv.dsc));
            s_lpv.dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
            s_lpv.dsc.header.cf = LV_COLOR_FORMAT_RGB565;
            s_lpv.dsc.header.w = (uint32_t)rw;
            s_lpv.dsc.header.h = (uint32_t)rh;
            s_lpv.dsc.header.stride = (uint32_t)rw * 2u;
            s_lpv.dsc.data_size = (uint32_t)(px * 2u);
            s_lpv.dsc.data = (const uint8_t *)s_lpv.disp_565;
            lv_image_set_src(s_lpv.img, &s_lpv.dsc);
            lv_obj_set_pos(s_lpv.img, (640 - rw) / 2, (480 - rh) / 2);
            lv_obj_set_size(s_lpv.img, rw, rh);
            lv_obj_invalidate(s_lpv.img);
            if (s_lpv.lbl_status) zvp_ui_set_label_if_changed(s_lpv.lbl_status, "");
        } else if (s_lpv.lbl_status) {
            zvp_ui_set_label_if_changed(s_lpv.lbl_status,
                                        ZVP_TR("内存不足", "Out of Memory", "Thiếu RAM", "メモリ不足", "หน่วยความจำไม่พอ", "Memori Penuh", "記憶體不足"));
            lv_obj_set_style_text_color(s_lpv.lbl_status, ZVP_COLOR_FOCUS_AMBER, 0);
        }
    } else if (s_lpv.lbl_status) {
        zvp_ui_set_label_if_changed(s_lpv.lbl_status,
                                    ZVP_TR("加载失败", "Load Failed", "Tải lỗi", "読込失敗", "โหลดไม่สำเร็จ", "Gagal Muat", "載入失敗"));
        lv_obj_set_style_text_color(s_lpv.lbl_status, ZVP_COLOR_FOCUS_AMBER, 0);
    }
    free(rgb);
    lpv_sync_ui();
}

static void lpv_switch(zvp_runtime_t *rt, int delta)
{
    if (!s_lpv.open || !rt || s_lpv.photo_cnt <= 1) return;
    int next = (s_lpv.idx + delta) % s_lpv.photo_cnt;
    if (next < 0) next += s_lpv.photo_cnt;
    lpv_load_idx(rt, next);
}

static void lpv_close(void)
{
    if (!s_lpv.open) return;
    zvp_runtime_t *rt = zvp_runtime_get();
    lpv_free_bufs();
    if (s_lpv.modal) lv_obj_delete(s_lpv.modal);
    memset(&s_lpv, 0, sizeof(s_lpv));
    if (rt) {
        zvp_ui_shell_set_submode(&rt->ui, s_tools.submode != ZVP_TOOL_SUB_MAIN);
        if (s_tools.live_rows[2].row) {
            zvp_ui_set_focus_obj(&rt->ui, s_tools.live_rows[2].row);
        }
    }
}

static void on_lpv_back_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    lpv_close();
    if (rt) zvp_ui_refresh(&rt->ui);
}

static void on_lpv_stage_touch(lv_event_t *e)
{
    if (!s_lpv.open || s_lpv.photo_cnt <= 1) return;
    lv_indev_t *indev = lv_indev_active();
    if (!indev) return;
    lv_point_t pt;
    lv_indev_get_point(indev, &pt);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        s_lpv.press_x = pt.x;
        s_lpv.pressing = true;
    } else if (code == LV_EVENT_RELEASED && s_lpv.pressing) {
        s_lpv.pressing = false;
        int32_t dx = pt.x - s_lpv.press_x;
        if (dx <= -40) lpv_switch(zvp_runtime_get(), 1);
        else if (dx >= 40) lpv_switch(zvp_runtime_get(), -1);
    }
}

static void lpv_open(zvp_runtime_t *rt)
{
    if (!rt) return;
    if (s_lpv.open) lpv_close();
    memset(&s_lpv, 0, sizeof(s_lpv));
    s_lpv.open = true;
    s_lpv.idx = 0;

    s_lpv.modal = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(s_lpv.modal, 0, 0);
    lv_obj_set_size(s_lpv.modal, 640, 480);
    lv_obj_set_style_bg_color(s_lpv.modal, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(s_lpv.modal, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_lpv.modal, 0, 0);
    lv_obj_set_style_radius(s_lpv.modal, 0, 0);
    lv_obj_set_style_pad_all(s_lpv.modal, 0, 0);
    lv_obj_clear_flag(s_lpv.modal, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *stage = lv_obj_create(s_lpv.modal);
    lv_obj_set_pos(stage, 0, 0);
    lv_obj_set_size(stage, 640, 480);
    lv_obj_set_style_bg_color(stage, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(stage, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(stage, 0, 0);
    lv_obj_set_style_pad_all(stage, 0, 0);
    lv_obj_clear_flag(stage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(stage, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(stage, on_lpv_stage_touch, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(stage, on_lpv_stage_touch, LV_EVENT_RELEASED, NULL);
    s_lpv.stage = stage;

    s_lpv.img = lv_image_create(stage);
    lv_obj_clear_flag(s_lpv.img, LV_OBJ_FLAG_CLICKABLE);

    s_lpv.lbl_empty = zvp_ui_make_label(stage,
                                        ZVP_TR("暂无实况照片，请先录制", "No Live Photos yet", "Chưa có ảnh Live Photo", "ライブフォトがありません", "ยังไม่มี Live Photo", "Belum ada Live Photo", "暫無實況照片"),
                                        &zvp_font_zh20, ZVP_COLOR_TEXT_SUB);
    lv_obj_center(s_lpv.lbl_empty);

    lv_obj_t *b_back = lv_button_create(stage);
    lv_obj_set_pos(b_back, 10, 8);
    lv_obj_set_size(b_back, 88, 36);
    lv_obj_set_style_bg_color(b_back, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(b_back, LV_OPA_60, 0);
    lv_obj_set_style_bg_color(b_back, lv_color_hex(0x3A4354), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(b_back, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_opa(b_back, LV_OPA_60, 0);
    lv_obj_set_style_border_width(b_back, 1, 0);
    lv_obj_set_style_radius(b_back, 8, 0);
    lv_obj_clear_flag(b_back, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(b_back, on_lpv_back_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lbk = zvp_ui_make_label(b_back, ZVP_TR("< 返回", "< Back", "< Quay lại", "< 戻る", "< กลับ", "< Kembali", "< 返回"),
                                      &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_center(lbk);

    lv_obj_t *badge_box = lv_obj_create(stage);
    lv_obj_set_size(badge_box, LV_SIZE_CONTENT, 32);
    lv_obj_set_style_bg_color(badge_box, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(badge_box, LV_OPA_60, 0);
    lv_obj_set_style_border_width(badge_box, 0, 0);
    lv_obj_set_style_radius(badge_box, 6, 0);
    lv_obj_set_style_pad_hor(badge_box, 10, 0);
    lv_obj_set_style_pad_ver(badge_box, 4, 0);
    lv_obj_clear_flag(badge_box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    s_lpv.lbl_badge = zvp_ui_make_label(badge_box, "", &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_align(badge_box, LV_ALIGN_TOP_RIGHT, -10, 10);

    s_lpv.lbl_status = zvp_ui_make_label(stage, "", &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_align(s_lpv.lbl_status, LV_ALIGN_BOTTOM_MID, 0, -10);

    zvp_ui_shell_set_submode(&rt->ui, true);
    s_lpv.photo_cnt = zvp_hw_list_live_jpgs(s_lpv.photo_list, ZVP_LIVE_PV_MAX_JPGS);
    if (s_lpv.photo_cnt > 0) {
        lpv_load_idx(rt, 0);
    } else {
        lpv_sync_ui();
    }
}

#endif /* ZVP_FEAT_LIVE_PHOTO */
#if ZVP_FEAT_LIVE_PHOTO
static void on_live_sub_press(void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_tools.live_rows[r].row);
    if (r == 0) {
        (void)zvp_live_photo_toggle(&rt->live_photo);
        zvp_ui_refresh(&rt->ui);
    } else if (r == 2) {
        lpv_open(rt);
    }
}

static void on_live_sub_cycle(int delta, void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || r != 1) return;
    (void)delta;
    zvp_ui_set_focus_obj(&rt->ui, s_tools.live_rows[1].row);
    (void)zvp_live_photo_cycle_preset(&rt->live_photo);
    zvp_ui_refresh(&rt->ui);
}
#endif

#if ZVP_FEAT_ZOOM_LEVER
static void on_abz_sub_press(void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_tools.abz_rows[r].row);
    if (r == 0) {
        trigger_abz_hud_toggle(rt, "sub_hud_sw");
    } else if (r == 3) {
        zvp_abz_set_point(rt, false);
        zvp_ui_refresh(&rt->ui);
    } else if (r == 4) {
        zvp_abz_set_point(rt, true);
        zvp_ui_refresh(&rt->ui);
    } else if (r == 5) {
        zvp_abz_trigger_pull(rt, 0u);
        zvp_ui_refresh(&rt->ui);
    }
}

static void on_abz_sub_cycle(int delta, void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_tools.abz_rows[r].row);
    if (r == 1) {
        int reps = (delta >= 0) ? 1 : 2; /* 3 modes: mod 3 */
        for (int i = 0; i < reps; ++i) zvp_abz_cycle_mode(rt);
        zvp_ui_refresh(&rt->ui);
    } else if (r == 2) {
        int reps = (delta >= 0) ? 1 : 4; /* 5 speeds: mod 5 */
        for (int i = 0; i < reps; ++i) zvp_abz_cycle_speed(rt);
        zvp_ui_refresh(&rt->ui);
    }
}

static void on_rack_sub_press(void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_tools.rack_rows[r].row);
    if (r == 0) {
        trigger_rack_hud_toggle(rt, "sub_hud_sw");
    } else if (r == 2) {
        zvp_rack_set_point(rt, false);
        zvp_ui_refresh(&rt->ui);
    } else if (r == 3) {
        zvp_rack_set_point(rt, true);
        zvp_ui_refresh(&rt->ui);
    } else if (r == 4) {
        zvp_rack_trigger_pull(rt, 0u);
        zvp_ui_refresh(&rt->ui);
    }
}

static void on_rack_sub_cycle(int delta, void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || r != 1) return;
    zvp_ui_set_focus_obj(&rt->ui, s_tools.rack_rows[1].row);
    int reps = (delta >= 0) ? 1 : 4;
    for (int i = 0; i < reps; ++i) zvp_rack_cycle_speed(rt);
    zvp_ui_refresh(&rt->ui);
}

static void on_abz_pull_locked(void *ud)
{
    (void)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_tools.abz_rows[5].row);
    zvp_ui_v2_show_simple_lock(
        &rt->ui,
        ZVP_TR("无法执行: 未标定 A / B 两点", "Set Points A & B First", "Cần đặt đủ điểm A & B", "A / B 点を先に登録", "ตั้งจุด A และ B ก่อน", "Tandai Titik A & B Dulu", "請先標定 A / B 兩點"),
        ZVP_TR("需同时标定起点 A 和终点 B 才能往返变焦。", "Both Point A and Point B must be marked before pulling zoom.", "Cần đánh dấu cả điểm A và điểm B trước khi chạy.", "A点とB点の両方を登録してから実行してください。", "ต้องกำหนดทั้งจุด A และจุด B ก่อนเริ่มซูม", "Titik A dan Titik B harus ditandai sebelum mulai.", "需同時標定 A / B 兩點才能執行。"),
        ZVP_TR("1. 调整到目标起始焦段，按“标定起点 A”。", "1. Zoom to start focal position and press Mark A.", "1. Đưa zoom về vị trí đầu và bấm Đặt A.", "1. 開始倍率に合わせて「A点を登録」を押す。", "1. ซูมไปที่ตำแหน่งเริ่มต้นแล้วกด ตั้ง A", "1. Atur zoom awal lalu tekan Tandai A.", "1. 調整到起點並點選標定 A。"),
        ZVP_TR("2. 调整到目标终点焦段，按“标定终点 B”。", "2. Zoom to end focal position and press Mark B.", "2. Đưa zoom đến vị trí cuối và bấm Đặt B.", "2. 終了倍率に合わせて「B点を登録」を押す。", "2. ซูมไปที่ตำแหน่งสุดท้ายแล้วกด ตั้ง B", "2. Atur zoom akhir lalu tekan Tandai B.", "2. 調整到終點並點選標定 B。"),
        ZVP_TR("提示: 定焦镜头请将变焦类型设 Clear Image / Digital。", "Note: On prime lenses, choose Clear Image or Digital zoom mode.", "Lưu ý: Lens fix hãy dùng Clear Image / Digital.", "注意: 単焦点は超解像またはデジタルを選択してください。", "หมายเหตุ: เลนส์ฟิกซ์ให้เลือกโหมด Clear Image หรือ Digital", "Catatan: Untuk lensa fix gunakan mode Clear Image / Digital.", "提示: 定焦鏡頭請選擇 Clear Image / Digital。"));
}

static void on_rack_pull_locked(void *ud)
{
    (void)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_tools.rack_rows[4].row);
    zvp_ui_v2_show_simple_lock(
        &rt->ui,
        ZVP_TR("无法执行: 未标定 A / B 焦点", "Set Focus Points A & B First", "Cần đặt đủ nét A & B", "A / B 焦点を先に登録", "ตั้งจุดโฟกัส A และ B ก่อน", "Tandai Fokus A & B Dulu", "請先標定 A / B 焦點"),
        ZVP_TR("需先标定焦点 A 和焦点 B 才能自动往返拉焦。", "Both focus Point A and Point B must be marked first.", "Cần đánh dấu cả nét A và nét B trước khi chạy.", "焦点Aと焦点Bの両方を登録してから実行してください。", "ต้องกำหนดจุดโฟกัสทั้ง A และ B ก่อนเริ่มดึงโฟกัส", "Titik fokus A dan B harus ditandai dulu.", "需先標定焦點 A 與焦點 B。"),
        ZVP_TR("1. 相机设为 MF，拧对焦环合焦到物体 A，点“标定 A”。", "1. Switch lens/camera to MF, focus subject A, press Mark A.", "1. Bật MF, lấy nét A rồi bấm Đặt A.", "1. MFで被写体Aに合わせて「A点を登録」。", "1. ตั้งเป็น MF โฟกัสวัตถุ A แล้วกด ตั้ง A", "1. Gunakan mode MF, fokus ke A lalu tekan Tandai A.", "1. 相機設 MF 並標定焦點 A。"),
        ZVP_TR("2. 合焦到物体 B，点“标定 B”，再按执行。", "2. Focus subject B, press Mark B, then Pull A <-> B.", "2. Lấy nét B, bấm Đặt B rồi chạy.", "2. 被写体Bで「B点を登録」後に実行。", "2. โฟกัสวัตถุ B กด ตั้ง B แล้วค่อยเริ่มทำงาน", "2. Fokus ke B, tekan Tandai B lalu jalankan.", "2. 標定焦點 B 後即可執行。"),
        ZVP_TR("提示: 需要带电子对焦马达的 E 卡口镜头与 MF 模式。", "Note: Requires electronic AF motor lens in MF mode.", "Lưu ý: Cần ống kính có mô tơ nét điện tử ở chế độ MF.", "注意: 電子モーターレンズと MF 設定が必要です。", "หมายเหตุ: ต้องใช้เลนส์มอเตอร์ไฟฟ้าในโหมด MF", "Catatan: Perlu lensa motor AF elektronik di mode MF.", "提示: 需電子對焦鏡頭並設為 MF。"));
}
#endif

#if ZVP_FEAT_SOUND
static void on_snd_sub_press(void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_tools.snd_rows[r].row);
    if (r == 0) trigger_shutter_sound_toggle(rt, "sub_sw");
    else if (r == 1) trigger_mini_widget_toggle(rt, "sub_mini");
    else if (r == 3) zvp_ui_sound_trigger_play("sub_play");
}

static void on_snd_sub_cycle(int delta, void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || r != 2) return;
    zvp_ui_set_focus_obj(&rt->ui, s_tools.snd_rows[2].row);
    zvp_ui_sound_trigger_step((delta > 0) ? 1 : -1, "sub_step");
}
#endif

/* ============================================================================
 * Build
 * ========================================================================== */

#if ZVP_FEAT_FOCUS_BRACKET || ZVP_FEAT_FILM_BRACKET || ZVP_FEAT_DOUBLE_EXP
static zvp_tool_row_kind_t s_tool_lock_target;

static void tool_unlock_and_open(void *ud)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    (void)ud;
    if (!rt) return;
#if ZVP_FEAT_FOCUS_BRACKET
    if (zvp_fb_is_running(&rt->fb)) (void)zvp_fb_stop(&rt->fb, false, ZVP_FB_ERR_NONE);
#endif
#if ZVP_FEAT_FILM_BRACKET
    if (zvp_fbrk_is_active(&rt->fbrk)) (void)zvp_fbrk_cancel(&rt->fbrk, ZVP_FBRK_ERR_USER_CANCEL);
#endif
#if ZVP_FEAT_DOUBLE_EXP
    if (zvp_dexp_is_active(&rt->dexp)) (void)zvp_dexp_cancel(&rt->dexp, ZVP_DEXP_ERR_CANCELED);
#endif
#if ZVP_FEAT_POSE_GUIDE
    if (zvp_pose_is_active(&rt->pose)) (void)zvp_pose_set_enabled(&rt->pose, false);
#endif
    zvp_ui_sync_overlay(&rt->ui);
    switch (s_tool_lock_target) {
#if ZVP_FEAT_FOCUS_BRACKET
    case ZVP_TOOL_KIND_FOCUS_BRACKET: tools_enter_subpage(&rt->ui, ZVP_TOOL_SUB_FB_CFG); break;
#endif
#if ZVP_FEAT_FILM_BRACKET
    case ZVP_TOOL_KIND_FILM_BRACKET:  tools_enter_subpage(&rt->ui, ZVP_TOOL_SUB_FBRK_CFG); break;
#endif
#if ZVP_FEAT_DOUBLE_EXP
    case ZVP_TOOL_KIND_DOUBLE_EXP:    tools_enter_subpage(&rt->ui, ZVP_TOOL_SUB_DEXP_CFG); break;
#endif
    default: zvp_ui_refresh(&rt->ui); break;
    }
}

static void on_tool_main_locked(void *ud)
{
    int idx = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || idx < 0 || idx >= s_tools.main_count) return;
    s_tools.last_main_focus = s_tools.main_rows[idx].row;
    s_tool_lock_target = s_tools.main_kinds[idx];

    bool fb_run = false, fbrk_act = false, dx_act = false, pose_act = false;
#if ZVP_FEAT_FOCUS_BRACKET
    fb_run = zvp_fb_is_running(&rt->fb);
#endif
#if ZVP_FEAT_FILM_BRACKET
    fbrk_act = zvp_fbrk_is_active(&rt->fbrk);
#endif
#if ZVP_FEAT_DOUBLE_EXP
    dx_act = zvp_dexp_is_active(&rt->dexp);
#endif
#if ZVP_FEAT_POSE_GUIDE
    pose_act = zvp_pose_is_active(&rt->pose);
#endif

    zvp_ui_v2_lock_desc_t d;
    memset(&d, 0, sizeof(d));
    d.title = (s_tool_lock_target == ZVP_TOOL_KIND_FOCUS_BRACKET) ? ZVP_TR("无法打开: 对焦包围", "Cannot Open: Focus Bracket", "Khoa: Focus Bracket", "ロック中: フォーカスブラケット", "ล็อก: คร่อมโฟกัส", "Terkunci: Bracket Fokus", "無法開啟: 對焦包圍")
            : (s_tool_lock_target == ZVP_TOOL_KIND_FILM_BRACKET)  ? ZVP_TR("无法打开: 胶片包围", "Cannot Open: Film Bracket", "Khoa: Film Bracket", "ロック中: フィルムブラケット", "ล็อก: คร่อมฟิล์ม", "Terkunci: Bracket Film", "無法開啟: 膠片包圍")
                                                                  : ZVP_TR("无法打开: 双重曝光", "Cannot Open: Double Exposure", "Khoa: Double Exposure", "ロック中: 多重露光", "ล็อก: ภาพซ้อน", "Terkunci: Eksposur Ganda", "無法開啟: 雙重曝光");
    d.why = pose_act ? ZVP_TR("姿势引导叠加层当前处于开启状态。", "Pose Guide overlay is currently active.", "Pose Guide dang bat.", "ポーズガイドが有効です。", "ไกด์ท่าโพสกำลังทำงานอยู่", "Panduan Pose sedang aktif.", "姿勢引導目前處於開啟狀態。")
          : dx_act   ? ZVP_TR("双重曝光模式当前已武装开启。", "Double Exposure is currently armed.", "Phơi kép đang bật.", "多重露光が待機中です。", "ภาพซ้อนกำลังทำงานอยู่", "Eksposur Ganda sedang aktif.", "雙重曝光目前已武裝開啟。")
          : fbrk_act ? ZVP_TR("胶片模拟包围当前已武装开启。", "Film Bracket is currently armed.", "Film Bracket đang bật.", "フィルムブラケットが待機中です。", "คร่อมฟิล์มกำลังทำงานอยู่", "Bracket Film sedang aktif.", "膠片包圍目前已武裝開啟。")
          : fb_run   ? ZVP_TR("对焦包围连拍正在执行中。", "Focus Bracket sequence is currently running.", "Focus Bracket đang chạy.", "フォーカスブラケットが実行中です。", "ถ่ายคร่อมโฟกัสกำลังทำงานอยู่", "Bracket Fokus sedang berjalan.", "對焦包圍正在執行中。")
                     : ZVP_TR("另一个互斥拍摄工具处于激活状态。", "Another shooting tool is currently active.", "Công cụ khác đang bật.", "別ツールが動作中です。", "มีเครื่องมืออื่นกำลังทำงาน", "Alat lain sedang aktif.", "另一個互斥工具啟用中。");
    d.guide_hdr = ZVP_TR("解锁步骤：", "How to unlock:", "Cách mở khóa:", "解除方法:", "วิธีปลดล็อก:", "Cara buka kunci:", "解鎖步驟：");
    d.guide1 = ZVP_TR("1. 关闭或退出正在运行的工具（或点下方按钮）。", "1. Stop or disarm the active tool (or tap below).", "1. Tắt công cụ đang bật (hoặc bấm dưới).", "1. 動作中のツールを停止 (または下のボタン)。", "1. ปิดเครื่องมือที่ทำงานอยู่ (หรือกดด้านล่าง)", "1. Matikan alat yang sedang aktif (atau ketuk di bawah).", "1. 關閉正在執行的工具（或點下方按鈕）。");
    d.guide2 = ZVP_TR("2. 确保相机处于单张 / 拍照待机状态。", "2. Ensure camera is ready in Photo / Still mode.", "2. Đảm bảo máy ở chế độ chụp ảnh.", "2. 静止画撮影スタンバイ状態で開始してください。", "2. ตั้งกล้องพร้อมถ่ายภาพนิ่ง", "2. Pastikan kamera siap di mode Foto.", "2. 確保相機處於拍照待機狀態。");
    d.note_red = ZVP_TR("提示: 为避免快门/缓冲冲突，工具不可并行开启。", "Note: Still tools cannot run simultaneously.", "Lưu ý: Không thể chạy song song.", "注意: 競合防止のため同時使用できません。", "หมายเหตุ: เครื่องมือไม่สามารถทำงานพร้อมกันได้", "Catatan: Alat foto tidak bisa dijalankan bersamaan.", "提示: 拍攝工具不可同時並行啟用。");
    d.action_lbl = ZVP_TR("停止冲突工具并打开", "Stop Active Tool & Open", "Tắt & mở công cụ này", "競合を停止して開く", "ปิดตัวเดิมและเปิด", "Hentikan & Buka", "停止衝突工具並開啟");
    d.on_action = tool_unlock_and_open;
    zvp_ui_v2_show_lock_popup(&rt->ui, &d);
}
#endif

static void add_tool_row(zvp_tool_row_kind_t kind, const char *title, const char *sub,
                         bool has_switch, bool has_pill, bool has_chevron)
{
    if (s_tools.main_count >= ZVP_TOOL_MAX_MAIN_ROWS) return;
    int idx = s_tools.main_count++;
    s_tools.main_kinds[idx] = kind;
    zvp_ui_v2_make_row(s_tools.main_list, title, sub, has_switch, has_pill, has_chevron,
                       true, on_tool_main_press, NULL, (void *)(intptr_t)idx,
                       &s_tools.main_rows[idx]);
#if ZVP_FEAT_FOCUS_BRACKET || ZVP_FEAT_FILM_BRACKET || ZVP_FEAT_DOUBLE_EXP
    if (kind == ZVP_TOOL_KIND_FOCUS_BRACKET || kind == ZVP_TOOL_KIND_FILM_BRACKET ||
        kind == ZVP_TOOL_KIND_DOUBLE_EXP) {
        s_tools.main_rows[idx].on_locked = on_tool_main_locked;
    }
#endif
}

static void tools_build(zvp_ui_t *ui, lv_obj_t *page)
{
    memset(&s_tools, 0, sizeof(s_tools));
    s_tools.page = page;
    s_tools.submode = ZVP_TOOL_SUB_MAIN;

    s_tools.main_list = zvp_ui_v2_list_create(page, 0, 0, 640, 352, 8, true);

#if ZVP_FEAT_ZOOM_LEVER
    add_tool_row(ZVP_TOOL_KIND_AB_ZOOM,
                 ZVP_TR("A-B 自动变焦", "A-B Zooming", "Thu phóng A-B", "A-B ズーム", "ซูม A-B", "Zoom A-B", "A-B 自動變焦"),
                 ZVP_TR("Optical / Clear Image / Digital 平滑往返", "Optical / Clear Image / Digital transition", "Optical / Clear Image / Digital mượt mà", "光学 / 全画素 / デジタル 自動遷移", "Optical / Clear Image / Digital อัตโนมัติ", "Transisi Optical / Clear Image / Digital", "Optical / Clear Image / Digital 平滑往返"),
                 true, false, true);
#endif

#if ZVP_FEAT_RACK_FOCUS
    add_tool_row(ZVP_TOOL_KIND_AB_FOCUS,
                 ZVP_TR("A-B 自动拉焦", "A-B Focus", "Lấy nét A-B", "A-B フォーカス", "ดึงโฟกัส A-B", "Fokus A-B", "A-B 自動拉焦"),
                 ZVP_TR("在 A / B 两点焦点之间平滑自动切换", "Smooth automated rack focus between A & B", "Chuyển điểm nét mượt mà giữa A & B", "A / B 2点間の滑らかな自動フォーカス送り", "สลับจุดโฟกัส A และ B อัตโนมัติ", "Perpindahan fokus mulus A & B", "在 A / B 兩點焦點之間平滑自動切換"),
                 true, false, true);
#endif

#if ZVP_FEAT_FOCUS_BRACKET
    add_tool_row(ZVP_TOOL_KIND_FOCUS_BRACKET,
                 ZVP_TR("景深对焦包围", "Focus Bracket", "Focus Bracket", "フォーカスブラケット", "ถ่ายคร่อมโฟกัส", "Bracket Fokus", "景深對焦包圍"),
                 ZVP_TR("自动步进焦点并多张连拍合成景深", "Auto focus stepping stack capture", "Tự động bước nét chụp chồng nét", "自動フォーカス移動による深度合成撮影", "ถ่ายภาพซ้อนระยะโฟกัสอัตโนมัติ", "Pengambilan bertahap fokus otomatis", "自動步進焦點並多張連拍"),
                 false, true, true);
#endif

#if ZVP_FEAT_FILM_BRACKET
    add_tool_row(ZVP_TOOL_KIND_FILM_BRACKET,
                 ZVP_TR("胶片模拟包围", "Film Bracket", "Bao phim", "フィルムブラケット", "ถ่ายคร่อมฟิล์ม", "Bracket Film", "膠片模擬包圍"),
                 ZVP_TR("一次快门连拍最多 3 种创意滤镜", "Capture up to 3 Look / LUT variations", "Chụp 1 lần lưu tối đa 3 màu LUT", "1回の撮影で最大3種のLook/LUT保存", "ถ่ายครั้งเดียวได้สูงสุด 3 ฟิลเตอร์", "Ambil hingga 3 variasi Look / LUT", "一次快門連拍最多 3 種濾鏡"),
                 false, true, true);
#endif

#if ZVP_FEAT_DOUBLE_EXP
    add_tool_row(ZVP_TOOL_KIND_DOUBLE_EXP,
                 ZVP_TR("实时双重曝光", "Double Exposure", "Phơi kép", "多重露光", "ถ่ายภาพซ้อน", "Eksposur Ganda", "即時雙重曝光"),
                 ZVP_TR("带实时半透明叠影构图的机内双重曝光", "Live ghost overlay dual-shot blend", "Chồng ảnh kép với lớp xem trước trực tiếp", "ガイド透視付きの機内多重露光合成", "ถ่ายภาพซ้อนพร้อมภาพตัวอย่างสด", "Eksposur ganda dengan lapisan pratinjau", "帶即時疊影構圖的雙重曝光"),
                 false, true, true);
#endif

#if ZVP_FEAT_LIVE_PHOTO
    add_tool_row(ZVP_TOOL_KIND_LIVE_PHOTO,
                 ZVP_TR("实况照片", "Live Photo", "Ảnh Live", "ライブフォト", "ภาพ Live", "Foto Live", "實況照片"),
                 ZVP_TR("按录影键拍动态封面并封装 Motion Photo", "Auto-stop HD clip & bundle Motion Photo JPG", "Tự dừng quay HD & đóng gói Motion Photo", "HD自動停止でモーションフォト生成", "หยุดถ่าย HD อัตโนมัติเป็น Motion Photo", "Rekam HD singkat jadi Motion Photo JPG", "按錄影鍵自動封裝 Motion Photo"),
                 true, false, true);
#endif

#if ZVP_FEAT_SOUND
    add_tool_row(ZVP_TOOL_KIND_SOUND,
                 ZVP_TR("自定义快门音", "Custom Shutter Sound", "Âm màn trập", "カスタムシャッター音", "เสียงชัตเตอร์กำหนดเอง", "Suara Rana Kustom", "自訂快門音"),
                 ZVP_TR("导入 WAV 音频替换快门声与微浮窗", "Load custom WAV shutter sound & mini overlay", "Nạp âm WAV thay tiếng màn trập", "WAV音声読込 & ミニ操作ウィジェット", "ใช้ไฟล์ WAV แทนเสียงชัตเตอร์", "Ganti suara rana dengan file WAV", "匯入 WAV 音訊替換快門聲"),
                 true, false, true);
#endif

#if ZVP_FEAT_FILE_SHARE
    add_tool_row(ZVP_TOOL_KIND_SHARE,
                 ZVP_TR("无线文件共享", "File Share", "Chia sẻ tệp Wi-Fi", "無線ファイル共有", "แชร์ไฟล์ไร้สาย", "Berbagi File", "無線檔案共享"),
                 ZVP_TR("Wi-Fi 相册 / SD 卡下载 / 边拍边传 FTP", "Wi-Fi Web Gallery · QR · FTP Auto Push", "Album Wi-Fi · QR · FTP tự động", "Wi-Fi Web閲覧 · QR · FTP自動転送", "อัลบั้ม Wi-Fi · QR · FTP อัตโนมัติ", "Galeri Web Wi-Fi · QR · FTP Auto", "Wi-Fi 相簿 / SD 卡 / FTP 邊拍邊推"),
                 false, true, true);
#endif

    /* Subpages (640x397 inside page) */
#if ZVP_FEAT_ZOOM_LEVER
    /* A-B Zooming */
    s_tools.sub_abz = zvp_ui_make_panel(page, 0, 0, 640, 397, 0);
    lv_obj_set_style_border_width(s_tools.sub_abz, 0, 0);
    (void)zvp_ui_v2_subhead_create(s_tools.sub_abz,
                                   ZVP_TR("A-B 自动变焦", "A-B Zooming", "Thu phóng A-B", "A-B ズーム", "ซูม A-B", "Zoom A-B", "A-B 自動變焦"),
                                   on_tool_sub_back, NULL, &s_tools.btn_abz_back, NULL);
    lv_obj_t *az_list = zvp_ui_v2_list_create(s_tools.sub_abz, 0, 45, 640, 304, 6, true);
    zvp_ui_v2_make_subrow(az_list,
                          ZVP_TR("取景器 A-B 变焦浮窗", "Show Live-View HUD", "Hiện bảng HUD", "ライブビュー HUD 表示", "แสดง HUD หน้าจอสด", "Tampilkan HUD Live-View", "顯示取景器變焦浮窗"),
                          ZVP_TR("开启后回到取景界面供现场标点推拉", "Opens bottom HUD on live viewfinder", "Mở thanh điều khiển nổi trên màn hình", "撮影画面にA-B操作HUDを表示", "แสดงแถบควบคุมที่หน้าจอกล้อง", "Buka panel HUD di jendela bidik", "開啟後於取景介面顯示浮窗"),
                          ZVP_UI_SUBROW_SWITCH, true, on_abz_sub_press, NULL, (void *)0, &s_tools.abz_rows[0]);
    zvp_ui_v2_make_subrow(az_list,
                          ZVP_TR("变焦类型", "Zoom Mode", "Loại Zoom", "ズーム方式", "โหมดซูม", "Tipe Zoom", "變焦類型"),
                          ZVP_TR("定焦镜头请选择 Clear Image 或 Digital", "Use Clear Image / Digital on prime lenses", "Chọn Clear Image / Digital cho lens fix", "単焦点レンズは超解像/デジタルを選択", "เลนส์ฟิกซ์ให้เลือก Clear Image / Digital", "Pilih Clear Image / Digital untuk lensa fix", "定焦鏡頭請選 Clear Image / Digital"),
                          ZVP_UI_SUBROW_CYCLE, true, NULL, on_abz_sub_cycle, (void *)1, &s_tools.abz_rows[1]);
    zvp_ui_v2_make_subrow(az_list,
                          ZVP_TR("变焦速度", "Zoom Speed", "Tốc độ Zoom", "ズーム速度", "ความเร็วซูม", "Kecepatan Zoom", "變焦速度"),
                          NULL, ZVP_UI_SUBROW_CYCLE, true, NULL, on_abz_sub_cycle, (void *)2, &s_tools.abz_rows[2]);
    zvp_ui_v2_make_subrow(az_list,
                          ZVP_TR("标定起点 A", "Set Point A", "Đặt điểm A", "A点を登録", "ตั้งจุด A", "Tandai Titik A", "標定起點 A"),
                          NULL, ZVP_UI_SUBROW_ACTION, true, on_abz_sub_press, NULL, (void *)3, &s_tools.abz_rows[3]);
    zvp_ui_v2_make_subrow(az_list,
                          ZVP_TR("标定终点 B", "Set Point B", "Đặt điểm B", "B点を登録", "ตั้งจุด B", "Tandai Titik B", "標定終點 B"),
                          NULL, ZVP_UI_SUBROW_ACTION, true, on_abz_sub_press, NULL, (void *)4, &s_tools.abz_rows[4]);
    zvp_ui_v2_make_subrow(az_list,
                          ZVP_TR("执行往返变焦", "Pull A <-> B Now", "Chạy A <-> B", "A <-> B 実行", "ซูม A <-> B", "Jalankan A <-> B", "執行往返變焦"),
                          NULL, ZVP_UI_SUBROW_ACTION, true, on_abz_sub_press, NULL, (void *)5, &s_tools.abz_rows[5]);
    s_tools.abz_rows[5].on_locked = on_abz_pull_locked;
    s_tools.abz_status_box = zvp_ui_v2_make_sub_status(s_tools.sub_abz, &s_tools.abz_status_lbl);
    lv_obj_add_flag(s_tools.sub_abz, LV_OBJ_FLAG_HIDDEN);

#endif
#if ZVP_FEAT_RACK_FOCUS
    /* A-B Focus */
    s_tools.sub_rack = zvp_ui_make_panel(page, 0, 0, 640, 397, 0);
    lv_obj_set_style_border_width(s_tools.sub_rack, 0, 0);
    (void)zvp_ui_v2_subhead_create(s_tools.sub_rack,
                                   ZVP_TR("A-B 自动拉焦", "A-B Focus", "Lấy nét A-B", "A-B フォーカス", "ดึงโฟกัส A-B", "Fokus A-B", "A-B 自動拉焦"),
                                   on_tool_sub_back, NULL, &s_tools.btn_rack_back, NULL);
    lv_obj_t *rk_list = zvp_ui_v2_list_create(s_tools.sub_rack, 0, 45, 640, 304, 6, false);
    zvp_ui_v2_make_subrow(rk_list,
                          ZVP_TR("取景器 A-B 拉焦浮窗", "Show Live-View HUD", "Hiện bảng HUD", "ライブビュー HUD 表示", "แสดง HUD หน้าจอสด", "Tampilkan HUD Live-View", "顯示取景器拉焦浮窗"),
                          ZVP_TR("需开启相机 MF 手动对焦模式", "Requires camera set to MF mode", "Cần bật chế độ MF trên máy", "カメラ側をMFに設定してください", "ต้องตั้งกล้องเป็นโหมด MF", "Kamera harus di mode MF", "需開啟相機 MF 模式"),
                          ZVP_UI_SUBROW_SWITCH, false, on_rack_sub_press, NULL, (void *)0, &s_tools.rack_rows[0]);
    zvp_ui_v2_make_subrow(rk_list,
                          ZVP_TR("拉焦速度", "Rack Speed", "Tốc độ nét", "フォーカス速度", "ความเร็วดึงโฟกัส", "Kecepatan Fokus", "拉焦速度"),
                          NULL, ZVP_UI_SUBROW_CYCLE, false, NULL, on_rack_sub_cycle, (void *)1, &s_tools.rack_rows[1]);
    zvp_ui_v2_make_subrow(rk_list,
                          ZVP_TR("标定焦点 A", "Set Point A", "Đặt điểm A", "A点を登録", "ตั้งจุด A", "Tandai Titik A", "標定焦點 A"),
                          NULL, ZVP_UI_SUBROW_ACTION, false, on_rack_sub_press, NULL, (void *)2, &s_tools.rack_rows[2]);
    zvp_ui_v2_make_subrow(rk_list,
                          ZVP_TR("标定焦点 B", "Set Point B", "Đặt điểm B", "B点を登録", "ตั้งจุด B", "Tandai Titik B", "標定焦點 B"),
                          NULL, ZVP_UI_SUBROW_ACTION, false, on_rack_sub_press, NULL, (void *)3, &s_tools.rack_rows[3]);
    zvp_ui_v2_make_subrow(rk_list,
                          ZVP_TR("执行往返拉焦", "Pull A <-> B Now", "Chạy A <-> B", "A <-> B 実行", "ดึงโฟกัส A <-> B", "Jalankan A <-> B", "執行往返拉焦"),
                          NULL, ZVP_UI_SUBROW_ACTION, false, on_rack_sub_press, NULL, (void *)4, &s_tools.rack_rows[4]);
    s_tools.rack_rows[4].on_locked = on_rack_pull_locked;
    s_tools.rack_status_box = zvp_ui_v2_make_sub_status(s_tools.sub_rack, &s_tools.rack_status_lbl);
    lv_obj_add_flag(s_tools.sub_rack, LV_OBJ_FLAG_HIDDEN);
#endif

#if ZVP_FEAT_FOCUS_BRACKET
    s_tools.sub_fb = zvp_ui_make_panel(page, 0, 0, 640, 397, 0);
    lv_obj_set_style_border_width(s_tools.sub_fb, 0, 0);
    zvp_ui_fb_subpage_build(ui, s_tools.sub_fb, tools_exit_to_main);
    lv_obj_add_flag(s_tools.sub_fb, LV_OBJ_FLAG_HIDDEN);
#endif

#if ZVP_FEAT_FILM_BRACKET
    s_tools.sub_fbrk = zvp_ui_make_panel(page, 0, 0, 640, 397, 0);
    lv_obj_set_style_border_width(s_tools.sub_fbrk, 0, 0);
    zvp_ui_fbrk_subpage_build(ui, s_tools.sub_fbrk, tools_exit_to_main);
    lv_obj_add_flag(s_tools.sub_fbrk, LV_OBJ_FLAG_HIDDEN);
#endif

#if ZVP_FEAT_DOUBLE_EXP
    s_tools.sub_dexp = zvp_ui_make_panel(page, 0, 0, 640, 397, 0);
    lv_obj_set_style_border_width(s_tools.sub_dexp, 0, 0);
    zvp_ui_dexp_subpage_build(ui, s_tools.sub_dexp, tools_exit_to_main);
    lv_obj_add_flag(s_tools.sub_dexp, LV_OBJ_FLAG_HIDDEN);
#endif

#if ZVP_FEAT_SOUND
    s_tools.sub_snd = zvp_ui_make_panel(page, 0, 0, 640, 397, 0);
    lv_obj_set_style_border_width(s_tools.sub_snd, 0, 0);
    (void)zvp_ui_v2_subhead_create(s_tools.sub_snd,
                                   ZVP_TR("自定义快门音", "Custom Shutter Sound", "Âm màn trập", "カスタムシャッター音", "เสียงชัตเตอร์", "Suara Rana Kustom", "自訂快門音"),
                                   on_tool_sub_back, NULL, &s_tools.btn_snd_back, NULL);
    lv_obj_t *sn_list = zvp_ui_v2_list_create(s_tools.sub_snd, 0, 45, 640, 304, 6, false);
    zvp_ui_v2_make_subrow(sn_list,
                          ZVP_TR("启用自定义快门音", "Enable Shutter Sound", "Bật âm màn trập", "シャッター音置換", "เปิดเสียงชัตเตอร์", "Aktifkan Suara Rana", "啟用自訂快門音"),
                          NULL, ZVP_UI_SUBROW_SWITCH, false, on_snd_sub_press, NULL, (void *)0, &s_tools.snd_rows[0]);
    zvp_ui_v2_make_subrow(sn_list,
                          ZVP_TR("取景微浮窗 (左上角)", "Floating Mini Widget", "Hiện bảng Mini", "撮影時ミニ表示", "แสดงวิดเจ็ตขนาดเล็ก", "Widget Mini Mengambang", "取景微浮窗"),
                          ZVP_TR("在取景左上角快速切换与试听音效", "Quick switch & test overlay on live view", "Đổi nhanh và thử ngay trên màn hình", "画面左上で素早く切替・試聴", "สลับเสียงด่วนบนหน้าจอ", "Ganti & uji cepat di live view", "於取景左上角快速切換試聽"),
                          ZVP_UI_SUBROW_SWITCH, false, on_snd_sub_press, NULL, (void *)1, &s_tools.snd_rows[1]);
    zvp_ui_v2_make_subrow(sn_list,
                          ZVP_TR("选择快门音效 (WAV)", "Sound Pack (WAV)", "Chọn âm WAV", "サウンド選択", "เลือกเสียง WAV", "Paket Suara (WAV)", "選擇快門音效"),
                          ZVP_TR("目录: PRIVATE/M4ROOT/GENERAL/SOUNDS", "Folder: PRIVATE/M4ROOT/GENERAL/SOUNDS", "Thư mục: .../GENERAL/SOUNDS", "配置先: .../GENERAL/SOUNDS", "โฟลเดอร์: .../GENERAL/SOUNDS", "Folder: .../GENERAL/SOUNDS", "目錄: .../GENERAL/SOUNDS"),
                          ZVP_UI_SUBROW_CYCLE, false, NULL, on_snd_sub_cycle, (void *)2, &s_tools.snd_rows[2]);
    zvp_ui_v2_make_subrow(sn_list,
                          ZVP_TR("试听当前音效", "Test Play Sound", "Nghe thử", "テスト再生", "ทดสอบเสียง", "Uji Suara", "試聽目前音效"),
                          NULL, ZVP_UI_SUBROW_ACTION, false, on_snd_sub_press, NULL, (void *)3, &s_tools.snd_rows[3]);
    s_tools.snd_status_box = zvp_ui_v2_make_sub_status(s_tools.sub_snd, &s_tools.snd_status_lbl);
    lv_obj_add_flag(s_tools.sub_snd, LV_OBJ_FLAG_HIDDEN);
#endif

#if ZVP_FEAT_LIVE_PHOTO
    s_tools.sub_live = zvp_ui_make_panel(page, 0, 0, 640, 397, 0);
    lv_obj_set_style_border_width(s_tools.sub_live, 0, 0);
    (void)zvp_ui_v2_subhead_create(s_tools.sub_live,
                                   ZVP_TR("实况照片", "Live Photo", "Ảnh Live", "ライブフォト", "ภาพ Live", "Foto Live", "實況照片"),
                                   on_tool_sub_back, NULL, &s_tools.btn_live_back, NULL);
    lv_obj_t *lv_list = zvp_ui_v2_list_create(s_tools.sub_live, 0, 45, 640, 304, 6, false);
    zvp_ui_v2_make_subrow(lv_list,
                          ZVP_TR("启用实况照片封装", "Enable Live Photo", "Bật ảnh Live", "ライブフォト有効化", "เปิดใช้งานภาพ Live", "Aktifkan Foto Live", "啟用實況照片封裝"),
                          ZVP_TR("自动切至 XAVC S HD · 按录影键自动停录封包", "Auto-switches to XAVC S HD · auto-stop Motion Photo", "Tự chuyển HD · dừng ghi tự đóng gói", "HDへ自動切替・停止時にJPG+MP4統合", "สลับ HD อัตโนมัติ และบันทึกภาพเคลื่อนไหว", "Otomatis mode HD & paketkan Motion Photo", "自動切換 HD 並封裝動態相片"),
                          ZVP_UI_SUBROW_SWITCH, false, on_live_sub_press, NULL, (void *)0, &s_tools.live_rows[0]);
    zvp_ui_v2_make_subrow(lv_list,
                          ZVP_TR("实况拍摄时长", "Clip Duration", "Thời lượng", "撮影時間", "ความยาวคลิป", "Durasi Klip", "實況拍攝時長"),
                          ZVP_TR("达到设定时长后自动停止录制", "Recording stops automatically at preset limit", "Tự động dừng sau thời gian chọn", "設定時間で自動停止します", "หยุดบันทึกอัตโนมัติเมื่อครบเวลา", "Berhenti otomatis sesuai batas waktu", "達設定時長自動停止錄製"),
                          ZVP_UI_SUBROW_CYCLE, false, NULL, on_live_sub_cycle, (void *)1, &s_tools.live_rows[1]);
    zvp_ui_v2_make_subrow(lv_list,
                          ZVP_TR("预览实况封面", "Preview Live Cover", "Xem ảnh bìa Live", "カバー写真プレビュー", "ดูภาพปก Live", "Pratinjau Sampul Live", "預覽實況封面"),
                          ZVP_TR("全屏浏览 ZVP/LIVE/ 已生成的静态封面", "Browse generated Motion Photo covers in ZVP/LIVE/", "Xem toàn màn hình các ảnh bìa Live", "生成済みライブカバーを全画面表示", "ดูภาพปกที่สร้างไว้แบบเต็มจอ", "Lihat sampul Motion Photo di ZVP/LIVE/", "全螢幕瀏覽已生成的實況封面"),
                          ZVP_UI_SUBROW_ACTION, false, on_live_sub_press, NULL, (void *)2, &s_tools.live_rows[2]);
    s_tools.live_status_box = zvp_ui_v2_make_sub_status(s_tools.sub_live, &s_tools.live_status_lbl);
    lv_obj_add_flag(s_tools.sub_live, LV_OBJ_FLAG_HIDDEN);
#endif

#if ZVP_FEAT_FILE_SHARE
    zvp_ui_share_subpage_build(ui, page, tools_exit_to_main);
#endif
}

static void tools_build_layers(zvp_ui_t *ui, lv_obj_t *scr)
{
#if ZVP_FEAT_DOUBLE_EXP
    zvp_ui_dexp_ghost_build(ui, scr);
#endif
#if ZVP_FEAT_FOCUS_BRACKET
    zvp_ui_fb_hud_build(ui, scr);
#endif
#if ZVP_FEAT_FILM_BRACKET
    zvp_ui_fbrk_hud_build(ui, scr);
#endif
#if ZVP_FEAT_DOUBLE_EXP
    zvp_ui_dexp_hud_build(ui, scr);
#endif
#if !ZVP_FEAT_FOCUS_BRACKET && !ZVP_FEAT_FILM_BRACKET && !ZVP_FEAT_DOUBLE_EXP
    (void)ui;
    (void)scr;
#endif
}

/* ============================================================================
 * Refresh
 * ========================================================================== */

static zvp_ui_v2_row_t *find_tool_row(zvp_tool_row_kind_t kind)
{
    for (int i = 0; i < s_tools.main_count; ++i) {
        if (s_tools.main_kinds[i] == kind) return &s_tools.main_rows[i];
    }
    return NULL;
}

static void tools_refresh(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    if (!rt) return;

    bool fb_run = false, fbrk_act = false, dx_act = false, pose_act = false;
#if ZVP_FEAT_FOCUS_BRACKET
    fb_run = zvp_fb_is_running(&rt->fb);
#endif
#if ZVP_FEAT_FILM_BRACKET
    fbrk_act = zvp_fbrk_is_active(&rt->fbrk);
#endif
#if ZVP_FEAT_DOUBLE_EXP
    dx_act = zvp_dexp_is_active(&rt->dexp);
#endif
#if ZVP_FEAT_POSE_GUIDE
    pose_act = zvp_pose_is_active(&rt->pose);
#endif

#if ZVP_FEAT_ZOOM_LEVER
    {
        const zvp_label_lang_t lang = (zvp_label_lang_t)ZVP_TR(1, 0, 2, 3, 4, 5, 6);
        char ma[16], mb[16], mcur[16], zsub[96];
        zvp_ui_abz_fmt_mag(rt->abz_a_mag, rt->abz_a_valid, ma, sizeof(ma));
        zvp_ui_abz_fmt_mag(rt->abz_b_mag, rt->abz_b_valid, mb, sizeof(mb));
        zvp_ui_abz_fmt_mag(rt->abz_live_mag, rt->abz_live_mag_valid, mcur, sizeof(mcur));
        bool abz_on = rt->abz_hud_visible || rt->abz_running;
        snprintf(zsub, sizeof(zsub), "%s · A:%s B:%s · %s",
                 zvp_abz_mode_label(rt->abz_mode, (uint8_t)lang), ma, mb,
                 zvp_zoom_focus_speed_label(rt->abz_speed, lang));
        zvp_ui_v2_row_set(find_tool_row(ZVP_TOOL_KIND_AB_ZOOM), abz_on, false, NULL, ZVP_UI_TONE_GREEN, zsub);

        if (s_tools.sub_abz) {
            zvp_ui_v2_subrow_set(&s_tools.abz_rows[0], rt->abz_hud_visible, false, NULL, ZVP_UI_TONE_GREEN, NULL);
            zvp_ui_v2_subrow_set(&s_tools.abz_rows[1], false, false, zvp_abz_mode_label(rt->abz_mode, (uint8_t)lang), ZVP_UI_TONE_AMBER, NULL);
            zvp_ui_v2_subrow_set(&s_tools.abz_rows[2], false, false, zvp_zoom_focus_speed_label(rt->abz_speed, lang), ZVP_UI_TONE_AMBER, NULL);
            zvp_ui_v2_subrow_set(&s_tools.abz_rows[3], false, false, rt->abz_a_valid ? ma : ZVP_TR("标定 A", "Mark A", "Đặt A", "A設定", "ตั้ง A", "Set A", "標定 A"),
                                 rt->abz_a_valid ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);
            zvp_ui_v2_subrow_set(&s_tools.abz_rows[4], false, false, rt->abz_b_valid ? mb : ZVP_TR("标定 B", "Mark B", "Đặt B", "B設定", "ตั้ง B", "Set B", "標定 B"),
                                 rt->abz_b_valid ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);
            bool ready = rt->abz_a_valid && rt->abz_b_valid;
            zvp_ui_v2_subrow_set(&s_tools.abz_rows[5], rt->abz_running, !ready,
                                 rt->abz_running ? ZVP_TR("停止", "Stop", "Dừng", "停止", "หยุด", "Henti", "停止")
                                                 : ZVP_TR("执行", "Pull", "Chạy", "実行", "เริ่ม", "Jalan", "執行"),
                                 rt->abz_running ? ZVP_UI_TONE_RED : ZVP_UI_TONE_AMBER, NULL);
            char st[112];
            snprintf(st, sizeof(st), "Zoom: %s · A:%s -> B:%s · %s",
                     mcur, ma, mb, zvp_abz_mode_label(rt->abz_mode, (uint8_t)lang));
            zvp_ui_v2_set_sub_status(s_tools.abz_status_box, s_tools.abz_status_lbl, st,
                                     rt->abz_running ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL);
        }
#if ZVP_FEAT_RACK_FOCUS
        char da[16], db[16], dcur[16], rsub[96];
        zvp_ui_rack_fmt_dist(rt->rack_a_fd, rt->rack_a_valid, da, sizeof(da));
        zvp_ui_rack_fmt_dist(rt->rack_b_fd, rt->rack_b_valid, db, sizeof(db));
        zvp_ui_rack_fmt_dist(rt->rack_live_fd, rt->rack_live_fd_valid, dcur, sizeof(dcur));
        bool rack_on = rt->rack_hud_visible || rt->rack_running;
        snprintf(rsub, sizeof(rsub), "A:%s B:%s · %s", da, db, zvp_zoom_focus_speed_label(rt->rack_speed, lang));
        zvp_ui_v2_row_set(find_tool_row(ZVP_TOOL_KIND_AB_FOCUS), rack_on, false, NULL, ZVP_UI_TONE_GREEN, rsub);

        if (s_tools.sub_rack) {
            zvp_ui_v2_subrow_set(&s_tools.rack_rows[0], rt->rack_hud_visible, false, NULL, ZVP_UI_TONE_GREEN, NULL);
            zvp_ui_v2_subrow_set(&s_tools.rack_rows[1], false, false, zvp_zoom_focus_speed_label(rt->rack_speed, lang), ZVP_UI_TONE_AMBER, NULL);
            zvp_ui_v2_subrow_set(&s_tools.rack_rows[2], false, false, rt->rack_a_valid ? da : ZVP_TR("标定 A", "Mark A", "Đặt A", "A設定", "ตั้ง A", "Set A", "標定 A"),
                                 rt->rack_a_valid ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);
            zvp_ui_v2_subrow_set(&s_tools.rack_rows[3], false, false, rt->rack_b_valid ? db : ZVP_TR("标定 B", "Mark B", "Đặt B", "B設定", "ตั้ง B", "Set B", "標定 B"),
                                 rt->rack_b_valid ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);
            bool ready = rt->rack_a_valid && rt->rack_b_valid;
            zvp_ui_v2_subrow_set(&s_tools.rack_rows[4], rt->rack_running, !ready,
                                 rt->rack_running ? ZVP_TR("停止", "Stop", "Dừng", "停止", "หยุด", "Henti", "停止")
                                                  : ZVP_TR("执行", "Pull", "Chạy", "実行", "เริ่ม", "Jalan", "執行"),
                                 rt->rack_running ? ZVP_UI_TONE_RED : ZVP_UI_TONE_AMBER, NULL);
            char st[112];
            snprintf(st, sizeof(st), "Focus: %s · A:%s -> B:%s · %s",
                     dcur, da, db, zvp_zoom_focus_speed_label(rt->rack_speed, lang));
            zvp_ui_v2_set_sub_status(s_tools.rack_status_box, s_tools.rack_status_lbl, st,
                                     rt->rack_running ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL);
        }
#endif
    }
#endif

#if ZVP_FEAT_FOCUS_BRACKET
    {
        char fbs[96];
        bool act = false;
        zvp_ui_fb_format_summary(rt, fbs, sizeof(fbs), &act);
        bool lock_fb = !act && (fbrk_act || dx_act);
        if (lock_fb) {
            snprintf(fbs, sizeof(fbs), "%s",
                     dx_act ? ZVP_TR("已锁定: 双重曝光启用中", "Locked: Double Exposure active", "Khoa: Double Exposure dang bat", "ロック中: 多重露光有効", "ล็อก: ภาพซ้อนเปิดอยู่", "Terkunci: Eksposur Ganda aktif", "已鎖定: 雙重曝光啟用中")
                            : ZVP_TR("已锁定: 胶片包围启用中", "Locked: Film Bracket active", "Khoa: Film Bracket dang bat", "ロック中: フィルムブラケット有効", "ล็อก: คร่อมฟิล์มเปิดอยู่", "Terkunci: Bracket Film aktif", "已鎖定: 膠片包圍啟用中"));
        }
        zvp_ui_v2_row_set(find_tool_row(ZVP_TOOL_KIND_FOCUS_BRACKET), act, lock_fb,
                          act ? ZVP_TR("运行", "Running", "Đang chạy", "動作中", "ทำงาน", "Berjalan", "執行") : zvp_fb_state_name(rt->fb.state),
                          act ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, fbs);
        zvp_ui_fb_subpage_refresh(ui, rt);
    }
#endif

#if ZVP_FEAT_FILM_BRACKET
    {
        char fbrks[160];
        bool act = false;
        zvp_ui_fbrk_format_summary(rt, fbrks, sizeof(fbrks), &act);
        bool lock_fbrk = !act && (fb_run || dx_act);
        if (lock_fbrk) {
            snprintf(fbrks, sizeof(fbrks), "%s",
                     dx_act ? ZVP_TR("已锁定: 双重曝光启用中", "Locked: Double Exposure active", "Khoa: Double Exposure dang bat", "ロック中: 多重露光有効", "ล็อก: ภาพซ้อนเปิดอยู่", "Terkunci: Eksposur Ganda aktif", "已鎖定: 雙重曝光啟用中")
                            : ZVP_TR("已锁定: 对焦包围运行中", "Locked: Focus Bracket running", "Khoa: Focus Bracket dang chay", "ロック中: フォーカスブラケット中", "ล็อก: คร่อมโฟกัสกำลังทำงาน", "Terkunci: Bracket Fokus berjalan", "已鎖定: 對焦包圍執行中"));
        }
        zvp_ui_v2_row_set(find_tool_row(ZVP_TOOL_KIND_FILM_BRACKET), act, lock_fbrk,
                          act ? ZVP_TR("武装", "Armed", "Đã bật", "待機", "พร้อม", "Siaga", "武裝")
                              : ZVP_TR("待机", "Idle", "Tắt", "停止", "ปิด", "Idle", "待機"),
                          act ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, fbrks);
        zvp_ui_fbrk_subpage_refresh(ui, rt);
    }
#endif

#if ZVP_FEAT_DOUBLE_EXP
    {
        char dxs[160];
        bool act = false;
        zvp_ui_dexp_format_summary(rt, dxs, sizeof(dxs), &act);
        bool lock_dx = !act && (fb_run || fbrk_act || pose_act);
        if (lock_dx) {
            snprintf(dxs, sizeof(dxs), "%s",
                     pose_act ? ZVP_TR("已锁定: 姿势引导启用中", "Locked: Pose Guide active", "Khoa: Pose Guide dang bat", "ロック中: ポーズガイド有効", "ล็อก: ไกด์ท่าโพสเปิดอยู่", "Terkunci: Panduan Pose aktif", "已鎖定: 姿勢引導啟用中")
                              : ZVP_TR("已锁定: 包围拍摄启用中", "Locked: Bracketing active", "Khoa: Bracketing dang bat", "ロック中: ブラケット有効", "ล็อก: ถ่ายคร่อมเปิดอยู่", "Terkunci: Bracket aktif", "已鎖定: 包圍拍攝啟用中"));
        }
        zvp_ui_v2_row_set(find_tool_row(ZVP_TOOL_KIND_DOUBLE_EXP), act, lock_dx,
                          act ? ZVP_TR("武装", "Armed", "Đã bật", "待機", "พร้อม", "Siaga", "武裝")
                              : ZVP_TR("待机", "Idle", "Tắt", "停止", "ปิด", "Idle", "待機"),
                          act ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, dxs);
        zvp_ui_dexp_subpage_refresh(ui, rt);
    }
#endif

#if ZVP_FEAT_SOUND
    {
        const char *cur_snd = rt->sound.selected_name[0]
                                  ? rt->sound.selected_name
                                  : ZVP_TR("内置: 苏哈", "Built-in: Suha", "Suha", "内蔵: Suha", "ในตัว: Suha", "Bawaan: Suha", "內建: 蘇哈");
        zvp_ui_v2_row_set(find_tool_row(ZVP_TOOL_KIND_SOUND), rt->shutter_sound_enabled, false,
                          NULL, ZVP_UI_TONE_GREEN, cur_snd);
        if (s_tools.sub_snd) {
            zvp_ui_v2_subrow_set(&s_tools.snd_rows[0], rt->shutter_sound_enabled, false, NULL, ZVP_UI_TONE_GREEN, NULL);
            zvp_ui_v2_subrow_set(&s_tools.snd_rows[1], rt->mini_widget_enabled, false, NULL, ZVP_UI_TONE_GREEN, NULL);
            zvp_ui_v2_subrow_set(&s_tools.snd_rows[2], false, false, cur_snd, ZVP_UI_TONE_AMBER, NULL);
            zvp_ui_v2_subrow_set(&s_tools.snd_rows[3], false, false,
                                 ZVP_TR("试听", "Play", "Phát", "再生", "เล่น", "Putar", "試聽"),
                                 ZVP_UI_TONE_GREEN, NULL);

            char test_buf[128];
            zvp_ui_tone_t st_tone = ZVP_UI_TONE_NEUTRAL;
            if (rt->sound.last_error != 0) {
                snprintf(test_buf, sizeof(test_buf),
                         ZVP_TR("转换失败 err=%d (需 16bit PCM WAV)", "Convert err=%d (16b PCM WAV)", "Lỗi %d", "変換失敗 err=%d (16bit PCM WAV)", "แปลงพลาด err=%d", "Err konversi=%d", "轉換失敗 err=%d"),
                         (int)rt->sound.last_error);
                st_tone = ZVP_UI_TONE_AMBER;
            } else if (rt->sound.play_count > 0u) {
                snprintf(test_buf, sizeof(test_buf),
                         ZVP_TR("已播放 %u 次 (%uB F0) · %s", "Played %ux (%uB) · %s", "Phát %u (%uB) · %s", "再生 %u 回 (%uB) · %s", "เล่น %u ครั้ง (%uB) · %s", "Diputar %ux (%uB) · %s", "已播放 %u 次 (%uB F0) · %s"),
                         (unsigned)rt->sound.play_count, (unsigned)rt->sound.last_f0_bytes,
                         rt->sound.last_source_label);
                st_tone = ZVP_UI_TONE_GREEN;
            } else {
                snprintf(test_buf, sizeof(test_buf), "%s · WAV: PRIVATE/M4ROOT/GENERAL/SOUNDS",
                         rt->sound.last_source_label[0] ? rt->sound.last_source_label : "SD");
            }
            zvp_ui_v2_set_sub_status(s_tools.snd_status_box, s_tools.snd_status_lbl, test_buf, st_tone);
        }
    }
#endif

#if ZVP_FEAT_LIVE_PHOTO
    {
        bool lv_on = rt->live_photo.enabled;
        char lv_desc[96];
        zvp_ui_tone_t lv_tone = lv_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL;
        if (rt->live_photo.hd_sync_rc == -ENOTSUP) {
            snprintf(lv_desc, sizeof(lv_desc), "%s",
                     ZVP_TR("PAL 请先切到 HD", "PAL: Switch to HD first", "PAL: Chuyển sang HD", "PAL: 先にHDへ切替", "PAL: สลับเป็น HD ก่อน", "PAL: Pindah ke HD dulu", "PAL 請先切到 HD"));
            lv_tone = ZVP_UI_TONE_AMBER;
        } else if (rt->live_photo.hd_sync_rc == -EBUSY) {
            snprintf(lv_desc, sizeof(lv_desc), "%s",
                     ZVP_TR("录像中无法切 HD", "Busy recording, cannot switch HD", "Đang quay, không đổi được HD", "録画中はHD切替不可", "กำลังบันทึก เปลี่ยน HD ไม่ได้", "Sedang rekam, tdk bisa HD", "錄影中無法切 HD"));
            lv_tone = ZVP_UI_TONE_AMBER;
        } else if (rt->live_photo.hd_sync_rc < 0) {
            snprintf(lv_desc, sizeof(lv_desc),
                     ZVP_TR("切 HD 失败 rc=%d", "HD switch failed rc=%d", "Lỗi chuyển HD rc=%d", "HD切替失敗 rc=%d", "เปลี่ยน HD พลาด rc=%d", "Gagal ubah HD rc=%d", "切 HD 失敗 rc=%d"),
                     (int)rt->live_photo.hd_sync_rc);
            lv_tone = ZVP_UI_TONE_AMBER;
        } else if (rt->live_photo.created_count > 0u) {
            snprintf(lv_desc, sizeof(lv_desc),
                     ZVP_TR("已封装 %u 张 · %s", "Created %u clips · %s", "Đã tạo %u · %s", "%u 件作成 · %s", "สร้างแล้ว %u · %s", "Dibuat %u · %s", "已封裝 %u 張 · %s"),
                     (unsigned)rt->live_photo.created_count,
                     zvp_live_preset_label(rt->live_photo.dur_preset));
        } else if (lv_on) {
            snprintf(lv_desc, sizeof(lv_desc),
                     ZVP_TR("HD 自动停录 · %s", "HD auto-stop · %s", "HD tự dừng · %s", "HD自動停止 · %s", "HD หยุดอัตโนมัติ · %s", "HD stop otomatis · %s", "HD 自動停錄 · %s"),
                     zvp_live_preset_label(rt->live_photo.dur_preset));
        } else {
            snprintf(lv_desc, sizeof(lv_desc), "%s · %s",
                     ZVP_TR("待命 (自动切 HD)", "Idle (auto HD)", "Chờ", "待機", "พร้อม", "Siaga", "待命"),
                     zvp_live_preset_label(rt->live_photo.dur_preset));
        }
        zvp_ui_v2_row_set(find_tool_row(ZVP_TOOL_KIND_LIVE_PHOTO), lv_on, false,
                          zvp_live_preset_label(rt->live_photo.dur_preset), lv_tone, lv_desc);
        if (s_tools.sub_live) {
            zvp_ui_v2_subrow_set(&s_tools.live_rows[0], lv_on, false, NULL, ZVP_UI_TONE_GREEN, NULL);
            zvp_ui_v2_subrow_set(&s_tools.live_rows[1], false, false,
                                 zvp_live_preset_label(rt->live_photo.dur_preset), ZVP_UI_TONE_AMBER, NULL);
            zvp_ui_v2_subrow_set(&s_tools.live_rows[2], false, false,
                                 ZVP_TR("预览", "Preview", "Xem", "確認", "ดูภาพ", "Lihat", "預覽"),
                                 ZVP_UI_TONE_AMBER, NULL);
            zvp_ui_v2_set_sub_status(s_tools.live_status_box, s_tools.live_status_lbl, lv_desc, lv_tone);
        }
    }
#endif

#if ZVP_FEAT_FILE_SHARE
    {
        bool sh_ready = (rt->share.state == ZVP_SHARE_READY);
        bool sh_on = sh_ready || rt->share.desired_enabled;
        char sh_desc[64];
        if (sh_ready && rt->share.active_ip[0]) {
            snprintf(sh_desc, sizeof(sh_desc), "%s:%u",
                     rt->share.active_ip, (unsigned)(rt->share.cfg.http_port ? rt->share.cfg.http_port : 8080u));
        } else if (rt->share.desired_enabled) {
            snprintf(sh_desc, sizeof(sh_desc), "%s", ZVP_TR("正在启动 Wi-Fi...", "Starting Wi-Fi...", "Đang bật Wi-Fi...", "Wi-Fi 起動中...", "กำลังเปิด Wi-Fi...", "Menyalakan Wi-Fi...", "正在啟動 Wi-Fi..."));
        } else {
            snprintf(sh_desc, sizeof(sh_desc), "%s", ZVP_TR("Wi-Fi 相册 · SD 下载 · FTP 推送", "Album / SD / FTP", "Ảnh / SD / FTP", "画像 / SD / FTP", "อัลบั้ม / SD / FTP", "Album / SD / FTP", "相簿 / SD 卡 / FTP"));
        }
        zvp_ui_v2_row_set(find_tool_row(ZVP_TOOL_KIND_SHARE), sh_ready, false,
                          sh_ready ? ZVP_TR("运行", "ON", "Bật", "稼働", "เปิด", "ON", "執行")
                                   : (rt->share.desired_enabled ? ZVP_TR("启动中", "BUSY", "Bận", "起動", "เริ่ม", "SIBUK", "啟動中")
                                                                : ZVP_TR("关闭", "OFF", "Tắt", "切", "ปิด", "OFF", "關閉")),
                          sh_ready ? ZVP_UI_TONE_GREEN : (sh_on ? ZVP_UI_TONE_AMBER : ZVP_UI_TONE_NEUTRAL), sh_desc);
        if (s_tools.submode == ZVP_TOOL_SUB_SHARE) {
            zvp_ui_share_subpage_refresh(ui, rt);
        }
    }
#endif
}

static void tools_sync_overlay(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
#if ZVP_FEAT_FOCUS_BRACKET || ZVP_FEAT_FILM_BRACKET || ZVP_FEAT_DOUBLE_EXP
    bool base_ok = rt && !rt->input.menu_visible && !rt->input.lut_drawer_open &&
                   !rt->input.playback_active;
#if ZVP_FEAT_FOCUS_BRACKET
    zvp_ui_fb_hud_sync(ui, base_ok && zvp_fb_is_running(&rt->fb));
#endif
#if ZVP_FEAT_FILM_BRACKET
    zvp_ui_fbrk_hud_sync(ui, base_ok && zvp_fbrk_is_active(&rt->fbrk));
#endif
#if ZVP_FEAT_DOUBLE_EXP
    zvp_ui_dexp_ghost_sync(ui, base_ok && zvp_dexp_ghost_visible(&rt->dexp));
    zvp_ui_dexp_hud_sync(ui, base_ok && zvp_dexp_is_active(&rt->dexp));
#endif
#else
    (void)ui;
    (void)rt;
#endif
}

/* ============================================================================
 * Key Dispatch
 * ========================================================================== */

static bool tools_handle_modal_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
#if ZVP_FEAT_LIVE_PHOTO
    if (s_lpv.open) {
        if (act_mask & (ZVP_ACT_CLOSE_MENU | ZVP_ACT_NAV_ENTER)) {
            lpv_close();
            zvp_ui_refresh(ui);
            return true;
        }
        if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_DIAL_PREV | ZVP_ACT_NAV_UP)) {
            lpv_switch(rt, -1);
            return true;
        }
        if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT | ZVP_ACT_NAV_DOWN)) {
            lpv_switch(rt, 1);
            return true;
        }
        return true;
    }
#endif
#if ZVP_FEAT_ZOOM_LEVER
    if (s_tools.submode == ZVP_TOOL_SUB_AB_ZOOM) {
        return zvp_ui_v2_sub_on_key(ui, s_tools.btn_abz_back, s_tools.abz_rows, 6,
                                    act_mask, tools_exit_to_main);
    }
#endif
#if ZVP_FEAT_RACK_FOCUS
    if (s_tools.submode == ZVP_TOOL_SUB_AB_FOCUS) {
        return zvp_ui_v2_sub_on_key(ui, s_tools.btn_rack_back, s_tools.rack_rows, 5,
                                    act_mask, tools_exit_to_main);
    }
#endif
#if ZVP_FEAT_FOCUS_BRACKET
    if (s_tools.submode == ZVP_TOOL_SUB_FB_CFG) {
        return zvp_ui_fb_subpage_on_key(ui, rt, act_mask);
    }
#endif
#if ZVP_FEAT_FILM_BRACKET
    if (s_tools.submode == ZVP_TOOL_SUB_FBRK_CFG) {
        return zvp_ui_fbrk_subpage_on_key(ui, rt, act_mask);
    }
#endif
#if ZVP_FEAT_DOUBLE_EXP
    if (s_tools.submode == ZVP_TOOL_SUB_DEXP_CFG) {
        return zvp_ui_dexp_subpage_on_key(ui, rt, act_mask);
    }
#endif
#if ZVP_FEAT_SOUND
    if (s_tools.submode == ZVP_TOOL_SUB_SOUND) {
        return zvp_ui_v2_sub_on_key(ui, s_tools.btn_snd_back, s_tools.snd_rows, 4,
                                    act_mask, tools_exit_to_main);
    }
#endif
#if ZVP_FEAT_LIVE_PHOTO
    if (s_tools.submode == ZVP_TOOL_SUB_LIVE) {
        return zvp_ui_v2_sub_on_key(ui, s_tools.btn_live_back, s_tools.live_rows, 3,
                                    act_mask, tools_exit_to_main);
    }
#endif
#if ZVP_FEAT_FILE_SHARE
    if (s_tools.submode == ZVP_TOOL_SUB_SHARE) {
        return zvp_ui_share_subpage_on_key(ui, rt, act_mask);
    }
#endif
    (void)rt;
    return false;
}

static bool tools_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    (void)rt;
    if (s_tools.submode != ZVP_TOOL_SUB_MAIN) {
        return false;
    }
    return zvp_ui_v2_list_on_key(ui, s_tools.main_rows, s_tools.main_count, act_mask);
}

static void tools_on_leave(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)rt;
#if ZVP_FEAT_LIVE_PHOTO
    lpv_close();
#endif
#if ZVP_FEAT_FOCUS_BRACKET
    zvp_ui_fb_reset_state();
#endif
#if ZVP_FEAT_FILM_BRACKET
    zvp_ui_fbrk_reset_state();
#endif
#if ZVP_FEAT_DOUBLE_EXP
    zvp_ui_dexp_reset_state();
#endif
    if (s_tools.submode != ZVP_TOOL_SUB_MAIN) {
        tools_enter_subpage(ui, ZVP_TOOL_SUB_MAIN);
    }
}

static void tools_reset_state(void)
{
#if ZVP_FEAT_LIVE_PHOTO
    lpv_close();
#endif
    s_tools.submode = ZVP_TOOL_SUB_MAIN;
    s_tools.last_main_focus = (s_tools.main_count > 0) ? s_tools.main_rows[0].row : NULL;
#if ZVP_FEAT_FOCUS_BRACKET
    zvp_ui_fb_reset_state();
#endif
#if ZVP_FEAT_FILM_BRACKET
    zvp_ui_fbrk_reset_state();
#endif
#if ZVP_FEAT_DOUBLE_EXP
    zvp_ui_dexp_reset_state();
#endif
}

const zvp_ui_page_ops_t g_zvp_ui_page_tools = {
    .build             = tools_build,
    .build_layers      = tools_build_layers,
    .refresh           = tools_refresh,
    .sync_overlay      = tools_sync_overlay,
    .get_initial_focus = tools_initial_focus,
    .on_key            = tools_on_key,
    .handle_modal_key  = tools_handle_modal_key,
    .on_leave          = tools_on_leave,
    .reset_state       = tools_reset_state,
};
