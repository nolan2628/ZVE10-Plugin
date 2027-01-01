#include "zvp_ui_internal.h"
#if ZVP_FEAT_COLOR_CAL
#include "zvp_color_cal.h"
#endif
#if ZVP_FEAT_ASPECT
#include "zvp_aspect.h"
#endif
#if ZVP_FEAT_PB_FOCUS
#include "zvp_pb_focus.h"
#endif

typedef enum {
    ZVP_DISP_MODE_LIST = 0,
#if ZVP_FEAT_COLOR_CAL
    ZVP_DISP_MODE_CAL_SUB,
    ZVP_DISP_MODE_CAL_LIVE,
    ZVP_DISP_MODE_MON_PICKER,
#endif
#if ZVP_FEAT_ASPECT
    ZVP_DISP_MODE_ASPECT_SUB,
    ZVP_DISP_MODE_ASPECT_LIVE,
#endif
#if ZVP_FEAT_POSE_GUIDE
    ZVP_DISP_MODE_POSE_SUB,
#endif
} zvp_disp_mode_t;

typedef enum {
#if ZVP_FEAT_COLOR_CAL
    ZVP_DISP_ROW_CAL = 0,
    ZVP_DISP_ROW_MON,
#endif
#if ZVP_FEAT_ASPECT
    ZVP_DISP_ROW_ASPECT,
#endif
#if ZVP_FEAT_POSE_GUIDE
    ZVP_DISP_ROW_POSE,
#endif
#if ZVP_FEAT_PALETTE
    ZVP_DISP_ROW_PALETTE,
#endif
#if ZVP_FEAT_PB_FOCUS
    ZVP_DISP_ROW_PBFOCUS,
#endif
    ZVP_DISP_ROW_COUNT
} zvp_disp_row_id_t;

typedef struct zvp_disp_ui_ctx {
    zvp_disp_mode_t mode;

    /* Display 统一主列表 */
    lv_obj_t        *list;
    zvp_ui_v2_row_t  rows[ZVP_DISP_ROW_COUNT];

#if ZVP_FEAT_COLOR_CAL
    /* Color Cal 二级设置菜单 */
    lv_obj_t           *sub_cal;
    lv_obj_t           *btn_cal_back;
    lv_obj_t           *cal_list;
    zvp_ui_v2_subrow_t  cal_rows[5];
    lv_obj_t           *cal_status_box;
    lv_obj_t           *cal_status_lbl;

    /* 监看还原模式选择器（PP 伽马对应模式网格 + 伪色开关） */
    lv_obj_t *mon_picker;
    lv_obj_t *btn_mon_picker_back;
    lv_obj_t *mon_picker_btns[ZVP_CAL_MON_COUNT + 1];
    lv_obj_t *mon_picker_lbls[ZVP_CAL_MON_COUNT + 1];
    int       mon_picker_sel;
#endif
#if ZVP_FEAT_ASPECT
    /* Aspect Ratio 二级设置菜单 */
    lv_obj_t           *sub_aspect;
    lv_obj_t           *btn_asp_back;
    lv_obj_t           *asp_list;
    zvp_ui_v2_subrow_t  asp_rows[6];
    lv_obj_t           *asp_status_box;
    lv_obj_t           *asp_status_lbl;
#endif

#if ZVP_FEAT_COLOR_CAL
    /* 透明屏幕校色工作台 (cal_live) */
    lv_obj_t *wb_topbar;
    lv_obj_t *btn_wb_back;
    lv_obj_t *btn_wb_enable;
    lv_obj_t *lbl_wb_enable;
    lv_obj_t *btn_wb_bright;
    lv_obj_t *lbl_wb_bright;
    lv_obj_t *btn_wb_preset;
    lv_obj_t *lbl_wb_preset;
    lv_obj_t *btn_wb_cmp;
    lv_obj_t *lbl_wb_cmp;

    lv_obj_t *drawer_bright;
    lv_obj_t *bright_btns[ZVP_CAL_BRIGHT_COUNT];
    lv_obj_t *bright_lbls[ZVP_CAL_BRIGHT_COUNT];
    lv_obj_t *bright_inds[ZVP_CAL_BRIGHT_COUNT];
    lv_obj_t *bright_dots[ZVP_CAL_BRIGHT_COUNT];

    lv_obj_t *drawer_preset;
    lv_obj_t *preset_btns[ZVP_CAL_PRESET_COUNT];
    lv_obj_t *preset_lbls[ZVP_CAL_PRESET_COUNT];
    lv_obj_t *preset_inds[ZVP_CAL_PRESET_COUNT];
    lv_obj_t *drawer_backdrop;

    lv_obj_t *ruler_bar;
    lv_obj_t *btn_single_zero;
    lv_obj_t *lbl_ruler_name;
    lv_obj_t *lbl_ruler_val;
    zvp_ui_ruler_t ruler;
    lv_obj_t *btn_reset_bright;
    lv_obj_t *lbl_reset_bright_ico;
    lv_obj_t *lbl_reset_bright_txt;

    lv_obj_t *param_dock;
    lv_obj_t *param_btns[ZVP_CAL_PARAM_COUNT];
    lv_obj_t *param_names[ZVP_CAL_PARAM_COUNT];
    lv_obj_t *param_vals[ZVP_CAL_PARAM_COUNT];
    lv_obj_t *param_dots[ZVP_CAL_PARAM_COUNT];
    lv_obj_t *param_inds[ZVP_CAL_PARAM_COUNT];

    zvp_cal_param_t sel_param;
    uint8_t         open_drawer; /* 0=无, 1=亮度档位, 2=校色预设 */
    bool            peeking;
#endif
} zvp_disp_ui_ctx_t;

static zvp_disp_ui_ctx_t s_disp;

/* ============================================================================
 * 校色工作台操作动作
 * ========================================================================== */

static void sync_cal_layers_visibility(const zvp_runtime_t *rt)
{
#if ZVP_FEAT_COLOR_CAL
    bool show_wb = rt && rt->input.menu_visible && (s_disp.mode == ZVP_DISP_MODE_CAL_LIVE);
    bool show_outer = show_wb && !s_disp.peeking;

    zvp_ui_set_hidden_if_changed(s_disp.wb_topbar, !show_outer);
    zvp_ui_set_hidden_if_changed(s_disp.drawer_bright, !(show_outer && s_disp.open_drawer == 1u));
    zvp_ui_set_hidden_if_changed(s_disp.drawer_preset, !(show_outer && s_disp.open_drawer == 2u));
    zvp_ui_set_hidden_if_changed(s_disp.drawer_backdrop, !(show_outer && s_disp.open_drawer != 0u));
    zvp_ui_set_hidden_if_changed(s_disp.ruler_bar, !show_wb);
    zvp_ui_set_hidden_if_changed(s_disp.param_dock, !show_outer);
#else
    (void)rt;
#endif
}

static lv_obj_t *display_first_bento_card(void)
{
    return (ZVP_DISP_ROW_COUNT > 0) ? s_disp.rows[0].row : NULL;
}

static void display_enter_mode(zvp_ui_t *ui, zvp_disp_mode_t mode)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    zvp_disp_mode_t prev = s_disp.mode;
    s_disp.mode = mode;
#if ZVP_FEAT_COLOR_CAL
    s_disp.open_drawer = 0u;
    s_disp.peeking = false;

    if (prev == ZVP_DISP_MODE_CAL_LIVE && mode != ZVP_DISP_MODE_CAL_LIVE &&
        rt && rt->color_cal.compare_original) {
        (void)zvp_color_cal_toggle_compare(&rt->color_cal, zvp_monotonic_ms());
    }
#endif

    zvp_ui_set_hidden_if_changed(s_disp.list, mode != ZVP_DISP_MODE_LIST);
#if ZVP_FEAT_COLOR_CAL
    zvp_ui_set_hidden_if_changed(s_disp.sub_cal, mode != ZVP_DISP_MODE_CAL_SUB);
    zvp_ui_set_hidden_if_changed(s_disp.mon_picker, mode != ZVP_DISP_MODE_MON_PICKER);
#endif
#if ZVP_FEAT_ASPECT
    zvp_ui_set_hidden_if_changed(s_disp.sub_aspect, mode != ZVP_DISP_MODE_ASPECT_SUB);
#endif

#if ZVP_FEAT_COLOR_CAL
    if (mode == ZVP_DISP_MODE_CAL_SUB) {
#if ZVP_FEAT_ASPECT
        zvp_ui_aspect_workbench_show(ui, rt, false);
#endif
#if ZVP_FEAT_POSE_GUIDE
        zvp_ui_pose_subpage_show(ui, rt, false);
#endif
        zvp_ui_set_workbench_active(ui, false);
        zvp_ui_shell_set_submode(ui, true);
        sync_cal_layers_visibility(rt);
        zvp_ui_refresh(ui);
        zvp_ui_set_focus_obj(ui, s_disp.cal_rows[0].row);
        return;
    }
    if (mode == ZVP_DISP_MODE_CAL_LIVE) {
        if (rt) {
            (void)zvp_color_cal_sync_external_bright(&rt->color_cal, zvp_monotonic_ms());
        }
#if ZVP_FEAT_ASPECT
        zvp_ui_aspect_workbench_show(ui, rt, false);
#endif
        zvp_ui_set_workbench_active(ui, true);
        sync_cal_layers_visibility(rt);
        zvp_ui_refresh(ui);
        zvp_ui_set_focus_obj(ui, s_disp.param_btns[s_disp.sel_param]);
        return;
    }
    if (mode == ZVP_DISP_MODE_MON_PICKER) {
        s_disp.mon_picker_sel = (rt && rt->color_cal.monitor_lut < ZVP_CAL_MON_COUNT)
                                    ? (int)rt->color_cal.monitor_lut : 0;
        zvp_ui_set_workbench_active(ui, false);
        zvp_ui_shell_set_submode(ui, true);
        sync_cal_layers_visibility(rt);
        zvp_ui_refresh(ui);
        if (s_disp.mon_picker_btns[s_disp.mon_picker_sel]) {
            zvp_ui_set_focus_obj(ui, s_disp.mon_picker_btns[s_disp.mon_picker_sel]);
        }
        return;
    }
#endif
#if ZVP_FEAT_ASPECT
    if (mode == ZVP_DISP_MODE_ASPECT_SUB) {
        zvp_ui_aspect_workbench_show(ui, rt, false);
#if ZVP_FEAT_POSE_GUIDE
        zvp_ui_pose_subpage_show(ui, rt, false);
#endif
        zvp_ui_set_workbench_active(ui, false);
        zvp_ui_shell_set_submode(ui, true);
        sync_cal_layers_visibility(rt);
        zvp_ui_refresh(ui);
        zvp_ui_set_focus_obj(ui, s_disp.asp_rows[0].row);
        return;
    }
    if (mode == ZVP_DISP_MODE_ASPECT_LIVE) {
        sync_cal_layers_visibility(rt);
        zvp_ui_aspect_workbench_show(ui, rt, true);
        return;
    }
#endif
#if ZVP_FEAT_POSE_GUIDE
    if (mode == ZVP_DISP_MODE_POSE_SUB) {
        sync_cal_layers_visibility(rt);
#if ZVP_FEAT_ASPECT
        zvp_ui_aspect_workbench_show(ui, rt, false);
#endif
        zvp_ui_set_workbench_active(ui, false);
        zvp_ui_shell_set_submode(ui, true);
        zvp_ui_pose_subpage_show(ui, rt, true);
        zvp_ui_refresh(ui);
        lv_obj_t *pf = zvp_ui_pose_subpage_initial_focus();
        if (pf) zvp_ui_set_focus_obj(ui, pf);
        return;
    }
#endif
    sync_cal_layers_visibility(rt);
#if ZVP_FEAT_ASPECT
    zvp_ui_aspect_workbench_show(ui, rt, false);
#endif
#if ZVP_FEAT_POSE_GUIDE
    zvp_ui_pose_subpage_show(ui, rt, false);
#endif
    zvp_ui_shell_set_submode(ui, false);
    zvp_ui_set_workbench_active(ui, false);
    zvp_ui_refresh(ui);
    lv_obj_t *back_focus = display_first_bento_card();
#if ZVP_FEAT_COLOR_CAL
    if (prev == ZVP_DISP_MODE_CAL_SUB || prev == ZVP_DISP_MODE_CAL_LIVE) {
        back_focus = s_disp.rows[ZVP_DISP_ROW_CAL].row;
    } else if (prev == ZVP_DISP_MODE_MON_PICKER) {
        back_focus = s_disp.rows[ZVP_DISP_ROW_MON].row;
    }
#endif
#if ZVP_FEAT_ASPECT
    if (prev == ZVP_DISP_MODE_ASPECT_SUB || prev == ZVP_DISP_MODE_ASPECT_LIVE) {
        back_focus = s_disp.rows[ZVP_DISP_ROW_ASPECT].row;
    }
#endif
#if ZVP_FEAT_POSE_GUIDE
    if (prev == ZVP_DISP_MODE_POSE_SUB) {
        back_focus = s_disp.rows[ZVP_DISP_ROW_POSE].row;
    }
#endif
    (void)prev;
    if (back_focus) {
        zvp_ui_set_focus_obj(ui, back_focus);
    }
}

#if ZVP_FEAT_COLOR_CAL || ZVP_FEAT_ASPECT || ZVP_FEAT_POSE_GUIDE
static void display_exit_workbench(zvp_ui_t *ui)
{
    display_enter_mode(ui, ZVP_DISP_MODE_LIST);
}
#endif

#if ZVP_FEAT_COLOR_CAL
static void trigger_cal_toggle_enable(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    int rc = zvp_color_cal_set_enabled(&rt->color_cal, !rt->color_cal.enabled,
                                       true, zvp_monotonic_ms());
    zvp_logf("[cal] enable(%s) -> %d rc=%d", src ? src : "?",
             rt->color_cal.enabled ? 1 : 0, rc);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_cal_step_param_ex(zvp_runtime_t *rt, int delta, bool sync_sources,
                                      bool log_step, const char *src)
{
    if (!rt) return;
    if ((uint32_t)s_disp.sel_param >= ZVP_CAL_PARAM_COUNT) {
        s_disp.sel_param = ZVP_CAL_PARAM_TEMP;
    }
    int rc = zvp_color_cal_step_param_ex(&rt->color_cal, s_disp.sel_param, delta,
                                          sync_sources, zvp_monotonic_ms());
    if (log_step) {
        zvp_logf("[cal] step(%s) p=%u d=%d rc=%d", src ? src : "?",
                 (unsigned)s_disp.sel_param, delta, rc);
    }
    zvp_ui_refresh(&rt->ui);
}

static void trigger_cal_step_param(zvp_runtime_t *rt, int delta, const char *src)
{
    trigger_cal_step_param_ex(rt, delta, true, true, src);
}

static void trigger_cal_zero_single(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    int32_t cur_v = (int32_t)rt->color_cal.params.vals[s_disp.sel_param];
    if (cur_v != 0) {
        trigger_cal_step_param(rt, -cur_v, src ? src : "zero_single");
    }
}

static void on_cal_ruler_step(int32_t delta, void *ud)
{
    (void)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    bool dragging = s_disp.ruler.dragging;
    trigger_cal_step_param_ex(rt, (int)delta, !dragging, !dragging, "wb_ruler");
}

static void on_cal_ruler_peek(bool peeking, void *ud)
{
    (void)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    s_disp.peeking = peeking;
    if (!peeking && rt) {
        zvp_color_cal_flush_sources(&rt->color_cal);
    }
    sync_cal_layers_visibility(rt);
}

static void on_cal_sub_back(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt) display_enter_mode(&rt->ui, ZVP_DISP_MODE_LIST);
}

static void on_cal_sub_enable(void *ud)
{
    (void)ud;
    trigger_cal_toggle_enable(zvp_runtime_get(), "cal_sub");
}

static void on_cal_sub_preset(int delta, void *ud)
{
    (void)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    int idx = (int)rt->color_cal.preset_idx + delta;
    while (idx < 0) idx += ZVP_CAL_PRESET_COUNT;
    idx %= ZVP_CAL_PRESET_COUNT;
    (void)zvp_color_cal_select_preset(&rt->color_cal, (uint8_t)idx, true, zvp_monotonic_ms());
    zvp_ui_refresh(&rt->ui);
}

static void on_cal_sub_bright(int delta, void *ud)
{
    (void)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    int lv = (int)rt->color_cal.active_bright + delta;
    while (lv < 0) lv += ZVP_CAL_BRIGHT_COUNT;
    lv %= ZVP_CAL_BRIGHT_COUNT;
    (void)zvp_color_cal_select_bright(&rt->color_cal, (uint8_t)lv, true, true, zvp_monotonic_ms());
    zvp_ui_refresh(&rt->ui);
}

static void on_cal_sub_open_wb(void *ud)
{
    (void)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt) display_enter_mode(&rt->ui, ZVP_DISP_MODE_CAL_LIVE);
}

static void on_cal_sub_reset(void *ud)
{
    (void)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    (void)zvp_color_cal_reset_params(&rt->color_cal, true, zvp_monotonic_ms());
    zvp_ui_refresh(&rt->ui);
}
#endif

#if ZVP_FEAT_ASPECT
static void on_asp_sub_back(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt) display_enter_mode(&rt->ui, ZVP_DISP_MODE_LIST);
}

static void on_asp_sub_enable(void *ud)
{
    (void)ud;
    zvp_ui_aspect_toggle_enable(zvp_runtime_get(), "asp_sub");
}

static void on_asp_sub_preset(int delta, void *ud)
{
    (void)ud;
    zvp_ui_aspect_cycle_preset(zvp_runtime_get(), delta, "asp_sub");
}

static void on_asp_sub_style(int delta, void *ud)
{
    (void)ud;
    zvp_ui_aspect_cycle_style(zvp_runtime_get(), delta, "asp_sub");
}

static void on_asp_sub_guide(int delta, void *ud)
{
    (void)ud;
    zvp_ui_aspect_cycle_guide(zvp_runtime_get(), delta, "asp_sub");
}

static void on_asp_sub_par(int delta, void *ud)
{
    (void)ud;
    zvp_ui_aspect_cycle_par(zvp_runtime_get(), delta, "asp_sub");
}

static void on_asp_sub_open_wb(void *ud)
{
    (void)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt) display_enter_mode(&rt->ui, ZVP_DISP_MODE_ASPECT_LIVE);
}
#endif

static void on_disp_row_press(void *ud)
{
    zvp_disp_row_id_t id = (zvp_disp_row_id_t)(uintptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_disp.rows[id].row);
    switch (id) {
#if ZVP_FEAT_COLOR_CAL
        case ZVP_DISP_ROW_CAL:
            display_enter_mode(&rt->ui, ZVP_DISP_MODE_CAL_SUB);
            break;
        case ZVP_DISP_ROW_MON:
            display_enter_mode(&rt->ui, ZVP_DISP_MODE_MON_PICKER);
            break;
#endif
#if ZVP_FEAT_ASPECT
        case ZVP_DISP_ROW_ASPECT:
            display_enter_mode(&rt->ui, ZVP_DISP_MODE_ASPECT_LIVE);
            break;
#endif
#if ZVP_FEAT_POSE_GUIDE
        case ZVP_DISP_ROW_POSE:
            display_enter_mode(&rt->ui, ZVP_DISP_MODE_POSE_SUB);
            break;
#endif
#if ZVP_FEAT_PALETTE
        case ZVP_DISP_ROW_PALETTE:
            zvp_ui_toggle_palette(&rt->ui, "display_list");
            break;
#endif
#if ZVP_FEAT_PB_FOCUS
        case ZVP_DISP_ROW_PBFOCUS:
            rt->pb_focus_enabled = !rt->pb_focus_enabled;
            zvp_pb_focus_set_enabled(rt->pb_focus_enabled);
            zvp_runtime_save_prefs();
            zvp_logf("[pbf] toggle(display_list) -> %d", rt->pb_focus_enabled ? 1 : 0);
            zvp_ui_refresh(&rt->ui);
            break;
#endif
        default:
            break;
    }
}

#if ZVP_FEAT_COLOR_CAL
#define ZVP_MON_PICKER_FC_IDX  ((int)ZVP_CAL_MON_COUNT)
#define ZVP_MON_PICKER_ITEMS   ((int)ZVP_CAL_MON_COUNT + 1)

static void on_mon_picker_item_clicked(lv_event_t *e)
{
    uint8_t idx = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || (int)idx > ZVP_MON_PICKER_FC_IDX) return;
    if ((int)idx == ZVP_MON_PICKER_FC_IDX) {
        bool next = !rt->color_cal.false_color;
        (void)zvp_color_cal_set_false_color(&rt->color_cal, next, true, zvp_monotonic_ms());
        zvp_logf("[cal] false_color -> %d (%s)", next ? 1 : 0, next ? "on" : "off");
        display_enter_mode(&rt->ui, ZVP_DISP_MODE_LIST);
        return;
    }
    (void)zvp_color_cal_set_monitor_lut(&rt->color_cal, idx, true, zvp_monotonic_ms());
    zvp_logf("[cal] monitor_lut -> %u (%s)", (unsigned)idx,
             zvp_cal_monitor_label(idx, true));
    display_enter_mode(&rt->ui, ZVP_DISP_MODE_LIST);
}

static void on_mon_picker_back_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    display_enter_mode(&rt->ui, ZVP_DISP_MODE_LIST);
}
#endif

#if ZVP_FEAT_COLOR_CAL
/* 工作台顶栏与抽屉回调 */
static void on_wb_back_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt) display_exit_workbench(&rt->ui);
}

static void on_wb_enable_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt) {
        s_disp.open_drawer = 0u;
        trigger_cal_toggle_enable(rt, "wb_top");
    }
}

static void on_wb_bright_toggle_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    s_disp.open_drawer = (s_disp.open_drawer == 1u) ? 0u : 1u;
    sync_cal_layers_visibility(rt);
    zvp_ui_refresh(&rt->ui);
}

static void on_wb_preset_toggle_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    s_disp.open_drawer = (s_disp.open_drawer == 2u) ? 0u : 2u;
    sync_cal_layers_visibility(rt);
    zvp_ui_refresh(&rt->ui);
}

static void on_wb_backdrop_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    s_disp.open_drawer = 0u;
    sync_cal_layers_visibility(rt);
    if (rt) {
        zvp_ui_refresh(&rt->ui);
    }
}

static void on_wb_cmp_event(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        s_disp.open_drawer = 0u;
        if (!rt->color_cal.compare_original) {
            (void)zvp_color_cal_toggle_compare(&rt->color_cal, zvp_monotonic_ms());
            zvp_ui_refresh(&rt->ui);
        }
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        if (rt->color_cal.compare_original) {
            (void)zvp_color_cal_toggle_compare(&rt->color_cal, zvp_monotonic_ms());
            zvp_ui_refresh(&rt->ui);
        }
    }
}

static void on_wb_bright_item_clicked(lv_event_t *e)
{
    uint8_t lv = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || lv >= ZVP_CAL_BRIGHT_COUNT) return;
    (void)zvp_color_cal_select_bright(&rt->color_cal, lv, true, true, zvp_monotonic_ms());
    s_disp.open_drawer = 0u;
    sync_cal_layers_visibility(rt);
    zvp_ui_set_focus_obj(&rt->ui, s_disp.btn_wb_bright);
    zvp_ui_refresh(&rt->ui);
}

static void on_wb_preset_item_clicked(lv_event_t *e)
{
    uint8_t idx = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || idx >= ZVP_CAL_PRESET_COUNT) return;
    (void)zvp_color_cal_select_preset(&rt->color_cal, idx, true, zvp_monotonic_ms());
    s_disp.open_drawer = 0u;
    sync_cal_layers_visibility(rt);
    zvp_ui_set_focus_obj(&rt->ui, s_disp.btn_wb_preset);
    zvp_ui_refresh(&rt->ui);
}

static void on_wb_single_zero_clicked(lv_event_t *e)
{
    (void)e;
    trigger_cal_zero_single(zvp_runtime_get(), "wb_single_zero");
}

static void on_wb_reset_bright_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    (void)zvp_color_cal_reset_params(&rt->color_cal, true, zvp_monotonic_ms());
    zvp_logf("[cal] reset_bright -> lv=%u", (unsigned)rt->color_cal.active_bright);
    zvp_ui_refresh(&rt->ui);
}

static void on_wb_param_clicked(lv_event_t *e)
{
    uint32_t idx = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || idx >= ZVP_CAL_PARAM_COUNT) return;
    s_disp.sel_param = (zvp_cal_param_t)idx;
    s_disp.open_drawer = 0u;
    zvp_ui_set_focus_obj(&rt->ui, s_disp.param_btns[idx]);
    zvp_ui_refresh(&rt->ui);
}

static lv_obj_t *make_b1_top_slot(lv_obj_t *parent, int32_t x, int32_t w,
                                  const char *txt, lv_event_cb_t cb,
                                  lv_obj_t **out_lbl)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_pos(b, x, 0);
    lv_obj_set_size(b, w, 55);
    zvp_ui_style_frameless_item(b);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *lbl = zvp_ui_make_label(b, txt, &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_set_width(lbl, w - 8);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(lbl);
    if (out_lbl) *out_lbl = lbl;
    return b;
}

static void build_drawer_row(lv_obj_t *drawer, uint32_t count,
                             const char *const *labels,
                             lv_event_cb_t cb,
                             lv_obj_t **out_btns, lv_obj_t **out_lbls,
                             lv_obj_t **out_inds, lv_obj_t **out_dots)
{
    int32_t cell_w = 640 / (int32_t)count;
    for (uint32_t i = 0u; i < count; ++i) {
        int32_t bx = (int32_t)i * cell_w;
        int32_t bw = (i + 1u == count) ? (640 - bx) : cell_w;
        lv_obj_t *b = lv_button_create(drawer);
        lv_obj_set_pos(b, bx, 0);
        lv_obj_set_size(b, bw, 51);
        zvp_ui_style_frameless_item(b);
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);

        lv_obj_t *lbl = zvp_ui_make_label(b, labels ? labels[i] : "", &zvp_font_zh18, ZVP_COLOR_TEXT_SUB_B1);
        lv_obj_center(lbl);

        lv_obj_t *ind = lv_obj_create(b);
        lv_obj_set_pos(ind, 8, 49);
        lv_obj_set_size(ind, bw - 16, 2);
        lv_obj_set_style_bg_color(ind, ZVP_COLOR_FOCUS_AMBER, 0);
        lv_obj_set_style_bg_opa(ind, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(ind, 0, 0);
        lv_obj_clear_flag(ind, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(ind, LV_OBJ_FLAG_HIDDEN);

        if (out_dots) {
            lv_obj_t *dot = lv_obj_create(b);
            lv_obj_set_pos(dot, bw - 14, 8);
            lv_obj_set_size(dot, 5, 5);
            lv_obj_set_style_bg_color(dot, ZVP_COLOR_FOCUS_AMBER, 0);
            lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(dot, 0, 0);
            lv_obj_set_style_radius(dot, 0, 0);
            lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_flag(dot, LV_OBJ_FLAG_HIDDEN);
            out_dots[i] = dot;
        }

        out_btns[i] = b;
        out_lbls[i] = lbl;
        out_inds[i] = ind;
    }
    (void)zvp_ui_make_divider(drawer, 0, 51, ZVP_SCREEN_WIDTH, 1, ZVP_UI_OPA_B1_DIVIDER);
}
#endif /* ZVP_FEAT_COLOR_CAL */

#if ZVP_FEAT_POSE_GUIDE
static void pose_unlock_dexp_and_open(void *ud)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    (void)ud;
    if (!rt) return;
#if ZVP_FEAT_DOUBLE_EXP
    if (zvp_dexp_is_active(&rt->dexp)) {
        (void)zvp_dexp_cancel(&rt->dexp, ZVP_DEXP_ERR_CANCELED);
    }
#endif
    display_enter_mode(&rt->ui, ZVP_DISP_MODE_POSE_SUB);
}

static void on_pose_row_locked(void *ud)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    (void)ud;
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_disp.rows[ZVP_DISP_ROW_POSE].row);
    zvp_ui_v2_lock_desc_t d;
    memset(&d, 0, sizeof(d));
    d.title = ZVP_TR("无法打开: 姿势引导", "Cannot Open: Pose Guide", "Khong mo duoc: Pose Guide", "開けません: ポーズガイド", "เปิดไม่ได้: ไกด์ท่าโพส", "Terkunci: Panduan Pose", "無法開啟: 姿勢引導");
    d.why = ZVP_TR("双重曝光当前正使用全屏叠影图层。", "Double Exposure is currently using the full-screen overlay.", "Phơi kép đang dùng lớp phủ toàn màn hình.", "多重露光がオーバーレイを使用中です。", "ภาพซ้อนกำลังใช้เลเยอร์เต็มหน้าจออยู่", "Eksposur Ganda sedang memakai overlay.", "雙重曝光目前正使用全螢幕疊影圖層。");
    d.guide_hdr = ZVP_TR("解锁并启用姿势引导：", "To unlock & use Pose Guide:", "Cách mở khóa:", "解除方法:", "วิธีปลดล็อก:", "Cara buka kunci:", "解鎖並啟用姿勢引導：");
    d.guide1 = ZVP_TR("1. 退出双重曝光武装状态（或点下方按钮）。", "1. Disarm Double Exposure (or tap below).", "1. Tắt Phơi kép (hoặc bấm dưới).", "1. 多重露光を解除 (または下のボタン)。", "1. ปิดภาพซ้อนก่อน (หรือกดด้านล่าง)", "1. Nonaktifkan Eksposur Ganda (atau ketuk).", "1. 退出雙重曝光武裝（或點下方按鈕）。");
    d.guide2 = ZVP_TR("2. 从 Tools -> Double Exposure 或下方即可切换。", "2. Switch back from Tools anytime when ready.", "2. Bật lại ở Tools khi cần.", "2. 必要に応じて Tools から再設定できます。", "2. เปิดกลับที่ Tools ได้ทุกเมื่อ", "2. Bisa dibuka lagi di Tools kapan saja.", "2. 可隨時於 Tools 重新切換。");
    d.note_red = ZVP_TR("提示: 姿势引导与双重曝光共享全屏叠影层，不可同时开。", "Note: Pose Guide & Double Exposure share one overlay layer.", "Lưu ý: Dùng chung lớp phủ nên không bật cùng lúc.", "注意: 全画面レイヤー共有のため併用できません。", "หมายเหตุ: ใช้เลเยอร์ทับซ้อนร่วมกัน จึงเปิดพร้อมกันไม่ได้", "Catatan: Berbagi layar overlay yang sama.", "提示: 姿勢引導與雙重曝光共用全螢幕疊影層。");
    d.action_lbl = ZVP_TR("退出双重曝光并打开", "Disarm Double Exp & Open", "Tắt Phơi kép & mở", "多重露光を解除して開く", "ปิดภาพซ้อนและเปิด", "Matikan Eksposur & Buka", "退出雙重曝光並開啟");
    d.on_action = pose_unlock_dexp_and_open;
    zvp_ui_v2_show_lock_popup(&rt->ui, &d);
}
#endif

static void display_build(zvp_ui_t *ui, lv_obj_t *page)
{
    (void)ui;
    memset(&s_disp, 0, sizeof(s_disp));
    s_disp.mode = ZVP_DISP_MODE_LIST;

    bool has_scroll = ((int)ZVP_DISP_ROW_COUNT > 5);
    s_disp.list = zvp_ui_v2_list_create(page, 0, 0, ZVP_SCREEN_WIDTH, 352, 8, has_scroll);

#if ZVP_FEAT_COLOR_CAL
    zvp_ui_v2_make_row(
        s_disp.list,
        ZVP_TR("屏幕校色", "Color Cal", "Cân màu", "液晶キャリブ", "ปรับสีจอ", "Kalibrasi", "螢幕校色"),
        ZVP_TR("自定义屏幕 RGB、伽马与亮度档位", "Custom LCD RGB, Gamma & Brightness", "RGB, Gamma & Độ sáng", "RGB・ガンマ・明るさ", "RGB แกมมา และความสว่าง", "RGB, Gamma & Kecerahan", "自訂螢幕 RGB、伽馬與亮度"),
        false, true, true, has_scroll,
        on_disp_row_press, NULL, (void *)(uintptr_t)ZVP_DISP_ROW_CAL,
        &s_disp.rows[ZVP_DISP_ROW_CAL]);

    zvp_ui_v2_make_row(
        s_disp.list,
        ZVP_TR("监看还原", "Monitor LUT", "LUT Xem", "モニタLUT", "LUT จอ", "LUT Monitor", "監看還原"),
        ZVP_TR("Log 还原辅助与伪色曝光监测", "View LUT assist & False Color overlay", "Hỗ trợ LUT & False Color", "Log補助とフォルスカラー", "ตัวช่วย LUT และสีหลอก", "Bantu LUT & False Color", "Log 還原輔助與偽色曝監"),
        false, true, true, has_scroll,
        on_disp_row_press, NULL, (void *)(uintptr_t)ZVP_DISP_ROW_MON,
        &s_disp.rows[ZVP_DISP_ROW_MON]);
#endif

#if ZVP_FEAT_ASPECT
    zvp_ui_v2_make_row(
        s_disp.list,
        ZVP_TR("纵横比遮罩", "Aspect Ratio", "Tỷ lệ khung", "アスペクト枠", "กรอบสัดส่วน", "Rasio Aspek", "縱橫比遮罩"),
        ZVP_TR("画幅遮罩线与构图参考线", "Frame mask lines & composition guide", "Khung tỷ lệ & đường dẫn", "アスペクト枠・ガイド", "เส้นกรอบและไกด์จัดองค์ประกอบ", "Garis rasio & panduan", "畫幅遮罩線與構圖參考線"),
        false, true, true, has_scroll,
        on_disp_row_press, NULL, (void *)(uintptr_t)ZVP_DISP_ROW_ASPECT,
        &s_disp.rows[ZVP_DISP_ROW_ASPECT]);
#endif

#if ZVP_FEAT_POSE_GUIDE
    zvp_ui_v2_make_row(
        s_disp.list,
        ZVP_TR("姿势引导", "Pose Guide", "Dáng mẫu", "ポーズガイド", "ไกด์ท่าโพส", "Panduan Pose", "姿勢引導"),
        ZVP_TR("构图线稿模板与 SD 卡图库导入", "Composition templates & SD image loader", "Mẫu dáng & nhập từ SD", "構図テンプレート・SD読込", "แม่แบบท่าโพสจาก SD", "Templat pose & muat SD", "構圖線稿範本與 SD 卡匯入"),
        false, true, true, has_scroll,
        on_disp_row_press, NULL, (void *)(uintptr_t)ZVP_DISP_ROW_POSE,
        &s_disp.rows[ZVP_DISP_ROW_POSE]);
    s_disp.rows[ZVP_DISP_ROW_POSE].on_locked = on_pose_row_locked;
#endif

#if ZVP_FEAT_PALETTE
    zvp_ui_v2_make_row(
        s_disp.list,
        ZVP_TR("调色盘浮窗", "Color Pad", "Bảng màu", "カラーパッド", "พาเลตต์สี", "Palet Warna", "調色盤浮窗"),
        ZVP_TR("屏幕实时调色盘 (长按 Fn 键快速呼出)", "On-screen palette drawer (Hold Fn to open)", "Bảng màu nhanh (Giữ Fn)", "Fn長押しでパレット表示", "พาเลตต์สีสด (กด Fn ค้าง)", "Palet warna cepat (Tahan Fn)", "螢幕即時調色盤 (長按 Fn 撥出)"),
        true, false, false, has_scroll,
        on_disp_row_press, NULL, (void *)(uintptr_t)ZVP_DISP_ROW_PALETTE,
        &s_disp.rows[ZVP_DISP_ROW_PALETTE]);
#endif

#if ZVP_FEAT_PB_FOCUS
    zvp_ui_v2_make_row(
        s_disp.list,
        ZVP_TR("回放对焦框", "PB Focus Box", "Khung AF", "再生AF枠", "กรอบ AF", "Kotak AF PB", "重播對焦框"),
        ZVP_TR("回放照片时叠加显示合焦点框", "Show AF focus point overlay during Playback", "Hiện điểm nét khi xem lại", "再生時に合焦点を表示", "แสดงจุดโฟกัสตอนดูภาพ", "Tandai titik fokus saat playback", "重播照片時顯示合焦點框"),
        true, false, false, has_scroll,
        on_disp_row_press, NULL, (void *)(uintptr_t)ZVP_DISP_ROW_PBFOCUS,
        &s_disp.rows[ZVP_DISP_ROW_PBFOCUS]);
#endif

#if ZVP_FEAT_COLOR_CAL
    /* Color Cal 二级菜单 (0,0,640,397) */
    s_disp.sub_cal = lv_obj_create(page);
    lv_obj_set_pos(s_disp.sub_cal, 0, 0);
    lv_obj_set_size(s_disp.sub_cal, ZVP_SCREEN_WIDTH, 397);
    lv_obj_set_style_bg_color(s_disp.sub_cal, ZVP_COLOR_M1_CANVAS, 0);
    lv_obj_set_style_bg_opa(s_disp.sub_cal, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_disp.sub_cal, 0, 0);
    lv_obj_set_style_radius(s_disp.sub_cal, 0, 0);
    lv_obj_set_style_pad_all(s_disp.sub_cal, 0, 0);
    lv_obj_clear_flag(s_disp.sub_cal, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_disp.sub_cal, LV_OBJ_FLAG_HIDDEN);

    zvp_ui_v2_subhead_create(s_disp.sub_cal,
                             ZVP_TR("屏幕校色", "Color Cal", "Cân màu", "液晶キャリブ", "ปรับสีจอ", "Kalibrasi", "螢幕校色"),
                             on_cal_sub_back, NULL, &s_disp.btn_cal_back, NULL);
    s_disp.cal_list = zvp_ui_v2_list_create(s_disp.sub_cal, 0, 45, 640, 307, 7, false);
    zvp_ui_v2_make_subrow(s_disp.cal_list,
                          ZVP_TR("启用屏幕校色", "Enable Color Cal", "Bật cân màu", "キャリブ有効", "เปิดปรับสีจอ", "Aktifkan Kalibrasi", "啟用螢幕校色"),
                          NULL, ZVP_UI_SUBROW_SWITCH, false,
                          on_cal_sub_enable, NULL, NULL, &s_disp.cal_rows[0]);
    zvp_ui_v2_make_subrow(s_disp.cal_list,
                          ZVP_TR("校色预设", "Preset Profile", "Cấu hình", "プリセット", "โปรไฟล์", "Profil Preset", "校色預設"),
                          NULL, ZVP_UI_SUBROW_CYCLE, false,
                          NULL, on_cal_sub_preset, NULL, &s_disp.cal_rows[1]);
    zvp_ui_v2_make_subrow(s_disp.cal_list,
                          ZVP_TR("亮度档位", "Brightness Tier", "Mức sáng", "明るさ", "ระดับความสว่าง", "Level Terang", "亮度檔位"),
                          NULL, ZVP_UI_SUBROW_CYCLE, false,
                          NULL, on_cal_sub_bright, NULL, &s_disp.cal_rows[2]);
    zvp_ui_v2_make_subrow(s_disp.cal_list,
                          ZVP_TR("色温 / 伽马 / RGB 微调", "Temp / Gamma / RGB", "Tinh chỉnh RGB", "色温度 / RGB 調整", "ปรับละเอียด RGB", "Atur RGB & Gamma", "色溫 / 伽馬 / RGB 微調"),
                          ZVP_TR("进入实时透明工作台细调", "Open live transparent workbench", "Mở bảng chỉnh trực tiếp", "リアルタイム調整を開く", "เปิดแผงปรับสด", "Buka panel langsung", "進入即時透明工作臺細調"),
                          ZVP_UI_SUBROW_ACTION, false,
                          on_cal_sub_open_wb, NULL, NULL, &s_disp.cal_rows[3]);
    zvp_ui_v2_make_subrow(s_disp.cal_list,
                          ZVP_TR("重置当前档位参数", "Reset Current Tier", "Đặt lại mức này", "現在レベルをリセット", "รีเซ็ตระดับนี้", "Reset Level Ini", "重置目前檔位參數"),
                          NULL, ZVP_UI_SUBROW_ACTION, false,
                          on_cal_sub_reset, NULL, NULL, &s_disp.cal_rows[4]);
    s_disp.cal_status_box = zvp_ui_v2_make_sub_status(s_disp.sub_cal, &s_disp.cal_status_lbl);

    /* 监看还原模式选择器（4 列 × 3 行统一暗色网格，11 项 = 10 模式 + 伪色开关） */
    s_disp.mon_picker = lv_obj_create(page);
    lv_obj_set_pos(s_disp.mon_picker, 0, 0);
    lv_obj_set_size(s_disp.mon_picker, ZVP_SCREEN_WIDTH, 397);
    lv_obj_set_style_bg_color(s_disp.mon_picker, ZVP_COLOR_M1_CANVAS, 0);
    lv_obj_set_style_bg_opa(s_disp.mon_picker, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_disp.mon_picker, 0, 0);
    lv_obj_set_style_radius(s_disp.mon_picker, 0, 0);
    lv_obj_set_style_pad_all(s_disp.mon_picker, 0, 0);
    lv_obj_clear_flag(s_disp.mon_picker, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_disp.mon_picker, LV_OBJ_FLAG_HIDDEN);

    zvp_ui_v2_subhead_create(s_disp.mon_picker,
                             ZVP_TR("监看还原模式", "Monitor LUT Mode", "Chế độ LUT xem", "モニタLUTモード", "โหมด LUT จอ", "Mode LUT Monitor", "監看還原模式"),
                             on_mon_picker_back_clicked, NULL,
                             &s_disp.btn_mon_picker_back, NULL);

    const int mon_cols = 4;
    const int32_t mon_btn_w = 146;
    const int32_t mon_btn_h = 98;
    const int32_t mon_gap_x = 8;
    const int32_t mon_gap_y = 13;
    const int32_t mon_start_x = 16;
    const int32_t mon_start_y = 58;
    for (int i = 0; i < ZVP_MON_PICKER_ITEMS; ++i) {
        int col = i % mon_cols;
        int row = i / mon_cols;
        lv_obj_t *b = lv_button_create(s_disp.mon_picker);
        lv_obj_set_pos(b, mon_start_x + col * (mon_btn_w + mon_gap_x),
                       mon_start_y + row * (mon_btn_h + mon_gap_y));
        lv_obj_set_size(b, mon_btn_w, mon_btn_h);
        lv_obj_set_style_bg_color(b, ZVP_COLOR_M1_ROW_IDLE, 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, ZVP_COLOR_M1_BORDER, 0);
        lv_obj_set_style_radius(b, 6, 0);
        lv_obj_set_style_pad_all(b, 0, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
        zvp_ui_apply_focus_ring(b);
        lv_obj_add_event_cb(b, on_mon_picker_item_clicked, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)i);
        const char *txt = (i == ZVP_MON_PICKER_FC_IDX)
                              ? ZVP_TR("伪色", "False Color", "Màu giả", "偽色", "สีหลอก", "False Color", "偽色")
                              : zvp_cal_monitor_label((uint8_t)i, true);
        lv_obj_t *lbl = zvp_ui_make_label(b, txt, &zvp_font_zh18, ZVP_COLOR_WHITE);
        lv_obj_set_width(lbl, mon_btn_w - 10);
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_CLIP);
        lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(lbl);
        s_disp.mon_picker_btns[i] = b;
        s_disp.mon_picker_lbls[i] = lbl;
    }
#endif

#if ZVP_FEAT_ASPECT
    s_disp.sub_aspect = lv_obj_create(page);
    lv_obj_set_pos(s_disp.sub_aspect, 0, 0);
    lv_obj_set_size(s_disp.sub_aspect, ZVP_SCREEN_WIDTH, 397);
    lv_obj_set_style_bg_color(s_disp.sub_aspect, ZVP_COLOR_M1_CANVAS, 0);
    lv_obj_set_style_bg_opa(s_disp.sub_aspect, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_disp.sub_aspect, 0, 0);
    lv_obj_set_style_radius(s_disp.sub_aspect, 0, 0);
    lv_obj_set_style_pad_all(s_disp.sub_aspect, 0, 0);
    lv_obj_clear_flag(s_disp.sub_aspect, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_disp.sub_aspect, LV_OBJ_FLAG_HIDDEN);

    zvp_ui_v2_subhead_create(s_disp.sub_aspect,
                             ZVP_TR("纵横比遮罩", "Aspect Ratio", "Tỷ lệ khung", "アスペクト枠", "กรอบสัดส่วน", "Rasio Aspek", "縱橫比遮罩"),
                             on_asp_sub_back, NULL, &s_disp.btn_asp_back, NULL);
    s_disp.asp_list = zvp_ui_v2_list_create(s_disp.sub_aspect, 0, 45, 640, 307, 7, true);
    zvp_ui_v2_make_subrow(s_disp.asp_list,
                          ZVP_TR("启用遮罩叠加", "Enable Mask Overlay", "Bật khung tỷ lệ", "枠表示有効", "เปิดกรอบภาพ", "Aktifkan Masker", "啟用遮罩疊加"),
                          NULL, ZVP_UI_SUBROW_SWITCH, true,
                          on_asp_sub_enable, NULL, NULL, &s_disp.asp_rows[0]);
    zvp_ui_v2_make_subrow(s_disp.asp_list,
                          ZVP_TR("画幅预设", "Preset Ratio", "Tỷ lệ", "比率", "อัตราส่วน", "Rasio Preset", "畫幅預設"),
                          NULL, ZVP_UI_SUBROW_CYCLE, true,
                          NULL, on_asp_sub_preset, NULL, &s_disp.asp_rows[1]);
    zvp_ui_v2_make_subrow(s_disp.asp_list,
                          ZVP_TR("遮罩样式", "Mask Style", "Kiểu viền", "枠スタイル", "สไตล์กรอบ", "Gaya Masker", "遮罩樣式"),
                          NULL, ZVP_UI_SUBROW_CYCLE, true,
                          NULL, on_asp_sub_style, NULL, &s_disp.asp_rows[2]);
    zvp_ui_v2_make_subrow(s_disp.asp_list,
                          ZVP_TR("构图辅助线", "Composition Guide", "Đường dẫn", "ガイド線", "เส้นไกด์", "Garis Panduan", "構圖輔助線"),
                          NULL, ZVP_UI_SUBROW_CYCLE, true,
                          NULL, on_asp_sub_guide, NULL, &s_disp.asp_rows[3]);
    zvp_ui_v2_make_subrow(s_disp.asp_list,
                          ZVP_TR("变形宽银幕基座", "Base Frame (PAR)", "Khung gốc", "ベース比", "ฐานสัดส่วน", "Bingkai Dasar", "變形寬銀幕基座"),
                          NULL, ZVP_UI_SUBROW_CYCLE, true,
                          NULL, on_asp_sub_par, NULL, &s_disp.asp_rows[4]);
    zvp_ui_v2_make_subrow(s_disp.asp_list,
                          ZVP_TR("打开实时预览工作台", "Open Live Workbench", "Mở bảng xem trước", "ライブ調整画面", "เปิดแผงปรับสด", "Buka Panel Langsung", "開啟即時預覽工作臺"),
                          NULL, ZVP_UI_SUBROW_ACTION, true,
                          on_asp_sub_open_wb, NULL, NULL, &s_disp.asp_rows[5]);
    s_disp.asp_status_box = zvp_ui_v2_make_sub_status(s_disp.sub_aspect, &s_disp.asp_status_lbl);
#endif

#if ZVP_FEAT_POSE_GUIDE
    zvp_ui_pose_subpage_build(ui, page, display_exit_workbench);
#endif
}

static void display_build_layers(zvp_ui_t *ui, lv_obj_t *scr)
{
    (void)ui;
    (void)scr;
#if ZVP_FEAT_POSE_GUIDE
    /* 0. 姿势引导底层叠加层 + 主拍摄界面上下双浮窗栏 */
    zvp_ui_pose_overlay_build(ui, scr);
#endif
#if ZVP_FEAT_ASPECT
    /* 1. 纵横比遮罩底层 + 透明工作台 */
    zvp_ui_aspect_workbench_build(ui, scr, display_exit_workbench);
#endif

#if ZVP_FEAT_COLOR_CAL
    /* 2. 屏幕校色 B1 透明工作台顶栏 (0, 0, 640x56, opa=68) */
    s_disp.wb_topbar = lv_obj_create(scr);
    lv_obj_set_pos(s_disp.wb_topbar, 0, 0);
    lv_obj_set_size(s_disp.wb_topbar, ZVP_SCREEN_WIDTH, 56);
    lv_obj_set_style_bg_color(s_disp.wb_topbar, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(s_disp.wb_topbar, ZVP_UI_OPA_B1_LIGHT, 0);
    lv_obj_set_style_border_width(s_disp.wb_topbar, 0, 0);
    lv_obj_set_style_radius(s_disp.wb_topbar, 0, 0);
    lv_obj_set_style_pad_all(s_disp.wb_topbar, 0, 0);
    lv_obj_clear_flag(s_disp.wb_topbar, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *lbl_wb_back = NULL;
    s_disp.btn_wb_back = make_b1_top_slot(s_disp.wb_topbar, 0, 116,
                                          ZVP_TR("< 校色", "< Cal", "< Cân", "< 調整", "< สีจอ", "< Kal", "< 校色"),
                                          on_wb_back_clicked, &lbl_wb_back);
    if (lbl_wb_back) {
        lv_obj_align(lbl_wb_back, LV_ALIGN_CENTER, 4, 0);
    }
    (void)zvp_ui_make_divider(s_disp.wb_topbar, 116, 8, 1, 40, ZVP_UI_OPA_B1_DIVIDER);

    s_disp.btn_wb_enable = make_b1_top_slot(s_disp.wb_topbar, 117, 82,
                                            ZVP_TR("关", "OFF", "Tắt", "切", "ปิด", "OFF", "關"),
                                            on_wb_enable_clicked, &s_disp.lbl_wb_enable);
    (void)zvp_ui_make_divider(s_disp.wb_topbar, 199, 8, 1, 40, ZVP_UI_OPA_B1_DIVIDER);

    s_disp.btn_wb_bright = make_b1_top_slot(s_disp.wb_topbar, 200, 146,
                                            ZVP_TR("档:标准0 ▼", "Br:0 ▼", "0 ▼", "明るさ:0 ▼", "สว่าง:0 ▼", "Kr:0 ▼", "檔:標準0 ▼"),
                                            on_wb_bright_toggle_clicked, &s_disp.lbl_wb_bright);
    (void)zvp_ui_make_divider(s_disp.wb_topbar, 346, 8, 1, 40, ZVP_UI_OPA_B1_DIVIDER);

    s_disp.btn_wb_preset = make_b1_top_slot(s_disp.wb_topbar, 347, 148,
                                            ZVP_TR("预设:自定义 ▼", "Custom ▼", "Mẫu ▼", "カスタム ▼", "กำหนดเอง ▼", "Kustom ▼", "預設:自訂 ▼"),
                                            on_wb_preset_toggle_clicked, &s_disp.lbl_wb_preset);
    (void)zvp_ui_make_divider(s_disp.wb_topbar, 495, 8, 1, 40, ZVP_UI_OPA_B1_DIVIDER);

    s_disp.btn_wb_cmp = make_b1_top_slot(s_disp.wb_topbar, 496, 144,
                                         ZVP_TR("按住对比原色", "Hold Orig", "Giữ xem gốc", "長押し比較", "กดค้างเทียบ", "Tahan Asli", "按住對比原色"),
                                         NULL, &s_disp.lbl_wb_cmp);
    if (s_disp.lbl_wb_cmp) {
        lv_obj_align(s_disp.lbl_wb_cmp, LV_ALIGN_CENTER, -4, 0);
    }
    lv_obj_add_event_cb(s_disp.btn_wb_cmp, on_wb_cmp_event, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(s_disp.btn_wb_cmp, on_wb_cmp_event, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(s_disp.btn_wb_cmp, on_wb_cmp_event, LV_EVENT_PRESS_LOST, NULL);

    (void)zvp_ui_make_divider(s_disp.wb_topbar, 0, 55, ZVP_SCREEN_WIDTH, 1, ZVP_UI_OPA_B1_DIVIDER);
    lv_obj_add_flag(s_disp.wb_topbar, LV_OBJ_FLAG_HIDDEN);

    /* 透明点击背景（抽屉打开时点下方实时画面直接收起抽屉） */
    s_disp.drawer_backdrop = lv_obj_create(scr);
    lv_obj_set_pos(s_disp.drawer_backdrop, 0, 108);
    lv_obj_set_size(s_disp.drawer_backdrop, ZVP_SCREEN_WIDTH, 230);
    lv_obj_set_style_bg_opa(s_disp.drawer_backdrop, 0, 0);
    lv_obj_set_style_border_width(s_disp.drawer_backdrop, 0, 0);
    lv_obj_set_style_pad_all(s_disp.drawer_backdrop, 0, 0);
    lv_obj_clear_flag(s_disp.drawer_backdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_disp.drawer_backdrop, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(s_disp.drawer_backdrop, on_wb_backdrop_clicked, LV_EVENT_CLICKED, NULL);

    /* 3. 亮度 6 档横向抽屉 (0, 56, 640x52, opa=119，含已校色琥珀点) */
    s_disp.drawer_bright = lv_obj_create(scr);
    lv_obj_set_pos(s_disp.drawer_bright, 0, 56);
    lv_obj_set_size(s_disp.drawer_bright, ZVP_SCREEN_WIDTH, 52);
    lv_obj_set_style_bg_color(s_disp.drawer_bright, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(s_disp.drawer_bright, ZVP_UI_OPA_B1_DEEP, 0);
    lv_obj_set_style_border_width(s_disp.drawer_bright, 0, 0);
    lv_obj_set_style_radius(s_disp.drawer_bright, 0, 0);
    lv_obj_set_style_pad_all(s_disp.drawer_bright, 0, 0);
    lv_obj_clear_flag(s_disp.drawer_bright, LV_OBJ_FLAG_SCROLLABLE);
    static const char *const k_br_labels[ZVP_CAL_BRIGHT_COUNT] = {
        "-2", "-1", ZVP_TR("标准0", "Std 0", "Chuan 0", "標準 0", "ปกติ 0", "Std 0", "標準0"), "+1", "+2", ZVP_TR("晴天", "Sunny", "Nang", "屋外晴天", "แดดจ้า", "Cerah", "晴天")
    };
    build_drawer_row(s_disp.drawer_bright, ZVP_CAL_BRIGHT_COUNT, k_br_labels,
                     on_wb_bright_item_clicked,
                     s_disp.bright_btns, s_disp.bright_lbls,
                     s_disp.bright_inds, s_disp.bright_dots);
    lv_obj_add_flag(s_disp.drawer_bright, LV_OBJ_FLAG_HIDDEN);

    /* 4. 预设 6 套横向抽屉 (0, 56, 640x52, opa=119) */
    s_disp.drawer_preset = lv_obj_create(scr);
    lv_obj_set_pos(s_disp.drawer_preset, 0, 56);
    lv_obj_set_size(s_disp.drawer_preset, ZVP_SCREEN_WIDTH, 52);
    lv_obj_set_style_bg_color(s_disp.drawer_preset, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(s_disp.drawer_preset, ZVP_UI_OPA_B1_DEEP, 0);
    lv_obj_set_style_border_width(s_disp.drawer_preset, 0, 0);
    lv_obj_set_style_radius(s_disp.drawer_preset, 0, 0);
    lv_obj_set_style_pad_all(s_disp.drawer_preset, 0, 0);
    lv_obj_clear_flag(s_disp.drawer_preset, LV_OBJ_FLAG_SCROLLABLE);
    const char *pr_labels[ZVP_CAL_PRESET_COUNT];
    for (uint8_t i = 0u; i < ZVP_CAL_PRESET_COUNT; ++i) {
        const zvp_cal_preset_info_t *pi = zvp_cal_get_preset(i);
        pr_labels[i] = pi ? pi->short_name : "Custom";
    }
    build_drawer_row(s_disp.drawer_preset, ZVP_CAL_PRESET_COUNT, pr_labels,
                     on_wb_preset_item_clicked,
                     s_disp.preset_btns, s_disp.preset_lbls,
                     s_disp.preset_inds, NULL);
    lv_obj_add_flag(s_disp.drawer_preset, LV_OBJ_FLAG_HIDDEN);

    /* 5. 横向刻度条 (0, 338, 640x40, opa=119) */
    s_disp.ruler_bar = lv_obj_create(scr);
    lv_obj_set_pos(s_disp.ruler_bar, 0, 338);
    lv_obj_set_size(s_disp.ruler_bar, ZVP_SCREEN_WIDTH, 40);
    lv_obj_set_style_bg_color(s_disp.ruler_bar, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(s_disp.ruler_bar, ZVP_UI_OPA_B1_DEEP, 0);
    lv_obj_set_style_border_width(s_disp.ruler_bar, 0, 0);
    lv_obj_set_style_radius(s_disp.ruler_bar, 0, 0);
    lv_obj_set_style_pad_all(s_disp.ruler_bar, 0, 0);
    lv_obj_clear_flag(s_disp.ruler_bar, LV_OBJ_FLAG_SCROLLABLE);

    (void)zvp_ui_make_divider(s_disp.ruler_bar, 0, 0, ZVP_SCREEN_WIDTH, 1, ZVP_UI_OPA_B1_DIVIDER);
    (void)zvp_ui_make_divider(s_disp.ruler_bar, 0, 39, ZVP_SCREEN_WIDTH, 1, ZVP_UI_OPA_B1_DIVIDER);

    s_disp.btn_single_zero = lv_button_create(s_disp.ruler_bar);
    lv_obj_set_pos(s_disp.btn_single_zero, 0, 1);
    lv_obj_set_size(s_disp.btn_single_zero, 164, 38);
    zvp_ui_style_frameless_item(s_disp.btn_single_zero);
    lv_obj_add_event_cb(s_disp.btn_single_zero, on_wb_single_zero_clicked, LV_EVENT_CLICKED, NULL);
    s_disp.lbl_ruler_name = zvp_ui_make_label(s_disp.btn_single_zero, ZVP_TR("色温", "Temp", "Nhiệt", "色温度", "อุณหภูมิ", "Suhu", "色溫"),
                                              &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_set_pos(s_disp.lbl_ruler_name, 12, 8);
    s_disp.lbl_ruler_val = zvp_ui_make_label(s_disp.btn_single_zero, "0",
                                             &zvp_font_zh20, ZVP_COLOR_FOCUS_AMBER);
    lv_obj_set_pos(s_disp.lbl_ruler_val, 88, 8);
    lv_obj_set_width(s_disp.lbl_ruler_val, 64);
    lv_obj_set_style_text_align(s_disp.lbl_ruler_val, LV_TEXT_ALIGN_RIGHT, 0);

    (void)zvp_ui_make_divider(s_disp.ruler_bar, 164, 6, 1, 28, ZVP_UI_OPA_B1_DIVIDER);

    zvp_ui_ruler_init(&s_disp.ruler, s_disp.ruler_bar, 165, 1, 336, 38, 9,
                      on_cal_ruler_step, on_cal_ruler_peek, NULL);

    (void)zvp_ui_make_divider(s_disp.ruler_bar, 501, 6, 1, 28, ZVP_UI_OPA_B1_DIVIDER);

    s_disp.btn_reset_bright = lv_button_create(s_disp.ruler_bar);
    lv_obj_set_pos(s_disp.btn_reset_bright, 502, 1);
    lv_obj_set_size(s_disp.btn_reset_bright, 126, 38);
    zvp_ui_style_frameless_item(s_disp.btn_reset_bright);
    lv_obj_set_flex_flow(s_disp.btn_reset_bright, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_disp.btn_reset_bright, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(s_disp.btn_reset_bright, 6, 0);
    lv_obj_add_event_cb(s_disp.btn_reset_bright, on_wb_reset_bright_clicked, LV_EVENT_CLICKED, NULL);
    s_disp.lbl_reset_bright_ico = zvp_ui_make_label(s_disp.btn_reset_bright, "\xee\x80\x87",
                                                    &zvp_font_lut_icons, ZVP_COLOR_TEXT_SUB_B1);
    s_disp.lbl_reset_bright_txt = zvp_ui_make_label(s_disp.btn_reset_bright,
                                                    ZVP_TR("重置本档", "Reset", "Đặt lại", "リセット", "รีเซ็ต", "Reset", "重置本檔"),
                                                    &zvp_font_zh18, ZVP_COLOR_TEXT_SUB_B1);
    lv_obj_add_flag(s_disp.ruler_bar, LV_OBJ_FLAG_HIDDEN);

    /* 6. 最底部 8 参数栏 (0, 378, 640x50, opa=119) */
    s_disp.param_dock = lv_obj_create(scr);
    lv_obj_set_pos(s_disp.param_dock, 0, 378);
    lv_obj_set_size(s_disp.param_dock, ZVP_SCREEN_WIDTH, 50);
    lv_obj_set_style_bg_color(s_disp.param_dock, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(s_disp.param_dock, ZVP_UI_OPA_B1_DEEP, 0);
    lv_obj_set_style_border_width(s_disp.param_dock, 0, 0);
    lv_obj_set_style_radius(s_disp.param_dock, 0, 0);
    lv_obj_set_style_pad_all(s_disp.param_dock, 0, 0);
    lv_obj_clear_flag(s_disp.param_dock, LV_OBJ_FLAG_SCROLLABLE);

    static const char *const k_cal_short[ZVP_CAL_PARAM_COUNT] = {
        ZVP_TR("色温", "Temp", "Nhiệt", "色温度", "อุณหภูมิ", "Suhu", "色溫"),
        ZVP_TR("色调", "Tint", "Sắc", "色合い", "ทิ้นต์", "Tint", "色調"),
        ZVP_TR("饱和", "Sat", "BH", "彩度", "สี", "Sat", "飽和"),
        ZVP_TR("对比", "Con", "TP", "コントラスト", "คอน", "Kon", "對比"),
        ZVP_TR("伽马", "Gam", "Gam", "ガンマ", "แกมมา", "Gam", "伽馬"),
        ZVP_TR("红", "R", "R", "R", "R", "R", "紅"),
        ZVP_TR("绿", "G", "G", "G", "G", "G", "綠"),
        ZVP_TR("蓝", "B", "B", "B", "B", "B", "藍"),
    };

    for (uint32_t i = 0u; i < ZVP_CAL_PARAM_COUNT; ++i) {
        lv_obj_t *b = lv_button_create(s_disp.param_dock);
        lv_obj_set_pos(b, (int32_t)i * 80, 0);
        lv_obj_set_size(b, 80, 50);
        zvp_ui_style_frameless_item(b);
        lv_obj_add_event_cb(b, on_wb_param_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);

        lv_obj_t *ln = zvp_ui_make_label(b, k_cal_short[i], &zvp_font_zh18, ZVP_COLOR_TEXT_SUB_B1);
        lv_obj_set_pos(ln, 2, 4);
        lv_obj_set_width(ln, 76);
        lv_obj_set_style_text_align(ln, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t *lv = zvp_ui_make_label(b, "0", &zvp_font_zh18, ZVP_COLOR_WHITE);
        lv_obj_set_pos(lv, 2, 25);
        lv_obj_set_width(lv, 76);
        lv_obj_set_style_text_align(lv, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t *dot = lv_obj_create(b);
        lv_obj_set_pos(dot, 71, 5);
        lv_obj_set_size(dot, 4, 4);
        lv_obj_set_style_bg_color(dot, ZVP_COLOR_FOCUS_AMBER, 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(dot, 0, 0);
        lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(dot, LV_OBJ_FLAG_HIDDEN);

        lv_obj_t *ind = lv_obj_create(b);
        lv_obj_set_pos(ind, 8, 48);
        lv_obj_set_size(ind, 64, 2);
        lv_obj_set_style_bg_color(ind, ZVP_COLOR_FOCUS_AMBER, 0);
        lv_obj_set_style_bg_opa(ind, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(ind, 0, 0);
        lv_obj_clear_flag(ind, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(ind, LV_OBJ_FLAG_HIDDEN);

        s_disp.param_btns[i] = b;
        s_disp.param_names[i] = ln;
        s_disp.param_vals[i] = lv;
        s_disp.param_dots[i] = dot;
        s_disp.param_inds[i] = ind;
    }
    lv_obj_add_flag(s_disp.param_dock, LV_OBJ_FLAG_HIDDEN);
#endif /* ZVP_FEAT_COLOR_CAL */
}

static void display_refresh(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    if (!rt || !s_disp.list) return;
    (void)ui;

#if ZVP_FEAT_COLOR_CAL
    int nz_cnt = 0;
    for (uint32_t i = 0u; i < ZVP_CAL_PARAM_COUNT; ++i) {
        if (rt->color_cal.params.vals[i] != 0) nz_cnt++;
    }
    const zvp_cal_preset_info_t *pi = zvp_cal_get_preset(rt->color_cal.preset_idx);
    const char *p_name = pi ? pi->short_name : ZVP_TR("自定义", "Custom", "Tùy", "カスタム", "กำหนดเอง", "Kustom", "自訂");
    const char *b_name = zvp_cal_bright_label(rt->color_cal.active_bright, true);
#endif

    if (s_disp.mode == ZVP_DISP_MODE_LIST) {
#if ZVP_FEAT_COLOR_CAL
        char cal_sub[96];
        snprintf(cal_sub, sizeof(cal_sub),
                 ZVP_TR("档位: %s · %s · 微调 %d/8 项",
                        "Tier %s · %s · %d/8 params tuned",
                        "Sáng:%s · %s · %d/8 mục",
                        "%s · %s · %d/8 項目",
                        "สว่าง %s · %s · %d/8 ค่า", "Kr %s · %s · %d/8 diatur", "檔位: %s · %s · %d/8 項"),
                 b_name, p_name, nz_cnt);
        zvp_ui_v2_row_set(&s_disp.rows[ZVP_DISP_ROW_CAL], rt->color_cal.enabled, false,
                          rt->color_cal.enabled ? ZVP_TR("开启", "ON", "Bật", "入", "เปิด", "ON", "開啟")
                                                : ZVP_TR("关闭", "OFF", "Tắt", "切", "ปิด", "OFF", "關閉"),
                          rt->color_cal.enabled ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL,
                          cal_sub);

        bool mon_on = rt->color_cal.false_color ||
                      (rt->color_cal.monitor_lut > ZVP_CAL_MON_OFF &&
                       rt->color_cal.monitor_lut < ZVP_CAL_MON_COUNT);
        const char *mon_txt = rt->color_cal.false_color
            ? ZVP_TR("伪色", "False Color", "Màu giả", "偽色", "สีหลอก", "False Color", "偽色")
            : zvp_cal_monitor_label(rt->color_cal.monitor_lut, false);
        zvp_ui_v2_row_set(&s_disp.rows[ZVP_DISP_ROW_MON], mon_on, false,
                          mon_txt, mon_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);
#endif

#if ZVP_FEAT_ASPECT
        char asp_sum[96];
        bool asp_act = false;
        zvp_ui_aspect_format_summary(rt, asp_sum, sizeof(asp_sum), &asp_act);
        const zvp_aspect_preset_t *cur_p = zvp_aspect_get_current_preset(&rt->aspect);
        zvp_ui_v2_row_set(&s_disp.rows[ZVP_DISP_ROW_ASPECT], asp_act, false,
                          asp_act ? (cur_p ? cur_p->label : "ON")
                                  : ZVP_TR("关闭", "OFF", "Tắt", "切", "ปิด", "OFF", "關閉"),
                          asp_act ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, asp_sum);
#endif

#if ZVP_FEAT_POSE_GUIDE
        char pose_sum[96];
        bool pose_act = false;
        zvp_ui_pose_format_summary(rt, pose_sum, sizeof(pose_sum), &pose_act);
#if ZVP_FEAT_DOUBLE_EXP
        bool pose_locked = zvp_dexp_is_active(&rt->dexp);
#else
        bool pose_locked = false;
#endif
        zvp_ui_v2_row_set(&s_disp.rows[ZVP_DISP_ROW_POSE], pose_act, pose_locked,
                          pose_locked ? ZVP_TR("锁定", "Locked", "Khóa", "ロック", "ล็อก", "Terkunci", "鎖定")
                                      : (pose_act ? ZVP_TR("开启", "ON", "Bật", "入", "เปิด", "ON", "開啟")
                                                  : ZVP_TR("关闭", "OFF", "Tắt", "切", "ปิด", "OFF", "關閉")),
                          pose_act ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL,
                          pose_locked ? ZVP_TR("已锁定: 双重曝光运行中", "Locked: Double Exposure active", "Khóa: Phơi kép đang bật", "二重露光中のためロック", "ล็อก: ภาพซ้อนทำงานอยู่", "Terkunci: Eksposur Ganda aktif", "已鎖定: 雙重曝光執行中")
                                      : pose_sum);
#endif

#if ZVP_FEAT_PALETTE
        zvp_ui_v2_row_set(&s_disp.rows[ZVP_DISP_ROW_PALETTE], rt->palette.enabled, false,
                          NULL, ZVP_UI_TONE_NEUTRAL, NULL);
#endif

#if ZVP_FEAT_PB_FOCUS
        zvp_ui_v2_row_set(&s_disp.rows[ZVP_DISP_ROW_PBFOCUS], rt->pb_focus_enabled, false,
                          NULL, ZVP_UI_TONE_NEUTRAL, NULL);
#endif
    }

#if ZVP_FEAT_COLOR_CAL
    if (s_disp.mode == ZVP_DISP_MODE_CAL_SUB) {
        zvp_ui_v2_subrow_set(&s_disp.cal_rows[0], rt->color_cal.enabled, false,
                             NULL, ZVP_UI_TONE_NEUTRAL, NULL);
        zvp_ui_v2_subrow_set(&s_disp.cal_rows[1], rt->color_cal.enabled, false,
                             p_name, rt->color_cal.enabled ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);
        zvp_ui_v2_subrow_set(&s_disp.cal_rows[2], false, false,
                             b_name, ZVP_UI_TONE_NEUTRAL, NULL);
        zvp_ui_v2_subrow_set(&s_disp.cal_rows[3], false, false,
                             ZVP_TR("工作台", "Open", "Mở", "開く", "เปิด", "Buka", "工作臺"),
                             ZVP_UI_TONE_AMBER, NULL);
        zvp_ui_v2_subrow_set(&s_disp.cal_rows[4], false, false,
                             ZVP_TR("重置", "Reset", "Đặt lại", "初期化", "รีเซ็ต", "Reset", "重置"),
                             (nz_cnt > 0) ? ZVP_UI_TONE_RED : ZVP_UI_TONE_NEUTRAL, NULL);
        char st[96];
        snprintf(st, sizeof(st),
                 rt->color_cal.enabled ? "Active: %s · %s · %d/8 tuned" : "OFF · %s · %s",
                 b_name, p_name, nz_cnt);
        zvp_ui_v2_set_sub_status(s_disp.cal_status_box, s_disp.cal_status_lbl, st,
                                 rt->color_cal.enabled ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL);
    }

    if (s_disp.mode == ZVP_DISP_MODE_MON_PICKER && s_disp.mon_picker) {
        uint8_t cur_mon = (rt->color_cal.monitor_lut < ZVP_CAL_MON_COUNT)
                              ? rt->color_cal.monitor_lut
                              : (uint8_t)ZVP_CAL_MON_OFF;
        for (uint8_t i = 0u; i < ZVP_CAL_MON_COUNT; ++i) {
            zvp_ui_v2_style_grid_btn(s_disp.mon_picker_btns[i], s_disp.mon_picker_lbls[i],
                                     i == cur_mon, false);
        }
        zvp_ui_v2_style_grid_btn(s_disp.mon_picker_btns[ZVP_MON_PICKER_FC_IDX],
                                 s_disp.mon_picker_lbls[ZVP_MON_PICKER_FC_IDX],
                                 rt->color_cal.false_color, false);
    }
#endif

#if ZVP_FEAT_ASPECT
    if (s_disp.mode == ZVP_DISP_MODE_ASPECT_SUB) {
        const zvp_aspect_preset_t *cur_p = zvp_aspect_get_current_preset(&rt->aspect);
        const char *r_lbl = cur_p ? cur_p->label : "--";
        const char *s_lbl = zvp_aspect_style_name(rt->aspect.style);
        const char *g_lbl = zvp_aspect_guide_name(rt->aspect.guide);
        const char *p_lbl = zvp_aspect_par_mode_name(rt->aspect.par_mode);
        zvp_ui_v2_subrow_set(&s_disp.asp_rows[0], rt->aspect.enabled, false, NULL, ZVP_UI_TONE_NEUTRAL, NULL);
        zvp_ui_v2_subrow_set(&s_disp.asp_rows[1], rt->aspect.enabled, false, r_lbl,
                             rt->aspect.enabled ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);
        zvp_ui_v2_subrow_set(&s_disp.asp_rows[2], false, false, s_lbl, ZVP_UI_TONE_NEUTRAL, NULL);
        zvp_ui_v2_subrow_set(&s_disp.asp_rows[3], false, false, g_lbl, ZVP_UI_TONE_NEUTRAL, NULL);
        zvp_ui_v2_subrow_set(&s_disp.asp_rows[4], false, false, p_lbl, ZVP_UI_TONE_NEUTRAL, NULL);
        zvp_ui_v2_subrow_set(&s_disp.asp_rows[5], false, false,
                             ZVP_TR("工作台", "Open", "Mở", "開く", "เปิด", "Buka", "工作臺"),
                             ZVP_UI_TONE_AMBER, NULL);
        char st[96];
        snprintf(st, sizeof(st), "%s: %s · %s · %s · %s",
                 rt->aspect.enabled ? "Active" : "OFF", r_lbl, s_lbl, g_lbl, p_lbl);
        zvp_ui_v2_set_sub_status(s_disp.asp_status_box, s_disp.asp_status_lbl, st,
                                 rt->aspect.enabled ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL);
    }
#endif

#if ZVP_FEAT_COLOR_CAL
    /* 2. 屏幕校色工作台刷新（仅在 CAL_LIVE 态更新，且全部走差量设值） */
    if (s_disp.wb_topbar && s_disp.mode == ZVP_DISP_MODE_CAL_LIVE) {
        zvp_ui_set_label_if_changed(s_disp.lbl_wb_enable,
                                    rt->color_cal.enabled ? ZVP_TR("开", "ON", "Bật", "入", "เปิด", "ON", "開")
                                                          : ZVP_TR("关", "OFF", "Tắt", "切", "ปิด", "OFF", "關"));
        zvp_ui_set_text_color_if_changed(s_disp.lbl_wb_enable,
                                         rt->color_cal.enabled ? ZVP_COLOR_EDIT_GREEN : ZVP_COLOR_TEXT_SUB_B1);

        char br_buf[40], pr_buf[40];
        snprintf(br_buf, sizeof(br_buf), ZVP_TR("档:%s ▼", "Br:%s ▼", "%s ▼", "明:%s ▼", "สว่าง:%s ▼", "Kr:%s ▼", "檔:%s ▼"), b_name);
        snprintf(pr_buf, sizeof(pr_buf), ZVP_TR("预设:%s ▼", "%s ▼", "%s ▼", "%s ▼", "%s ▼", "%s ▼", "預設:%s ▼"), p_name);
        zvp_ui_set_label_if_changed(s_disp.lbl_wb_bright, br_buf);
        zvp_ui_set_label_if_changed(s_disp.lbl_wb_preset, pr_buf);
        zvp_ui_set_bg_opa_if_changed(s_disp.btn_wb_bright,
                                     (s_disp.open_drawer == 1u) ? ZVP_UI_OPA_B1_ACT_TINT : 0);
        zvp_ui_set_bg_opa_if_changed(s_disp.btn_wb_preset,
                                     (s_disp.open_drawer == 2u) ? ZVP_UI_OPA_B1_ACT_TINT : 0);

        bool cmp_on = rt->color_cal.compare_original;
        zvp_ui_set_label_if_changed(s_disp.lbl_wb_cmp,
                                    cmp_on ? ZVP_TR("原色对比中", "Comparing", "Đang so", "純正比較中", "กำลังเทียบ", "Bandingkan", "原色對比中")
                                           : ZVP_TR("按住对比原色", "Hold Orig", "Giữ xem gốc", "長押し比較", "กดค้างเทียบ", "Tahan Asli", "按住對比原色"));
        zvp_ui_set_bg_opa_if_changed(s_disp.btn_wb_cmp, cmp_on ? ZVP_UI_OPA_B1_ACT_TINT : 0);
        zvp_ui_set_text_color_if_changed(s_disp.lbl_wb_cmp,
                                         cmp_on ? ZVP_COLOR_FOCUS_AMBER : ZVP_COLOR_WHITE);

        for (uint8_t i = 0u; i < ZVP_CAL_BRIGHT_COUNT; ++i) {
            bool act = (rt->color_cal.active_bright == i);
            zvp_ui_set_bg_opa_if_changed(s_disp.bright_btns[i], act ? ZVP_UI_OPA_B1_ACT_TINT : 0);
            zvp_ui_set_text_color_if_changed(s_disp.bright_lbls[i],
                                             act ? ZVP_COLOR_WHITE : ZVP_COLOR_TEXT_SUB_B1);
            zvp_ui_set_hidden_if_changed(s_disp.bright_inds[i], !act);

            bool has_nz = false;
            for (uint32_t k = 0u; k < ZVP_CAL_PARAM_COUNT; ++k) {
                if (rt->color_cal.profiles[i].params.vals[k] != 0) {
                    has_nz = true;
                    break;
                }
            }
            zvp_ui_set_hidden_if_changed(s_disp.bright_dots[i], !has_nz);
        }

        for (uint8_t i = 0u; i < ZVP_CAL_PRESET_COUNT; ++i) {
            bool act = (rt->color_cal.preset_idx == i);
            zvp_ui_set_bg_opa_if_changed(s_disp.preset_btns[i], act ? ZVP_UI_OPA_B1_ACT_TINT : 0);
            zvp_ui_set_text_color_if_changed(s_disp.preset_lbls[i],
                                             act ? ZVP_COLOR_WHITE : ZVP_COLOR_TEXT_SUB_B1);
            zvp_ui_set_hidden_if_changed(s_disp.preset_inds[i], !act);
        }

        static const char *const k_cal_long[ZVP_CAL_PARAM_COUNT] = {
            ZVP_TR("色温", "Temp", "Nhiệt", "色温度", "อุณหภูมิ", "Suhu", "色溫"),
            ZVP_TR("色调", "Tint", "Sắc", "色合い", "ทิ้นต์", "Tint", "色調"),
            ZVP_TR("饱和", "Sat", "BH", "彩度", "สี", "Sat", "飽和"),
            ZVP_TR("对比", "Con", "TP", "コントラスト", "คอน", "Kon", "對比"),
            ZVP_TR("伽马", "Gam", "Gam", "ガンマ", "แกมมา", "Gam", "伽馬"),
            ZVP_TR("红增益", "Red", "Đỏ", "赤ゲイン", "แดง", "Merah", "紅增益"),
            ZVP_TR("绿增益", "Green", "Lục", "緑ゲイン", "เขียว", "Hijau", "綠增益"),
            ZVP_TR("蓝增益", "Blue", "Lam", "青ゲイン", "น้ำเงิน", "Biru", "藍增益"),
        };
        uint32_t sel_p = ((uint32_t)s_disp.sel_param < ZVP_CAL_PARAM_COUNT)
                             ? (uint32_t)s_disp.sel_param
                             : 0u;
        int32_t cur_val = (int32_t)rt->color_cal.params.vals[sel_p];
        char vbuf[16];
        snprintf(vbuf, sizeof(vbuf), "%s%d", (cur_val > 0) ? "+" : "", (int)cur_val);
        zvp_ui_set_label_if_changed(s_disp.lbl_ruler_name, k_cal_long[sel_p]);
        zvp_ui_set_label_if_changed(s_disp.lbl_ruler_val, vbuf);
        zvp_ui_ruler_update(&s_disp.ruler, cur_val, 0, ZVP_CAL_PARAM_MIN, ZVP_CAL_PARAM_MAX);

        lv_color_t r_col = (nz_cnt > 0) ? ZVP_COLOR_WHITE : ZVP_COLOR_TEXT_DIS;
        zvp_ui_set_text_color_if_changed(s_disp.lbl_reset_bright_ico, r_col);
        zvp_ui_set_text_color_if_changed(s_disp.lbl_reset_bright_txt, r_col);

        for (uint32_t i = 0u; i < ZVP_CAL_PARAM_COUNT; ++i) {
            int32_t v = (int32_t)rt->color_cal.params.vals[i];
            char pv[16];
            snprintf(pv, sizeof(pv), "%s%d", (v > 0) ? "+" : "", (int)v);
            bool act = (i == sel_p);
            zvp_ui_set_bg_opa_if_changed(s_disp.param_btns[i], act ? ZVP_UI_OPA_B1_ACT_TINT : 0);
            zvp_ui_set_text_color_if_changed(s_disp.param_names[i],
                                             act ? ZVP_COLOR_WHITE : ZVP_COLOR_TEXT_SUB_B1);
            zvp_ui_set_text_color_if_changed(s_disp.param_vals[i],
                                             (v != 0) ? ZVP_COLOR_FOCUS_AMBER : ZVP_COLOR_WHITE);
            zvp_ui_set_label_if_changed(s_disp.param_vals[i], pv);
            zvp_ui_set_hidden_if_changed(s_disp.param_dots[i], v == 0);
            zvp_ui_set_hidden_if_changed(s_disp.param_inds[i], !act);
        }
    }

    /* 4. 监看还原模式选择器：统一在上面的 LIST/MON_PICKER 刷新 */
#endif /* ZVP_FEAT_COLOR_CAL */

    /* 3. 纵横比工作台与姿势引导浮窗栏刷新 */
#if ZVP_FEAT_ASPECT
    zvp_ui_aspect_workbench_refresh(ui, rt);
#endif
#if ZVP_FEAT_POSE_GUIDE
    zvp_ui_pose_subpage_refresh(ui, rt);
    zvp_ui_pose_bars_refresh(ui, rt);
#endif
}

static void display_sync_overlay(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    (void)ui;
    sync_cal_layers_visibility(rt);
    /* 先同步构图遮罩，再同步姿势线稿，确保姿势层始终保持在构图遮罩之下 */
#if ZVP_FEAT_ASPECT
    zvp_ui_aspect_sync_overlay(ui, rt);
#endif
#if ZVP_FEAT_POSE_GUIDE
    zvp_ui_pose_sync_overlay(ui, rt);
#endif
}

static lv_obj_t *display_initial_focus(void)
{
#if ZVP_FEAT_COLOR_CAL
    if (s_disp.mode == ZVP_DISP_MODE_CAL_SUB) {
        return s_disp.cal_rows[0].row;
    }
    if (s_disp.mode == ZVP_DISP_MODE_CAL_LIVE) {
        return s_disp.param_btns[s_disp.sel_param];
    }
    if (s_disp.mode == ZVP_DISP_MODE_MON_PICKER) {
        int idx = (s_disp.mon_picker_sel >= 0 && s_disp.mon_picker_sel < (int)ZVP_CAL_MON_COUNT)
                      ? s_disp.mon_picker_sel : 0;
        return s_disp.mon_picker_btns[idx];
    }
#endif
#if ZVP_FEAT_ASPECT
    if (s_disp.mode == ZVP_DISP_MODE_ASPECT_SUB) {
        return s_disp.asp_rows[0].row;
    }
    if (s_disp.mode == ZVP_DISP_MODE_ASPECT_LIVE) {
        return zvp_ui_aspect_workbench_initial_focus();
    }
#endif
#if ZVP_FEAT_POSE_GUIDE
    if (s_disp.mode == ZVP_DISP_MODE_POSE_SUB) {
        return zvp_ui_pose_subpage_initial_focus();
    }
#endif
    return display_first_bento_card();
}

#if ZVP_FEAT_COLOR_CAL
static bool cal_workbench_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    lv_obj_t *cur = ui->focused_obj;

    /* 1. 顶栏 5 项按钮 */
    lv_obj_t *const top_row[5] = {
        s_disp.btn_wb_back, s_disp.btn_wb_enable,
        s_disp.btn_wb_bright, s_disp.btn_wb_preset, s_disp.btn_wb_cmp
    };
    for (int t = 0; t < 5; ++t) {
        if (cur == top_row[t]) {
            if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_DIAL_PREV)) {
                if (t == 0 && (act_mask & ZVP_ACT_NAV_LEFT)) {
                    display_exit_workbench(ui);
                } else if (t > 0) {
                    zvp_ui_set_focus_obj(ui, top_row[t - 1]);
                }
                return true;
            }
            if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT)) {
                if (t < 4) zvp_ui_set_focus_obj(ui, top_row[t + 1]);
                else zvp_ui_set_focus_obj(ui, s_disp.param_btns[s_disp.sel_param]);
                return true;
            }
            if (act_mask & ZVP_ACT_NAV_DOWN) {
                if (s_disp.open_drawer == 1u) {
                    zvp_ui_set_focus_obj(ui, s_disp.bright_btns[rt->color_cal.active_bright]);
                } else if (s_disp.open_drawer == 2u) {
                    zvp_ui_set_focus_obj(ui, s_disp.preset_btns[rt->color_cal.preset_idx]);
                } else {
                    zvp_ui_set_focus_obj(ui, s_disp.param_btns[s_disp.sel_param]);
                }
                return true;
            }
            if (act_mask & ZVP_ACT_NAV_ENTER) {
                if (t == 0) display_exit_workbench(ui);
                else if (t == 1) trigger_cal_toggle_enable(rt, "wb_key");
                else if (t == 2) {
                    s_disp.open_drawer = (s_disp.open_drawer == 1u) ? 0u : 1u;
                    sync_cal_layers_visibility(rt);
                    if (s_disp.open_drawer == 1u) {
                        zvp_ui_set_focus_obj(ui, s_disp.bright_btns[rt->color_cal.active_bright]);
                    }
                    zvp_ui_refresh(ui);
                } else if (t == 3) {
                    s_disp.open_drawer = (s_disp.open_drawer == 2u) ? 0u : 2u;
                    sync_cal_layers_visibility(rt);
                    if (s_disp.open_drawer == 2u) {
                        zvp_ui_set_focus_obj(ui, s_disp.preset_btns[rt->color_cal.preset_idx]);
                    }
                    zvp_ui_refresh(ui);
                } else {
                    (void)zvp_color_cal_toggle_compare(&rt->color_cal, zvp_monotonic_ms());
                    zvp_ui_refresh(ui);
                }
                return true;
            }
            return true;
        }
    }

    /* 2. 展开的亮度 / 预设抽屉 */
    if (s_disp.open_drawer == 1u) {
        for (int i = 0; i < (int)ZVP_CAL_BRIGHT_COUNT; ++i) {
            if (cur == s_disp.bright_btns[i]) {
                if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_DIAL_PREV)) {
                    int prv = (i + ZVP_CAL_BRIGHT_COUNT - 1) % ZVP_CAL_BRIGHT_COUNT;
                    zvp_ui_set_focus_obj(ui, s_disp.bright_btns[prv]);
                } else if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT)) {
                    int nxt = (i + 1) % ZVP_CAL_BRIGHT_COUNT;
                    zvp_ui_set_focus_obj(ui, s_disp.bright_btns[nxt]);
                } else if (act_mask & ZVP_ACT_NAV_UP) {
                    s_disp.open_drawer = 0u;
                    sync_cal_layers_visibility(rt);
                    zvp_ui_set_focus_obj(ui, s_disp.btn_wb_bright);
                    zvp_ui_refresh(ui);
                } else if (act_mask & ZVP_ACT_NAV_DOWN) {
                    s_disp.open_drawer = 0u;
                    sync_cal_layers_visibility(rt);
                    zvp_ui_set_focus_obj(ui, s_disp.param_btns[s_disp.sel_param]);
                    zvp_ui_refresh(ui);
                } else if (act_mask & ZVP_ACT_NAV_ENTER) {
                    (void)zvp_color_cal_select_bright(&rt->color_cal, (uint8_t)i, true, true, zvp_monotonic_ms());
                    s_disp.open_drawer = 0u;
                    sync_cal_layers_visibility(rt);
                    zvp_ui_set_focus_obj(ui, s_disp.btn_wb_bright);
                    zvp_ui_refresh(ui);
                }
                return true;
            }
        }
    }
    if (s_disp.open_drawer == 2u) {
        for (int i = 0; i < (int)ZVP_CAL_PRESET_COUNT; ++i) {
            if (cur == s_disp.preset_btns[i]) {
                if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_DIAL_PREV)) {
                    int prv = (i + ZVP_CAL_PRESET_COUNT - 1) % ZVP_CAL_PRESET_COUNT;
                    zvp_ui_set_focus_obj(ui, s_disp.preset_btns[prv]);
                } else if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT)) {
                    int nxt = (i + 1) % ZVP_CAL_PRESET_COUNT;
                    zvp_ui_set_focus_obj(ui, s_disp.preset_btns[nxt]);
                } else if (act_mask & ZVP_ACT_NAV_UP) {
                    s_disp.open_drawer = 0u;
                    sync_cal_layers_visibility(rt);
                    zvp_ui_set_focus_obj(ui, s_disp.btn_wb_preset);
                    zvp_ui_refresh(ui);
                } else if (act_mask & ZVP_ACT_NAV_DOWN) {
                    s_disp.open_drawer = 0u;
                    sync_cal_layers_visibility(rt);
                    zvp_ui_set_focus_obj(ui, s_disp.param_btns[s_disp.sel_param]);
                    zvp_ui_refresh(ui);
                } else if (act_mask & ZVP_ACT_NAV_ENTER) {
                    (void)zvp_color_cal_select_preset(&rt->color_cal, (uint8_t)i, true, zvp_monotonic_ms());
                    s_disp.open_drawer = 0u;
                    sync_cal_layers_visibility(rt);
                    zvp_ui_set_focus_obj(ui, s_disp.btn_wb_preset);
                    zvp_ui_refresh(ui);
                }
                return true;
            }
        }
    }

    /* 3. 底部 8 项微调栏 + 重置本档 */
    for (int i = 0; i < (int)ZVP_CAL_PARAM_COUNT; ++i) {
        if (cur == s_disp.param_btns[i]) {
            if (act_mask & ZVP_ACT_NAV_LEFT) {
                if (i > 0) {
                    s_disp.sel_param = (zvp_cal_param_t)(i - 1);
                    zvp_ui_set_focus_obj(ui, s_disp.param_btns[i - 1]);
                    zvp_ui_refresh(ui);
                } else {
                    zvp_ui_set_focus_obj(ui, s_disp.btn_wb_back);
                }
                return true;
            }
            if (act_mask & ZVP_ACT_NAV_RIGHT) {
                if (i + 1 < (int)ZVP_CAL_PARAM_COUNT) {
                    s_disp.sel_param = (zvp_cal_param_t)(i + 1);
                    zvp_ui_set_focus_obj(ui, s_disp.param_btns[i + 1]);
                    zvp_ui_refresh(ui);
                } else {
                    zvp_ui_set_focus_obj(ui, s_disp.btn_reset_bright);
                }
                return true;
            }
            if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_DIAL_NEXT)) {
                trigger_cal_step_param(rt, 1, "wb_key_inc");
                return true;
            }
            if (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_DIAL_PREV)) {
                trigger_cal_step_param(rt, -1, "wb_key_dec");
                return true;
            }
            if (act_mask & ZVP_ACT_NAV_ENTER) {
                trigger_cal_zero_single(rt, "wb_key_zero");
                return true;
            }
            return true;
        }
    }

    if (cur == s_disp.btn_reset_bright) {
        if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_DIAL_PREV)) {
            s_disp.sel_param = (zvp_cal_param_t)(ZVP_CAL_PARAM_COUNT - 1u);
            zvp_ui_set_focus_obj(ui, s_disp.param_btns[ZVP_CAL_PARAM_COUNT - 1u]);
            zvp_ui_refresh(ui);
        } else if (act_mask & (ZVP_ACT_NAV_UP | ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT)) {
            zvp_ui_set_focus_obj(ui, s_disp.btn_wb_cmp);
        } else if (act_mask & ZVP_ACT_NAV_ENTER) {
            on_wb_reset_bright_clicked(NULL);
        }
        return true;
    }

    zvp_ui_set_focus_obj(ui, s_disp.param_btns[s_disp.sel_param]);
    return true;
}
#endif /* ZVP_FEAT_COLOR_CAL */


static bool display_handle_modal_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
#if ZVP_FEAT_COLOR_CAL
    if (s_disp.mode == ZVP_DISP_MODE_CAL_SUB) {
        return zvp_ui_v2_sub_on_key(ui, s_disp.btn_cal_back, s_disp.cal_rows, 5,
                                    act_mask, display_exit_workbench);
    }
    if (s_disp.mode == ZVP_DISP_MODE_CAL_LIVE) {
        return cal_workbench_on_key(ui, rt, act_mask);
    }
    if (s_disp.mode == ZVP_DISP_MODE_MON_PICKER) {
        return zvp_ui_v2_grid_on_key(ui, s_disp.btn_mon_picker_back,
                                     s_disp.mon_picker_btns, ZVP_MON_PICKER_ITEMS, 4,
                                     act_mask, display_exit_workbench);
    }
#endif
#if ZVP_FEAT_ASPECT
    if (s_disp.mode == ZVP_DISP_MODE_ASPECT_SUB) {
        return zvp_ui_v2_sub_on_key(ui, s_disp.btn_asp_back, s_disp.asp_rows, 6,
                                    act_mask, display_exit_workbench);
    }
    if (s_disp.mode == ZVP_DISP_MODE_ASPECT_LIVE) {
        return zvp_ui_aspect_workbench_on_key(ui, rt, act_mask);
    }
#endif
#if ZVP_FEAT_POSE_GUIDE
    if (s_disp.mode == ZVP_DISP_MODE_POSE_SUB) {
        return zvp_ui_pose_subpage_on_key(ui, rt, act_mask);
    }
#endif
    (void)ui;
    (void)rt;
    (void)act_mask;
    return false;
}

static bool display_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    (void)rt;
    return zvp_ui_v2_list_on_key(ui, s_disp.rows, (int)ZVP_DISP_ROW_COUNT, act_mask);
}

static void display_on_leave(zvp_ui_t *ui, zvp_runtime_t *rt)
{
#if ZVP_FEAT_COLOR_CAL
    if (rt && rt->color_cal.compare_original) {
        (void)zvp_color_cal_toggle_compare(&rt->color_cal, zvp_monotonic_ms());
    }
    s_disp.open_drawer = 0u;
    s_disp.peeking = false;
#endif
    if (s_disp.mode != ZVP_DISP_MODE_LIST) {
        display_enter_mode(ui, ZVP_DISP_MODE_LIST);
    } else {
        sync_cal_layers_visibility(rt);
    }
}

static void display_reset_state(void)
{
    s_disp.mode = ZVP_DISP_MODE_LIST;
#if ZVP_FEAT_COLOR_CAL
    s_disp.open_drawer = 0u;
    s_disp.peeking = false;
    s_disp.sel_param = ZVP_CAL_PARAM_TEMP;
#endif
    sync_cal_layers_visibility(NULL);
#if ZVP_FEAT_ASPECT
    zvp_ui_aspect_workbench_reset_state();
#endif
#if ZVP_FEAT_POSE_GUIDE
    zvp_ui_pose_reset_state();
#endif
}

const zvp_ui_page_ops_t g_zvp_ui_page_display = {
    .build             = display_build,
    .build_layers      = display_build_layers,
    .refresh           = display_refresh,
    .sync_overlay      = display_sync_overlay,
    .get_initial_focus = display_initial_focus,
    .on_key            = display_on_key,
    .handle_modal_key  = display_handle_modal_key,
    .on_leave          = display_on_leave,
    .reset_state       = display_reset_state,
};
