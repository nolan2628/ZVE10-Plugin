#include "zvp_ui_internal.h"
#if ZVP_FEAT_HIRES
#include "zvp_hires.h"
#include "zvp_opengate.h"
#endif
#if ZVP_FEAT_SAFETY_SHUTTER
#include "zvp_safety_shutter.h"
#endif
#if ZVP_FEAT_VIDEO_META
#include "zvp_video_meta.h"
#endif
#if ZVP_FEAT_FILTER_LOG
#include "zvp_filter_log.h"
#endif
#if ZVP_ENABLE_RAW14_PATCH
#include "zvp_raw14_patch.h"
#endif
#if ZVP_ENABLE_AWB_PATCH
#include "zvp_awb_patch.h"
#endif
#if ZVP_FEAT_REC_LOCK
#include "zvp_rec_lock.h"
#endif
#if ZVP_FEAT_CRAW
#include "zvp_craw.h"
#endif
#if ZVP_FEAT_BEAUTY_PROBE
#include "zvp_beauty_probe.h"
#endif

#include <errno.h>

typedef enum {
    ZVP_IMG_SUB_MAIN = 0,
#if ZVP_FEAT_HIRES
    ZVP_IMG_SUB_OPENGATE,
    ZVP_IMG_SUB_HIRES,
    ZVP_IMG_SUB_HIGHFPS,
#endif
#if ZVP_FEAT_CRAW
    ZVP_IMG_SUB_EXTREC,
#endif
#if ZVP_FEAT_SAFETY_SHUTTER
    ZVP_IMG_SUB_SAFETY,
#endif
#if ZVP_FEAT_BEAUTY_PROBE
    ZVP_IMG_SUB_BEAUTY,
#endif
#if ZVP_ENABLE_RAW14_PATCH
    ZVP_IMG_SUB_RAW,
#endif
} zvp_img_sub_t;

typedef enum {
    ZVP_IMG_KIND_OPENGATE = 0,
    ZVP_IMG_KIND_OVERSAMPLE,
    ZVP_IMG_KIND_HIGHFPS,
    ZVP_IMG_KIND_EXTREC,
    ZVP_IMG_KIND_SAFETY,
    ZVP_IMG_KIND_BEAUTY,
    ZVP_IMG_KIND_RAW14,
    ZVP_IMG_KIND_VMETA,
    ZVP_IMG_KIND_FLOG,
    ZVP_IMG_KIND_AWB,
    ZVP_IMG_KIND_RECLOCK,
} zvp_img_row_kind_t;

#define ZVP_IMG_MAX_MAIN_ROWS 11

typedef struct zvp_imaging_ui_ctx {
    lv_obj_t           *page;
    zvp_img_sub_t       submode;

    /* Main V2 scrollable list */
    lv_obj_t           *main_list;
    zvp_ui_v2_row_t     main_rows[ZVP_IMG_MAX_MAIN_ROWS];
    zvp_img_row_kind_t  main_kinds[ZVP_IMG_MAX_MAIN_ROWS];
    int                 main_count;
    lv_obj_t           *last_main_focus;

#if ZVP_FEAT_HIRES
    /* OpenGate 3:2 submenu */
    lv_obj_t           *sub_opengate;
    lv_obj_t           *btn_og_back;
    zvp_ui_v2_subrow_t  og_rows[5];
    lv_obj_t           *og_status_box;
    lv_obj_t           *og_status_lbl;

    /* 4K / FHD Oversampling submenu */
    lv_obj_t           *sub_hires;
    lv_obj_t           *btn_hr_back;
    zvp_ui_v2_subrow_t  hr_rows[5];
    lv_obj_t           *hr_status_box;
    lv_obj_t           *hr_status_lbl;

    /* FHD High-FPS Bitrate submenu */
    lv_obj_t           *sub_highfps;
    lv_obj_t           *btn_hf_back;
    zvp_ui_v2_subrow_t  hf_rows[4];
    lv_obj_t           *hf_status_box;
    lv_obj_t           *hf_status_lbl;

    /* Picker caches */
    uint8_t             og_fps;     /* 0=24p, 1=25p, 2=30p, 3=50p [Exp], 4=60p [Exp] */
    uint8_t             og_depth;   /* 0=10bit, 1=8bit */
    uint8_t             og_fmt;     /* 0=4:2:2, 1=4:2:0 */
    uint8_t             og_rate;    /* 0=50M, 1=100M, 2=150M, 3=200M */

    uint8_t             os_res;     /* 0=FHD, 1=4K */
    uint8_t             os_fps;     /* 0=24p(6K), 1=25p(6K), 2=30p(4.9K) */
    uint8_t             os_depth;   /* 0=10bit, 1=8bit */
    uint8_t             os_fmt;     /* 0=4:2:2, 1=4:2:0 */
    uint8_t             os_rate;    /* 0..3 */

    char                status_override[160];
#endif

#if ZVP_FEAT_CRAW
    lv_obj_t           *sub_extrec;
    lv_obj_t           *btn_er_back;
    zvp_ui_v2_subrow_t  er_rows[4];
    lv_obj_t           *er_status_box;
    lv_obj_t           *er_status_lbl;
    uint8_t             er_target;   /* 0=PC USB */
    uint8_t             er_res;      /* 0=FHD 30P, 1=3:2 30P, 2=3:2 24P */
    uint8_t             er_uncomp;   /* 0=cRAW, 1=12-bit Uncomp RAW */
    bool                er_og_owned;
    int32_t             er_sync_rc;
#endif

#if ZVP_FEAT_SAFETY_SHUTTER
    lv_obj_t           *sub_safety;
#endif
#if ZVP_FEAT_BEAUTY_PROBE
    lv_obj_t           *sub_beauty;
#endif
#if ZVP_ENABLE_RAW14_PATCH
    lv_obj_t           *sub_raw;
    lv_obj_t           *btn_raw_back;
    zvp_ui_v2_subrow_t  raw_rows[7];
    lv_obj_t           *raw_status_box;
    lv_obj_t           *raw_status_lbl;
#endif
} zvp_imaging_ui_ctx_t;

static zvp_imaging_ui_ctx_t s_img;

/* ============================================================================
 * 硬件视频模式与参数合法性矩阵
 * ========================================================================== */
#if ZVP_FEAT_HIRES

static bool hires_unpack_mode(zvp_hires_mode_t mode,
                              uint8_t *out_res, uint8_t *out_depth,
                              uint8_t *out_fmt, uint8_t *out_rate)
{
    uint8_t r = 0u, d = 0u, f = 0u, rt = 2u;
    switch (mode) {
    case ZVP_HIRES_MODE_49K_100M:       r = 0u; d = 0u; f = 0u; rt = 1u; break;
    case ZVP_HIRES_MODE_49K_150M:       r = 0u; d = 0u; f = 0u; rt = 2u; break;
    case ZVP_HIRES_MODE_49K_200M:       r = 0u; d = 0u; f = 0u; rt = 3u; break;
    case ZVP_HIRES_MODE_49K_8B_100M:    r = 0u; d = 1u; f = 0u; rt = 1u; break;
    case ZVP_HIRES_MODE_49K_8B_150M:    r = 0u; d = 1u; f = 0u; rt = 2u; break;
    case ZVP_HIRES_MODE_49K_8B_200M:    r = 0u; d = 1u; f = 0u; rt = 3u; break;
    case ZVP_HIRES_MODE_49K_4K_150M:    r = 1u; d = 1u; f = 1u; rt = 2u; break;
    case ZVP_HIRES_MODE_49K_4K_200M:    r = 1u; d = 1u; f = 1u; rt = 3u; break;
    case ZVP_HIRES_MODE_HD_8B_420_100M: r = 2u; d = 1u; f = 1u; rt = 1u; break;
    case ZVP_HIRES_MODE_HD_8B_420_150M: r = 2u; d = 1u; f = 1u; rt = 2u; break;
    case ZVP_HIRES_MODE_HD_8B_420_200M: r = 2u; d = 1u; f = 1u; rt = 3u; break;
    case ZVP_HIRES_MODE_HD_8B_422_50M:  r = 2u; d = 1u; f = 0u; rt = 0u; break;
    case ZVP_HIRES_MODE_HD_8B_422_100M: r = 2u; d = 1u; f = 0u; rt = 1u; break;
    case ZVP_HIRES_MODE_HD_8B_422_150M: r = 2u; d = 1u; f = 0u; rt = 2u; break;
    case ZVP_HIRES_MODE_HD_8B_422_200M: r = 2u; d = 1u; f = 0u; rt = 3u; break;
    case ZVP_HIRES_MODE_HD_10B_422_50M: r = 2u; d = 0u; f = 0u; rt = 0u; break;
    case ZVP_HIRES_MODE_HD_10B_422_100M:r = 2u; d = 0u; f = 0u; rt = 1u; break;
    case ZVP_HIRES_MODE_HD_10B_422_150M:r = 2u; d = 0u; f = 0u; rt = 2u; break;
    case ZVP_HIRES_MODE_HD_10B_422_200M:r = 2u; d = 0u; f = 0u; rt = 3u; break;
    case ZVP_HIRES_MODE_HD5060_8B_420_100M: r = 3u; d = 1u; f = 1u; rt = 1u; break;
    case ZVP_HIRES_MODE_HD5060_8B_420_150M: r = 3u; d = 1u; f = 1u; rt = 2u; break;
    case ZVP_HIRES_MODE_HD5060_8B_420_200M: r = 3u; d = 1u; f = 1u; rt = 3u; break;
    case ZVP_HIRES_MODE_HD5060_8B_422_50M:  r = 3u; d = 1u; f = 0u; rt = 0u; break;
    case ZVP_HIRES_MODE_HD5060_8B_422_100M: r = 3u; d = 1u; f = 0u; rt = 1u; break;
    case ZVP_HIRES_MODE_HD5060_8B_422_150M: r = 3u; d = 1u; f = 0u; rt = 2u; break;
    case ZVP_HIRES_MODE_HD5060_8B_422_200M: r = 3u; d = 1u; f = 0u; rt = 3u; break;
    case ZVP_HIRES_MODE_HD5060_10B_422_50M: r = 3u; d = 0u; f = 0u; rt = 0u; break;
    case ZVP_HIRES_MODE_HD5060_10B_422_100M:r = 3u; d = 0u; f = 0u; rt = 1u; break;
    case ZVP_HIRES_MODE_HD5060_10B_422_150M:r = 3u; d = 0u; f = 0u; rt = 2u; break;
    case ZVP_HIRES_MODE_HD5060_10B_422_200M:r = 3u; d = 0u; f = 0u; rt = 3u; break;
    default: return false;
    }
    if (out_res) *out_res = r;
    if (out_depth) *out_depth = d;
    if (out_fmt) *out_fmt = f;
    if (out_rate) *out_rate = rt;
    return true;
}

static zvp_hires_mode_t hires_resolve_mode(uint8_t res, uint8_t depth, uint8_t fmt, uint8_t rate)
{
    if (res == 0u) {
        if (fmt != 0u || rate < 1u || rate > 3u) return ZVP_HIRES_MODE_COUNT;
        if (depth == 0u) {
            return (zvp_hires_mode_t)((rate == 1u) ? ZVP_HIRES_MODE_49K_100M :
                                      (rate == 2u) ? ZVP_HIRES_MODE_49K_150M : ZVP_HIRES_MODE_49K_200M);
        }
        if (depth == 1u) {
            return (zvp_hires_mode_t)(ZVP_HIRES_MODE_49K_8B_100M + (rate - 1u));
        }
        return ZVP_HIRES_MODE_COUNT;
    }
    if (res == 1u) {
        if (depth == 1u && fmt == 1u) {
            if (rate == 2u) return ZVP_HIRES_MODE_49K_4K_150M;
            if (rate == 3u) return ZVP_HIRES_MODE_49K_4K_200M;
        }
        return ZVP_HIRES_MODE_COUNT;
    }
    if (res == 2u) {
        if (rate > 3u) return ZVP_HIRES_MODE_COUNT;
        if (depth == 1u && fmt == 1u) {
            if (rate == 0u) return ZVP_HIRES_MODE_OFF;
            return (zvp_hires_mode_t)(ZVP_HIRES_MODE_HD_8B_420_100M + (rate - 1u));
        }
        if (depth == 1u && fmt == 0u) {
            return (zvp_hires_mode_t)(ZVP_HIRES_MODE_HD_8B_422_50M + rate);
        }
        if (depth == 0u && fmt == 0u) {
            return (zvp_hires_mode_t)(ZVP_HIRES_MODE_HD_10B_422_50M + rate);
        }
    }
    if (res == 3u) {
        if (rate > 3u) return ZVP_HIRES_MODE_COUNT;
        if (depth == 1u && fmt == 1u) {
            if (rate == 0u) return ZVP_HIRES_MODE_OFF;
            return (zvp_hires_mode_t)(ZVP_HIRES_MODE_HD5060_8B_420_100M + (rate - 1u));
        }
        if (depth == 1u && fmt == 0u) {
            return (zvp_hires_mode_t)(ZVP_HIRES_MODE_HD5060_8B_422_50M + rate);
        }
        if (depth == 0u && fmt == 0u) {
            return (zvp_hires_mode_t)(ZVP_HIRES_MODE_HD5060_10B_422_50M + rate);
        }
    }
    return ZVP_HIRES_MODE_COUNT;
}

static bool hires_depth_supported(uint8_t res, uint8_t d)
{
    return (res == 0u || res == 2u || res == 3u) ? (d <= 1u) : (d == 1u);
}

static void ui_sync_camera_movie_spec(zvp_runtime_t *rt)
{
    if (!rt) return;
    zvp_movie_spec_t want = zvp_hires_required_movie_spec((uint8_t)rt->hires.mode, (uint8_t)rt->opengate.mode);
    rt->movie_sync_rc = zvp_bridge_sync_movie_rec_preset(want);
}

static void sync_pickers_from_rt(const zvp_runtime_t *rt)
{
    if (!rt) return;
    zvp_hires_mode_t eff_hr = rt->hires_photo_suspended ? rt->hires_suspended_mode : rt->hires.mode;
    zvp_opengate_mode_t eff_og = rt->hires_photo_suspended ? rt->og_suspended_mode : rt->opengate.mode;
    uint8_t r = 0u, d = 0u, f = 0u, rt_i = 2u;
    bool unpacked = hires_unpack_mode(eff_hr, &r, &d, &f, &rt_i);

    if (eff_og == ZVP_OPENGATE_MODE_BINNING_24P) {
        s_img.og_fps = 0u;
        if (unpacked && (r == 2u || r == 3u)) {
            s_img.og_depth = d;
            s_img.og_fmt = f;
            s_img.og_rate = rt_i;
        }
    } else if (eff_og == ZVP_OPENGATE_MODE_BINNING_30P) {
        if (s_img.og_fps != 1u && s_img.og_fps != 2u) {
            s_img.og_fps = 2u;
        }
        if (unpacked && (r == 2u || r == 3u)) {
            s_img.og_depth = d;
            s_img.og_fmt = f;
            s_img.og_rate = rt_i;
        }
    } else if (eff_og == ZVP_OPENGATE_MODE_OG32_50P) {
        s_img.og_fps = 3u;
        if (unpacked && (r == 2u || r == 3u)) {
            s_img.og_depth = d;
            s_img.og_fmt = f;
            s_img.og_rate = rt_i;
        }
    } else if (eff_og == ZVP_OPENGATE_MODE_OG32_60P) {
        s_img.og_fps = 4u;
        if (unpacked && (r == 2u || r == 3u)) {
            s_img.og_depth = d;
            s_img.og_fmt = f;
            s_img.og_rate = rt_i;
        }
    } else if (unpacked && (r == 0u || r == 1u)) {
        s_img.os_res = r;
        s_img.os_depth = d;
        s_img.os_fmt = f;
        s_img.os_rate = rt_i;
    }
}

static void trigger_hires_disable_all(zvp_runtime_t *rt, const char *src, bool clear_hd60)
{
    if (!rt) return;
    s_img.status_override[0] = '\0';
    rt->hires_photo_suspended = false;
    rt->hires_suspended_mode = ZVP_HIRES_MODE_OFF;
    rt->og_suspended_mode = ZVP_OPENGATE_MODE_OFF;
    rt->hires_movie_ready_since_ms = 0u;
    rt->hires_photo_seen_streak = 0u;
    zvp_hires_set_mode(&rt->hires, ZVP_HIRES_MODE_OFF);
    if (clear_hd60) {
        if (rt->hires.hd60_rate != 0u || rt->hires.hd60_100m) {
            (void)zvp_hires_set_hd60_tier(&rt->hires, 0u);
        }
        if (rt->hires.hd120_rate != 0u) {
            (void)zvp_hires_set_hd120_tier(&rt->hires, 0u);
        }
    }
    if (rt->opengate.mode != ZVP_OPENGATE_MODE_OFF) {
        zvp_opengate_set_mode(&rt->opengate, ZVP_OPENGATE_MODE_OFF);
    }
    ui_sync_camera_movie_spec(rt);
    if (rt->hires.hd60_rate == 0u && rt->hires.hd120_rate == 0u) {
        rt->hires_trial_armed = false;
        rt->hires_trial_armed_ms = 0u;
    }
    zvp_runtime_save_prefs();
    zvp_logf("[hires] off(%s) -> hires=%u hd60=%u hd120=%u og=%u m_sync=%d", src ? src : "?",
             (unsigned)rt->hires.mode, (unsigned)rt->hires.hd60_rate,
             (unsigned)rt->hires.hd120_rate, (unsigned)rt->opengate.mode, (int)rt->movie_sync_rc);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_hires_select_mode(zvp_runtime_t *rt, zvp_hires_mode_t mode, const char *src)
{
    if (!rt || (uint32_t)mode >= ZVP_HIRES_MODE_COUNT) return;
    bool photo_known = false;
    bool in_photo = zvp_bridge_is_photo_or_non_movie(&photo_known);
    if (photo_known && in_photo && zvp_hires_is_photo_sensitive((uint8_t)mode, 0u)) {
        if (rt->hires.mode > ZVP_HIRES_MODE_OFF) {
            (void)zvp_hires_set_mode(&rt->hires, ZVP_HIRES_MODE_OFF);
        }
        if (rt->opengate.mode != ZVP_OPENGATE_MODE_OFF) {
            (void)zvp_opengate_set_mode(&rt->opengate, ZVP_OPENGATE_MODE_OFF);
        }
        rt->hires_photo_suspended = true;
        rt->hires_suspended_mode = mode;
        rt->og_suspended_mode = ZVP_OPENGATE_MODE_OFF;
        rt->hires_movie_ready_since_ms = 0u;
        rt->hires_photo_seen_streak = 0u;
        if (rt->hires.hd60_rate == 0u && rt->hires.hd120_rate == 0u) {
            rt->hires_trial_armed = false;
            rt->hires_trial_armed_ms = 0u;
        }
        zvp_runtime_save_prefs();
        snprintf(s_img.status_override, sizeof(s_img.status_override), "%s",
                 ZVP_TR("当前拍照模式已暂停 · 切回录像自动生效",
                        "Photo mode: staged, auto-activates in Movie mode",
                        "Che do chup: tam hoan · tu bat khi quay",
                        "静止画のため待機中 ・ 動画切替で有効化",
                        "โหมดภาพนิ่ง: รอทำงานอัตโนมัติในโหมดวิดีโอ",
                        "Mode foto: dijeda, aktif otomatis di Video",
                        "目前拍照模式已暫停 · 切回錄影自動生效"));
        zvp_logf("[hires] select(%s) in still/photo mode -> staged hires=%u",
                 src ? src : "?", (unsigned)mode);
        zvp_ui_refresh(&rt->ui);
        return;
    }

    s_img.status_override[0] = '\0';
    rt->hires_photo_suspended = false;
    rt->hires_suspended_mode = ZVP_HIRES_MODE_OFF;
    rt->og_suspended_mode = ZVP_OPENGATE_MODE_OFF;
    rt->hires_movie_ready_since_ms = 0u;
    rt->hires_photo_seen_streak = 0u;

    zvp_hires_mode_t prev_hr = rt->hires.mode;
    zvp_opengate_mode_t prev_og = rt->opengate.mode;
    zvp_movie_spec_t want_spec = zvp_hires_required_movie_spec((uint8_t)mode,
                                                               ZVP_OPENGATE_MODE_OFF);
    zvp_movie_spec_t prev_spec = zvp_hires_required_movie_spec((uint8_t)prev_hr,
                                                               (uint8_t)prev_og);
    bool prev_active = (prev_hr > ZVP_HIRES_MODE_OFF ||
                        prev_og != ZVP_OPENGATE_MODE_OFF);
    bool prev_off_for_sync = false;
    if (prev_active && prev_spec != want_spec) {
        if (prev_hr > ZVP_HIRES_MODE_OFF) {
            (void)zvp_hires_set_mode(&rt->hires, ZVP_HIRES_MODE_OFF);
        }
        if (prev_og != ZVP_OPENGATE_MODE_OFF) {
            (void)zvp_opengate_set_mode(&rt->opengate, ZVP_OPENGATE_MODE_OFF);
        }
        prev_off_for_sync = true;
    } else if (prev_og != ZVP_OPENGATE_MODE_OFF) {
        (void)zvp_opengate_set_mode(&rt->opengate, ZVP_OPENGATE_MODE_OFF);
        prev_off_for_sync = true;
    }

    rt->movie_sync_rc = zvp_bridge_sync_movie_rec_preset(want_spec);
    int rc = zvp_hires_set_mode(&rt->hires, mode);
    if (rc == 0) {
        if (mode != ZVP_HIRES_MODE_OFF) {
            zvp_runtime_arm_hires_trial(zvp_monotonic_ms());
        } else {
            rt->hires_trial_armed = false;
            rt->hires_trial_armed_ms = 0u;
            zvp_runtime_save_prefs();
        }
    } else if (prev_off_for_sync) {
        if (prev_hr > ZVP_HIRES_MODE_OFF) (void)zvp_hires_set_mode(&rt->hires, prev_hr);
        if (prev_og != ZVP_OPENGATE_MODE_OFF) (void)zvp_opengate_set_mode(&rt->opengate, prev_og);
        (void)zvp_bridge_sync_movie_rec_preset(prev_spec);
    }
    zvp_logf("[hires] select(%s) -> target=%u active=%u rc=%d m_sync=%d",
             src ? src : "?", (unsigned)mode, (unsigned)rt->hires.mode, rc,
             (int)rt->movie_sync_rc);
    zvp_ui_refresh(&rt->ui);
}

static void set_opengate_sync_fail_status(int rc, uint8_t fps)
{
    if (fps >= 3u) {
        snprintf(s_img.status_override, sizeof(s_img.status_override),
                 ZVP_TR("50/60p 需相机菜单先选 XAVC S HD (rc=%d)",
                        "50/60p requires camera menu XAVC S HD (rc=%d)",
                        "50/60p cần Menu máy ảnh XAVC S HD (rc=%d)",
                        "50/60p: 本体側を XAVC S HD へ (rc=%d)",
                        "50/60p ต้องเลือก XAVC S HD ที่เมนูกล้อง (rc=%d)",
                        "50/60p perlu menu XAVC S HD kamera (rc=%d)",
                        "50/60p 需相機選單先選 XAVC S HD (rc=%d)"),
                 rc);
        return;
    }
    snprintf(s_img.status_override, sizeof(s_img.status_override),
             ZVP_TR("OpenGate 需原厂 FHD (rc=%d)",
                    "OpenGate needs stock FHD (rc=%d)",
                    "OpenGate cần chuẩn FHD gốc (rc=%d)",
                    "OpenGate: stock FHD (rc=%d)",
                    "OpenGate ต้องใช้ FHD เดิม (rc=%d)",
                    "OpenGate perlu FHD bawaan (rc=%d)",
                    "OpenGate 需原廠 FHD (rc=%d)"),
             rc);
}

static void trigger_binning_combo_apply(zvp_runtime_t *rt, uint8_t fps,
                                        zvp_hires_mode_t target_hd, const char *src)
{
    if (!rt || (uint32_t)target_hd >= ZVP_HIRES_MODE_COUNT) return;
    zvp_opengate_mode_t og_target = ZVP_OPENGATE_MODE_OG32_30P;
    if (fps == 0u) og_target = ZVP_OPENGATE_MODE_OG32_24P;
    else if (fps == 3u) og_target = ZVP_OPENGATE_MODE_OG32_50P;
    else if (fps == 4u) og_target = ZVP_OPENGATE_MODE_OG32_60P;
    bool photo_known = false;
    bool in_photo = zvp_bridge_is_photo_or_non_movie(&photo_known);
    if (photo_known && in_photo) {
        if (rt->hires.mode > ZVP_HIRES_MODE_OFF) {
            (void)zvp_hires_set_mode(&rt->hires, ZVP_HIRES_MODE_OFF);
        }
        if (rt->opengate.mode != ZVP_OPENGATE_MODE_OFF) {
            (void)zvp_opengate_set_mode(&rt->opengate, ZVP_OPENGATE_MODE_OFF);
        }
        rt->hires_photo_suspended = true;
        rt->hires_suspended_mode = target_hd;
        rt->og_suspended_mode = og_target;
        rt->hires_movie_ready_since_ms = 0u;
        rt->hires_photo_seen_streak = 0u;
        if (rt->hires.hd60_rate == 0u && rt->hires.hd120_rate == 0u) {
            rt->hires_trial_armed = false;
            rt->hires_trial_armed_ms = 0u;
        }
        zvp_runtime_save_prefs();
        snprintf(s_img.status_override, sizeof(s_img.status_override), "%s",
                 ZVP_TR("当前拍照模式已暂停 OpenGate · 切回录像自动生效",
                        "Photo mode: OpenGate staged, auto-activates in Movie mode",
                        "Che do chup: tam hoan OpenGate · tu bat khi quay",
                        "静止画のため OpenGate 待機中 ・ 動画切替で有効化",
                        "โหมดภาพนิ่ง: รอเปิด OpenGate อัตโนมัติในโหมดวิดีโอ",
                        "Mode foto: OpenGate dijeda, aktif otomatis di Video",
                        "目前拍照模式已暫停 OpenGate · 切回錄影自動生效"));
        zvp_logf("[opengate] select(%s) in still/photo mode -> staged og=%u hires=%u",
                 src ? src : "?", (unsigned)og_target, (unsigned)target_hd);
        zvp_ui_refresh(&rt->ui);
        return;
    }

    s_img.status_override[0] = '\0';
    rt->hires_photo_suspended = false;
    rt->hires_suspended_mode = ZVP_HIRES_MODE_OFF;
    rt->og_suspended_mode = ZVP_OPENGATE_MODE_OFF;
    rt->hires_movie_ready_since_ms = 0u;
    rt->hires_photo_seen_streak = 0u;

    zvp_hires_mode_t prev_hr = rt->hires.mode;
    zvp_opengate_mode_t prev_og = rt->opengate.mode;
    zvp_movie_spec_t want_spec = zvp_hires_required_movie_spec((uint8_t)target_hd,
                                                               (uint8_t)og_target);
    zvp_movie_spec_t prev_spec = zvp_hires_required_movie_spec((uint8_t)prev_hr,
                                                               (uint8_t)prev_og);
    bool prev_active = (prev_hr > ZVP_HIRES_MODE_OFF ||
                        prev_og != ZVP_OPENGATE_MODE_OFF);
    bool prev_off_for_sync = false;
    if (prev_active && prev_spec != want_spec) {
        if (prev_hr > ZVP_HIRES_MODE_OFF) {
            (void)zvp_hires_set_mode(&rt->hires, ZVP_HIRES_MODE_OFF);
        }
        if (prev_og != ZVP_OPENGATE_MODE_OFF) {
            (void)zvp_opengate_set_mode(&rt->opengate, ZVP_OPENGATE_MODE_OFF);
        }
        prev_off_for_sync = true;
    }

    int sync_rc = zvp_bridge_sync_movie_rec_preset(want_spec);
    rt->movie_sync_rc = sync_rc;
    if (sync_rc != 0) {
        if (prev_off_for_sync) {
            if (prev_hr > ZVP_HIRES_MODE_OFF) (void)zvp_hires_set_mode(&rt->hires, prev_hr);
            if (prev_og != ZVP_OPENGATE_MODE_OFF) (void)zvp_opengate_set_mode(&rt->opengate, prev_og);
        }
        if (prev_active) {
            (void)zvp_bridge_sync_movie_rec_preset(prev_spec);
        }
        set_opengate_sync_fail_status(sync_rc, fps);
        zvp_logf("[opengate] blocked(%s): FHD sync rc=%d target_hd=%u og=%u spec=%u",
                 src ? src : "?", sync_rc, (unsigned)target_hd,
                 (unsigned)og_target, (unsigned)want_spec);
        zvp_ui_refresh(&rt->ui);
        return;
    }

    int hrc = zvp_hires_set_mode(&rt->hires, target_hd);
    if (hrc != 0) {
        if (prev_hr > ZVP_HIRES_MODE_OFF) {
            (void)zvp_hires_set_mode(&rt->hires, prev_hr);
        } else {
            (void)zvp_hires_set_mode(&rt->hires, ZVP_HIRES_MODE_OFF);
        }
        if (prev_og != ZVP_OPENGATE_MODE_OFF) {
            (void)zvp_opengate_set_mode(&rt->opengate, prev_og);
        }
        (void)zvp_bridge_sync_movie_rec_preset(prev_spec);
        zvp_logf("[opengate] hires fail(%s): target=%u rc=%d msg=%s",
                 src ? src : "?", (unsigned)target_hd, hrc, rt->hires.status_msg);
        zvp_ui_refresh(&rt->ui);
        return;
    }
    if (zvp_opengate_set_mode(&rt->opengate, og_target) != 0) {
        if (prev_hr > ZVP_HIRES_MODE_OFF) {
            (void)zvp_hires_set_mode(&rt->hires, prev_hr);
        } else {
            (void)zvp_hires_set_mode(&rt->hires, ZVP_HIRES_MODE_OFF);
        }
        if (prev_off_for_sync && prev_og != ZVP_OPENGATE_MODE_OFF) {
            (void)zvp_opengate_set_mode(&rt->opengate, prev_og);
        }
        (void)zvp_bridge_sync_movie_rec_preset(prev_spec);
        zvp_logf("[opengate] apply fail(%s): og=%u last_err=%d msg=%s",
                 src ? src : "?", (unsigned)og_target,
                 (int)rt->opengate.last_err, rt->opengate.status_msg);
        zvp_ui_refresh(&rt->ui);
        return;
    }
    rt->movie_sync_rc = 0;
    zvp_runtime_arm_hires_trial(zvp_monotonic_ms());
    zvp_logf("[opengate] select(%s) -> og=%u hires=%u spec=%u tkhd_hook=%d",
             src ? src : "?", (unsigned)rt->opengate.mode, (unsigned)rt->hires.mode,
             (unsigned)want_spec, rt->opengate.tkhd_hook_installed ? 1 : 0);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_hd60_tier_set(zvp_runtime_t *rt, uint8_t tier, const char *src)
{
    if (!rt || tier > 3u) return;
    int rc = zvp_hires_set_hd60_tier(&rt->hires, tier);
    if (rc == 0) {
        if (tier != 0u) {
            zvp_runtime_arm_hires_trial(zvp_monotonic_ms());
        } else {
            if (rt->hires.mode == ZVP_HIRES_MODE_OFF &&
                rt->opengate.mode == ZVP_OPENGATE_MODE_OFF &&
                rt->hires.hd120_rate == 0u) {
                rt->hires_trial_armed = false;
                rt->hires_trial_armed_ms = 0u;
            }
            zvp_runtime_save_prefs();
        }
    }
    zvp_logf("[hires] hd60(%s) -> tier=%u active=%u rc=%d",
             src ? src : "?", (unsigned)tier,
             (unsigned)rt->hires.hd60_rate, rc);
    zvp_ui_refresh(&rt->ui);
}

static void trigger_hd120_tier_set(zvp_runtime_t *rt, uint8_t tier, const char *src)
{
    if (!rt || tier > 2u) return;
    int rc = zvp_hires_set_hd120_tier(&rt->hires, tier);
    if (rc == 0) {
        if (tier != 0u) {
            zvp_runtime_arm_hires_trial(zvp_monotonic_ms());
        } else {
            if (rt->hires.mode == ZVP_HIRES_MODE_OFF &&
                rt->opengate.mode == ZVP_OPENGATE_MODE_OFF &&
                rt->hires.hd60_rate == 0u) {
                rt->hires_trial_armed = false;
                rt->hires_trial_armed_ms = 0u;
            }
            zvp_runtime_save_prefs();
        }
    }
    zvp_logf("[hires] hd120(%s) -> tier=%u active=%u rc=%d",
             src ? src : "?", (unsigned)tier,
             (unsigned)rt->hires.hd120_rate, rc);
    zvp_ui_refresh(&rt->ui);
}
#endif /* ZVP_FEAT_HIRES */

/* ============================================================================
 * 14-bit RAW 底层操作
 * ========================================================================== */
#if ZVP_ENABLE_RAW14_PATCH
static uint8_t *raw14_slot(zvp_raw14_config_t *cfg, uint8_t row)
{
    switch (row) {
    case 0: return &cfg->mech_single;
    case 1: return &cfg->mech_burst;
    case 2: return &cfg->mech_bracket;
    case 3: return &cfg->silent_single;
    case 4: return &cfg->silent_burst;
    case 5: return &cfg->silent_bracket;
    default: return NULL;
    }
}

static uint8_t raw14_bit_ro(const zvp_raw14_config_t *cfg, uint8_t row)
{
    switch (row) {
    case 0: return cfg->mech_single ? 1u : 0u;
    case 1: return cfg->mech_burst ? 1u : 0u;
    case 2: return cfg->mech_bracket ? 1u : 0u;
    case 3: return cfg->silent_single ? 1u : 0u;
    case 4: return cfg->silent_burst ? 1u : 0u;
    case 5: return cfg->silent_bracket ? 1u : 0u;
    default: return 0u;
    }
}

static void raw14_set_enabled(zvp_runtime_t *rt, bool enable, const char *src)
{
    if (!rt) return;
    rt->raw14.enabled = enable ? 1u : 0u;
    if (enable) {
        (void)zvp_raw14_patch_apply(&rt->raw14);
    } else {
        (void)zvp_raw14_patch_restore();
    }
    zvp_runtime_save_prefs();
    zvp_logf("[raw14] %s enabled=%u applied=%d",
             src ? src : "ui", (unsigned)rt->raw14.enabled,
             zvp_raw14_patch_is_applied() ? 1 : 0);
    zvp_ui_refresh(&rt->ui);
}

static void raw14_apply(zvp_runtime_t *rt, uint8_t row, uint8_t bit, const char *src)
{
    if (!rt || row >= 6u) return;
    if (row >= 3u && bit != 0u) {
        zvp_logf("[raw14] %s row=%u 14-bit blocked (silent shutter fixed 12-bit)",
                 src ? src : "ui", (unsigned)row);
        zvp_ui_refresh(&rt->ui);
        return;
    }
    uint8_t *slot = raw14_slot(&rt->raw14, row);
    if (!slot) return;
    rt->raw14.enabled = 1u;
    *slot = bit ? 1u : 0u;
    if (row == 1u || row == 2u) {
        rt->raw14.mech_burst = rt->raw14.mech_bracket = *slot;
    } else if (row >= 3u) {
        rt->raw14.silent_single = 0u;
        rt->raw14.silent_burst = 0u;
        rt->raw14.silent_bracket = 0u;
    }
    zvp_raw14_patch_sanitize(&rt->raw14);
    (void)zvp_raw14_patch_apply(&rt->raw14);
    zvp_runtime_save_prefs();
    zvp_logf("[raw14] %s row=%u -> %u-bit applied=%d",
             src ? src : "ui", (unsigned)row, bit ? 14u : 12u,
             zvp_raw14_patch_is_applied() ? 1 : 0);
    zvp_ui_refresh(&rt->ui);
}

static void raw14_format_summary(const zvp_raw14_config_t *cfg, char *buf, size_t cap)
{
    if (!cfg || !buf || cap == 0u) return;
    snprintf(buf, cap,
             ZVP_TR("机械:单%u/连%u/包%u · 静音:12bit",
                    "Mech:1-%u/C-%u/B-%u · Silent:12bit",
                    "Co:%u/%u/%u · Tĩnh:12bit",
                    "機械:単%u/連%u/B%u · 静音:12bit",
                    "กลไก:%u/%u/%u · เงียบ:12bit",
                    "Mek:%u/%u/%u · Senyap:12bit",
                    "機械:單%u/連%u/包%u · 靜音:12bit"),
             cfg->mech_single ? 14u : 12u,
             cfg->mech_burst ? 14u : 12u,
             cfg->mech_bracket ? 14u : 12u);
}
#endif

/* ============================================================================
 * USB cRAW 外录底层操作
 * ========================================================================== */
#if ZVP_FEAT_CRAW
static void er_sync_shm_geom(zvp_runtime_t *rt, uint8_t res)
{
    if (!rt || !rt->craw.liro_installed ||
        !rt->craw.ops.phys_read || !rt->craw.ops.phys_write) {
        return;
    }
    zvp_craw_shm_t shm;
    memset(&shm, 0, sizeof(shm));
    if (rt->craw.ops.phys_read(ZVP_CRAW_SHM_PA, &shm, sizeof(shm)) != 0 ||
        shm.magic != ZVP_CRAW_SHM_MAGIC ||
        shm.rec_state != 0u) {
        return;
    }
    bool use_og = (res == 1u || res == 2u);
    bool use_uncomp = (s_img.er_uncomp != 0u);
    uint32_t new_flags = shm.flags;
    new_flags = use_og ? (new_flags | ZVP_CRAW_FLAG_W0_OPENGATE)
                       : (new_flags & ~ZVP_CRAW_FLAG_W0_OPENGATE);
    new_flags = use_uncomp ? (new_flags | (1u << 18))
                           : (new_flags & ~(1u << 18));
    uint32_t want_w = use_og ? ZVP_CRAW_W0_OG_W : ZVP_CRAW_W0_HD_W;
    uint32_t want_h = use_og ? ZVP_CRAW_W0_OG_H : ZVP_CRAW_W0_HD_H;
    uint32_t want_stride = use_og
                               ? (use_uncomp ? ZVP_CRAW_W0_OG_UNCOMP_STRIDE : ZVP_CRAW_W0_OG_CRAW_STRIDE)
                               : (use_uncomp ? ZVP_CRAW_W0_HD_UNCOMP_STRIDE : ZVP_CRAW_W0_HD_CRAW_STRIDE);
    uint32_t pool_bytes = (rt->craw.pool_allocated && rt->craw.block_count > 0u)
                              ? rt->craw.blocks[0].size
                              : shm.ring_total_bytes;
    uint32_t want_slots = (want_stride > 0u) ? (pool_bytes / want_stride) : 0u;

    (void)rt->craw.ops.phys_write(
        ZVP_CRAW_SHM_PA + offsetof(zvp_craw_shm_t, flags),
        &new_flags, sizeof(new_flags));
    if (want_slots >= 2u) {
        uint32_t geom[2] = { want_stride, want_slots };
        (void)rt->craw.ops.phys_write(
            ZVP_CRAW_SHM_PA + offsetof(zvp_craw_shm_t, frame_stride),
            geom, sizeof(geom));
        rt->craw.frame_bytes = want_stride;
        rt->craw.total_slots = want_slots;
    }
    uint32_t wh[2] = { want_w, want_h };
    (void)rt->craw.ops.phys_write(
        ZVP_CRAW_SHM_PA + offsetof(zvp_craw_shm_t, target_w),
        wh, sizeof(wh));
}

static bool er_apply_og_for_res(zvp_runtime_t *rt, uint8_t res, bool armed)
{
    if (!rt) return false;
    if (armed && (res == 1u || res == 2u)) {
        zvp_opengate_mode_t want_og = (res == 2u)
                                          ? ZVP_OPENGATE_MODE_BINNING_24P
                                          : ZVP_OPENGATE_MODE_BINNING_30P;
        zvp_movie_spec_t want_spec = (res == 2u) ? ZVP_MOVIE_SPEC_HD_24P : ZVP_MOVIE_SPEC_HD_30P;
        s_img.er_sync_rc = zvp_bridge_sync_movie_rec_preset(want_spec);
        if (s_img.er_sync_rc != 0) {
            zvp_logf("[extrec] OpenGate blocked: FHD sync rc=%d res=%u",
                     (int)s_img.er_sync_rc, (unsigned)res);
            return false;
        }
        if (rt->opengate.mode != want_og) {
            if (zvp_opengate_set_mode(&rt->opengate, want_og) != 0) {
                s_img.er_sync_rc = -EIO;
                return false;
            }
            s_img.er_og_owned = true;
        }
        return true;
    } else if (s_img.er_og_owned) {
        if (zvp_opengate_set_mode(&rt->opengate, ZVP_OPENGATE_MODE_OFF) == 0) {
            s_img.er_og_owned = false;
        }
        if (armed && res == 0u) {
            s_img.er_sync_rc = zvp_bridge_sync_movie_rec_preset(ZVP_MOVIE_SPEC_HD_30P);
        }
    } else if (armed && res == 0u) {
        s_img.er_sync_rc = zvp_bridge_sync_movie_rec_preset(ZVP_MOVIE_SPEC_HD_30P);
    }
    return true;
}

static void er_apply_res(zvp_runtime_t *rt, uint8_t res)
{
    if (!rt || res > 2u || rt->craw.shm_snap.rec_state != 0u) {
        return;
    }
    uint8_t prev_res = s_img.er_res;
    s_img.er_res = res;
    bool cur_on = (rt->craw.mode == ZVP_CRAW_LIRO_RAW_W0);
    if (cur_on) {
        if (er_apply_og_for_res(rt, res, true)) {
            er_sync_shm_geom(rt, res);
        } else {
            s_img.er_res = prev_res;
        }
    } else {
        zvp_movie_spec_t want_spec = (res == 2u) ? ZVP_MOVIE_SPEC_HD_24P : ZVP_MOVIE_SPEC_HD_30P;
        s_img.er_sync_rc = zvp_bridge_sync_movie_rec_preset(want_spec);
    }
    zvp_logf("[extrec] select res=%u (og_owned=%d og_mode=%u) sync_rc=%d",
             (unsigned)res, (int)s_img.er_og_owned,
             (unsigned)rt->opengate.mode, (int)s_img.er_sync_rc);
    zvp_ui_refresh(&rt->ui);
}

static void er_toggle_armed(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    bool cur_on = (rt->craw.mode == ZVP_CRAW_LIRO_RAW_W0);
    if (!cur_on) {
        if (!er_apply_og_for_res(rt, s_img.er_res, true)) {
            zvp_logf("[extrec] toggle(%s) blocked: OpenGate FHD sync failed (res=%u)",
                     src ? src : "?", (unsigned)s_img.er_res);
            zvp_ui_refresh(&rt->ui);
            return;
        }
        int rc = zvp_craw_set_mode(&rt->craw, ZVP_CRAW_LIRO_RAW_W0);
        if (rc == 0) {
            er_sync_shm_geom(rt, s_img.er_res);
        } else {
            er_apply_og_for_res(rt, s_img.er_res, false);
        }
        zvp_logf("[extrec] toggle(%s) -> ARM res=%u rc=%d og=%u sync_rc=%d",
                 src ? src : "?", (unsigned)s_img.er_res, rc,
                 (unsigned)rt->opengate.mode, (int)s_img.er_sync_rc);
    } else {
        int rc = zvp_craw_set_mode(&rt->craw, ZVP_CRAW_LIRO_BYPASS);
        er_apply_og_for_res(rt, s_img.er_res, false);
        zvp_logf("[extrec] toggle(%s) -> BYPASS rc=%d og=%u",
                 src ? src : "?", rc, (unsigned)rt->opengate.mode);
    }
    zvp_ui_refresh(&rt->ui);
}

static void er_apply_uncomp(zvp_runtime_t *rt, uint8_t uncomp)
{
    if (!rt || uncomp > 1u || rt->craw.shm_snap.rec_state != 0u) {
        return;
    }
    s_img.er_uncomp = uncomp;
    if (rt->craw.mode == ZVP_CRAW_LIRO_RAW_W0) {
        er_sync_shm_geom(rt, s_img.er_res);
    }
    zvp_logf("[extrec] select fmt uncomp=%u (res=%u slots=%u)",
             (unsigned)s_img.er_uncomp, (unsigned)s_img.er_res,
             (unsigned)rt->craw.total_slots);
    zvp_ui_refresh(&rt->ui);
}
#endif

/* ============================================================================
 * 子页切换路由 & 互斥冲突计算
 * ========================================================================== */

static lv_obj_t *imaging_sub_container(zvp_img_sub_t sub)
{
    switch (sub) {
#if ZVP_FEAT_HIRES
    case ZVP_IMG_SUB_OPENGATE: return s_img.sub_opengate;
    case ZVP_IMG_SUB_HIRES:    return s_img.sub_hires;
    case ZVP_IMG_SUB_HIGHFPS:  return s_img.sub_highfps;
#endif
#if ZVP_FEAT_CRAW
    case ZVP_IMG_SUB_EXTREC:   return s_img.sub_extrec;
#endif
#if ZVP_FEAT_SAFETY_SHUTTER
    case ZVP_IMG_SUB_SAFETY:   return s_img.sub_safety;
#endif
#if ZVP_ENABLE_RAW14_PATCH
    case ZVP_IMG_SUB_RAW:      return s_img.sub_raw;
#endif
    default:                   return s_img.main_list;
    }
}

static lv_obj_t *imaging_initial_focus(void)
{
#if ZVP_FEAT_HIRES
    if (s_img.submode == ZVP_IMG_SUB_OPENGATE) {
        return s_img.og_rows[0].row ? s_img.og_rows[0].row : s_img.btn_og_back;
    }
    if (s_img.submode == ZVP_IMG_SUB_HIRES) {
        return s_img.hr_rows[0].row ? s_img.hr_rows[0].row : s_img.btn_hr_back;
    }
    if (s_img.submode == ZVP_IMG_SUB_HIGHFPS) {
        return s_img.hf_rows[0].row ? s_img.hf_rows[0].row : s_img.btn_hf_back;
    }
#endif
#if ZVP_FEAT_CRAW
    if (s_img.submode == ZVP_IMG_SUB_EXTREC) {
        return s_img.er_rows[0].row ? s_img.er_rows[0].row : s_img.btn_er_back;
    }
#endif
#if ZVP_FEAT_SAFETY_SHUTTER
    if (s_img.submode == ZVP_IMG_SUB_SAFETY) {
        return zvp_ui_safety_subpage_initial_focus();
    }
#endif
#if ZVP_FEAT_BEAUTY_PROBE
    if (s_img.submode == ZVP_IMG_SUB_BEAUTY) {
        return zvp_ui_beauty_subpage_initial_focus();
    }
#endif
#if ZVP_ENABLE_RAW14_PATCH
    if (s_img.submode == ZVP_IMG_SUB_RAW) {
        return s_img.raw_rows[0].row ? s_img.raw_rows[0].row : s_img.btn_raw_back;
    }
#endif
    if (s_img.last_main_focus) {
        return s_img.last_main_focus;
    }
    return (s_img.main_count > 0) ? s_img.main_rows[0].row : NULL;
}

static void imaging_enter_subpage(zvp_ui_t *ui, zvp_img_sub_t sub)
{
    if (!ui) return;
    s_img.submode = sub;
    if (s_img.main_list) {
        if (sub == ZVP_IMG_SUB_MAIN) lv_obj_clear_flag(s_img.main_list, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_img.main_list, LV_OBJ_FLAG_HIDDEN);
    }
#if ZVP_FEAT_HIRES
    lv_obj_t *subs[] = {
        s_img.sub_opengate, s_img.sub_hires, s_img.sub_highfps,
    };
    zvp_img_sub_t ids[] = {
        ZVP_IMG_SUB_OPENGATE, ZVP_IMG_SUB_HIRES, ZVP_IMG_SUB_HIGHFPS,
    };
    for (int i = 0; i < 3; ++i) {
        if (!subs[i]) continue;
        if (sub == ids[i]) lv_obj_clear_flag(subs[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(subs[i], LV_OBJ_FLAG_HIDDEN);
    }
#endif
#if ZVP_FEAT_CRAW
    if (s_img.sub_extrec) {
        if (sub == ZVP_IMG_SUB_EXTREC) lv_obj_clear_flag(s_img.sub_extrec, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_img.sub_extrec, LV_OBJ_FLAG_HIDDEN);
    }
#endif
#if ZVP_FEAT_SAFETY_SHUTTER
    if (s_img.sub_safety) {
        if (sub == ZVP_IMG_SUB_SAFETY) lv_obj_clear_flag(s_img.sub_safety, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_img.sub_safety, LV_OBJ_FLAG_HIDDEN);
    }
#endif
#if ZVP_FEAT_BEAUTY_PROBE
    if (s_img.sub_beauty) {
        if (sub == ZVP_IMG_SUB_BEAUTY) lv_obj_clear_flag(s_img.sub_beauty, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_img.sub_beauty, LV_OBJ_FLAG_HIDDEN);
    }
#endif
#if ZVP_ENABLE_RAW14_PATCH
    if (s_img.sub_raw) {
        if (sub == ZVP_IMG_SUB_RAW) lv_obj_clear_flag(s_img.sub_raw, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_img.sub_raw, LV_OBJ_FLAG_HIDDEN);
    }
#endif

    zvp_ui_shell_set_submode(ui, sub != ZVP_IMG_SUB_MAIN);
    if (sub == ZVP_IMG_SUB_MAIN) {
        lv_obj_t *ret = s_img.last_main_focus ? s_img.last_main_focus
                                              : ((s_img.main_count > 0) ? s_img.main_rows[0].row : NULL);
        if (ret) zvp_ui_set_focus_obj(ui, ret);
    } else {
        lv_obj_t *init = imaging_initial_focus();
        if (init) zvp_ui_set_focus_obj(ui, init);
    }
    zvp_ui_refresh(ui);
}

static void imaging_exit_to_main(zvp_ui_t *ui)
{
    imaging_enter_subpage(ui, ZVP_IMG_SUB_MAIN);
}

static void on_img_sub_back(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt) imaging_exit_to_main(&rt->ui);
}

/* ============================================================================
 * Main Tab 行点击调度
 * ========================================================================== */

#if ZVP_ENABLE_AWB_PATCH
static void awb_toggle_opt(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    bool want = !rt->awb_opt_enabled;
    bool ok = want ? zvp_awb_patch_apply() : zvp_awb_patch_restore();
    if (ok) {
        rt->awb_opt_enabled = want;
    } else if (!want) {
        rt->awb_opt_enabled = false;
    }
    zvp_runtime_save_prefs();
    zvp_logf("[awb] %s want=%d ok=%d applied=%d",
             src ? src : "ui", want ? 1 : 0, ok ? 1 : 0,
             zvp_awb_patch_is_applied() ? 1 : 0);
    zvp_ui_refresh(&rt->ui);
}
#endif

static void on_main_row_press(void *ud)
{
    int idx = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || idx < 0 || idx >= s_img.main_count) return;
    if (s_img.main_rows[idx].locked) return;

    s_img.last_main_focus = s_img.main_rows[idx].row;
    zvp_ui_set_focus_obj(&rt->ui, s_img.main_rows[idx].row);

    switch (s_img.main_kinds[idx]) {
#if ZVP_FEAT_HIRES
    case ZVP_IMG_KIND_OPENGATE:
        sync_pickers_from_rt(rt);
        imaging_enter_subpage(&rt->ui, ZVP_IMG_SUB_OPENGATE);
        break;
    case ZVP_IMG_KIND_OVERSAMPLE:
        sync_pickers_from_rt(rt);
        imaging_enter_subpage(&rt->ui, ZVP_IMG_SUB_HIRES);
        break;
    case ZVP_IMG_KIND_HIGHFPS:
        imaging_enter_subpage(&rt->ui, ZVP_IMG_SUB_HIGHFPS);
        break;
#endif
#if ZVP_FEAT_CRAW
    case ZVP_IMG_KIND_EXTREC:
        imaging_enter_subpage(&rt->ui, ZVP_IMG_SUB_EXTREC);
        break;
#endif
#if ZVP_FEAT_SAFETY_SHUTTER
    case ZVP_IMG_KIND_SAFETY:
        imaging_enter_subpage(&rt->ui, ZVP_IMG_SUB_SAFETY);
        break;
#endif
#if ZVP_FEAT_BEAUTY_PROBE
    case ZVP_IMG_KIND_BEAUTY:
        imaging_enter_subpage(&rt->ui, ZVP_IMG_SUB_BEAUTY);
        break;
#endif
#if ZVP_ENABLE_RAW14_PATCH
    case ZVP_IMG_KIND_RAW14:
        imaging_enter_subpage(&rt->ui, ZVP_IMG_SUB_RAW);
        break;
#endif
#if ZVP_FEAT_VIDEO_META
    case ZVP_IMG_KIND_VMETA:
        (void)zvp_video_meta_toggle(&rt->video_meta);
        zvp_ui_refresh(&rt->ui);
        break;
#endif
#if ZVP_FEAT_FILTER_LOG
    case ZVP_IMG_KIND_FLOG:
        (void)zvp_filter_log_toggle(&rt->flog);
        zvp_ui_refresh(&rt->ui);
        break;
#endif
#if ZVP_ENABLE_AWB_PATCH
    case ZVP_IMG_KIND_AWB:
        awb_toggle_opt(rt, "img_main");
        break;
#endif
#if ZVP_FEAT_REC_LOCK
    case ZVP_IMG_KIND_RECLOCK:
        (void)zvp_rec_lock_cycle_mode(&rt->rec_lock, zvp_monotonic_ms());
        zvp_ui_refresh(&rt->ui);
        zvp_ui_sync_overlay(&rt->ui);
        break;
#endif
    default:
        break;
    }
}

/* ============================================================================
 * Submenu Callbacks
 * ========================================================================== */

#if ZVP_FEAT_HIRES
static void og_apply_current(zvp_runtime_t *rt, const char *src)
{
    if (s_img.og_depth == 0u && s_img.og_fmt == 1u) {
        s_img.og_fmt = 0u;
    }
    if (s_img.og_depth == 1u && s_img.og_fmt == 1u && s_img.og_rate == 0u) {
        s_img.og_rate = 1u;
    }
    uint8_t res_kind = (s_img.og_fps >= 3u) ? 3u : 2u;
    zvp_hires_mode_t m = hires_resolve_mode(res_kind, s_img.og_depth, s_img.og_fmt, s_img.og_rate);
    if (m > ZVP_HIRES_MODE_OFF && m < ZVP_HIRES_MODE_COUNT) {
        trigger_binning_combo_apply(rt, s_img.og_fps, m, src);
    }
}

static void on_og_sub_press(void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_img.og_rows[r].row);
    if (r == 0) {
        zvp_opengate_mode_t eff_og = rt->hires_photo_suspended ? rt->og_suspended_mode : rt->opengate.mode;
        bool er_on = false;
#if ZVP_FEAT_CRAW
        er_on = (rt->craw.mode == ZVP_CRAW_LIRO_RAW_W0);
#endif
        bool og_on = !er_on && (eff_og != ZVP_OPENGATE_MODE_OFF);
        if (og_on) {
            trigger_hires_disable_all(rt, "og_sub_off", false);
        } else {
            og_apply_current(rt, "og_sub_on");
        }
    }
}

static void on_og_sub_cycle(int delta, void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_img.og_rows[r].row);
    s_img.status_override[0] = '\0';

    if (r == 1) {
        s_img.og_fps = (uint8_t)((s_img.og_fps + 5 + (delta > 0 ? 1 : -1)) % 5);
    } else if (r == 2) {
        s_img.og_depth = (uint8_t)((s_img.og_depth + 2 + (delta > 0 ? 1 : -1)) % 2);
        if (s_img.og_depth == 0u && s_img.og_fmt == 1u) {
            s_img.og_fmt = 0u;
            snprintf(s_img.status_override, sizeof(s_img.status_override), "%s",
                     ZVP_TR("10bit 已自动切至 4:2:2 (硬件要求)",
                            "10bit auto-switched to 4:2:2", "10bit tu chon 4:2:2",
                            "10bitのため4:2:2へ自動切替",
                            "สลับเป็น 4:2:2 อัตโนมัติ (10bit)", "10bit otomatis ke 4:2:2", "10bit 已自動切至 4:2:2 (硬體要求)"));
        }
    } else if (r == 3) {
        s_img.og_fmt = (uint8_t)((s_img.og_fmt + 2 + (delta > 0 ? 1 : -1)) % 2);
        if (s_img.og_fmt == 1u && s_img.og_depth == 0u) {
            s_img.og_depth = 1u;
            if (s_img.og_rate == 0u) s_img.og_rate = 1u;
            snprintf(s_img.status_override, sizeof(s_img.status_override), "%s",
                     ZVP_TR("4:2:0 已自动切至 8bit (支持机内回放)",
                            "4:2:0 auto-switched to 8bit", "4:2:0 tu chon 8bit",
                            "4:2:0のため8bitへ自動切替",
                            "สลับเป็น 8bit อัตโนมัติ", "4:2:0 otomatis ke 8bit", "4:2:0 已自動切至 8bit"));
        }
    } else if (r == 4) {
        int step = (delta > 0) ? 1 : -1;
        if (s_img.og_depth == 1u && s_img.og_fmt == 1u) {
            /* 8-bit 4:2:0 only supports 100M (1), 150M (2), 200M (3) */
            int cur = (s_img.og_rate >= 1u && s_img.og_rate <= 3u) ? (int)(s_img.og_rate - 1u) : 0;
            cur = (cur + 3 + step) % 3;
            s_img.og_rate = (uint8_t)(cur + 1);
        } else {
            s_img.og_rate = (uint8_t)((s_img.og_rate + 4 + step) % 4);
        }
    }

    zvp_opengate_mode_t eff_og = rt->hires_photo_suspended ? rt->og_suspended_mode : rt->opengate.mode;
    bool er_on = false;
#if ZVP_FEAT_CRAW
    er_on = (rt->craw.mode == ZVP_CRAW_LIRO_RAW_W0);
#endif
    if (!er_on && eff_og != ZVP_OPENGATE_MODE_OFF) {
        og_apply_current(rt, "og_sub_cycle");
    } else {
        zvp_ui_refresh(&rt->ui);
    }
}

static void os_apply_current(zvp_runtime_t *rt, const char *src)
{
    if (s_img.os_res == 1u) {
        s_img.os_depth = 1u;
        s_img.os_fmt = 1u;
        if (s_img.os_rate < 2u || s_img.os_rate > 3u) s_img.os_rate = 2u;
    } else {
        s_img.os_res = 0u;
        s_img.os_fmt = 0u;
        if (s_img.os_rate < 1u || s_img.os_rate > 3u) s_img.os_rate = 2u;
    }
    zvp_hires_mode_t m = hires_resolve_mode(s_img.os_res, s_img.os_depth, s_img.os_fmt, s_img.os_rate);
    if (m < ZVP_HIRES_MODE_COUNT) {
        trigger_hires_select_mode(rt, m, src);
    }
}

static void on_hr_sub_cycle(int delta, void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_img.hr_rows[r].row);
    s_img.status_override[0] = '\0';

    zvp_hires_mode_t eff_hr = rt->hires_photo_suspended ? rt->hires_suspended_mode : rt->hires.mode;
    zvp_opengate_mode_t eff_og = rt->hires_photo_suspended ? rt->og_suspended_mode : rt->opengate.mode;
    uint8_t cr = 0u, cd = 0u, cf = 0u, crt = 2u;
    bool hires_on = hires_unpack_mode(eff_hr, &cr, &cd, &cf, &crt);
    bool os_on = hires_on && (eff_og == ZVP_OPENGATE_MODE_OFF) && (cr == 0u || cr == 1u);

    int step = (delta > 0) ? 1 : -1;
    if (r == 0) {
        /* Target: 0=Stock, 1=4K, 2=FHD */
        int cur_t = os_on ? ((cr == 1u) ? 1 : 2) : 0;
        int nxt_t = (cur_t + 3 + step) % 3;
        if (nxt_t == 0) {
            trigger_hires_disable_all(rt, "os_target_stock", false);
        } else {
            s_img.os_res = (nxt_t == 1) ? 1u : 0u;
            os_apply_current(rt, "os_target");
        }
        return;
    }
    if (r == 1) {
        s_img.os_fps = (uint8_t)((s_img.os_fps + 3 + step) % 3);
        zvp_ui_refresh(&rt->ui);
        return;
    }

    if (!os_on) return;

    if (r == 2 && hires_depth_supported(s_img.os_res, 0u)) {
        s_img.os_depth = (uint8_t)((s_img.os_depth + 2 + step) % 2);
        os_apply_current(rt, "os_depth");
    } else if (r == 4) {
        if (s_img.os_res == 1u) {
            s_img.os_rate = (s_img.os_rate == 2u) ? 3u : 2u;
        } else {
            int cur = (s_img.os_rate >= 1u && s_img.os_rate <= 3u) ? (int)(s_img.os_rate - 1u) : 1;
            cur = (cur + 3 + step) % 3;
            s_img.os_rate = (uint8_t)(cur + 1);
        }
        os_apply_current(rt, "os_rate");
    }
}

static void on_hf_sub_cycle(int delta, void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_img.hf_rows[r].row);
    s_img.status_override[0] = '\0';
    int step = (delta > 0) ? 1 : -1;

    if (r == 0) {
        uint8_t cur = (rt->hires.hd60_rate <= 3u) ? rt->hires.hd60_rate : (rt->hires.hd60_100m ? 1u : 0u);
        uint8_t nxt = (uint8_t)((cur + 4 + step) % 4);
        trigger_hd60_tier_set(rt, nxt, "hf_sub_60");
    } else if (r == 1) {
        uint8_t cur = (rt->hires.hd120_rate <= 2u) ? rt->hires.hd120_rate : 0u;
        uint8_t nxt = (uint8_t)((cur + 3 + step) % 3);
        trigger_hd120_tier_set(rt, nxt, "hf_sub_120");
    }
}

static void on_hf_sub_reset(void *ud)
{
    (void)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_img.hf_rows[2].row);
    s_img.status_override[0] = '\0';
    if (rt->hires.hd60_rate != 0u || rt->hires.hd60_100m) {
        (void)zvp_hires_set_hd60_tier(&rt->hires, 0u);
    }
    if (rt->hires.hd120_rate != 0u) {
        (void)zvp_hires_set_hd120_tier(&rt->hires, 0u);
    }
    if (rt->hires.mode == ZVP_HIRES_MODE_OFF && rt->opengate.mode == ZVP_OPENGATE_MODE_OFF) {
        rt->hires_trial_armed = false;
        rt->hires_trial_armed_ms = 0u;
    }
    zvp_runtime_save_prefs();
    zvp_ui_refresh(&rt->ui);
}

static void on_hr_sub_locked(void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || r < 0 || r >= 5) return;
    zvp_ui_set_focus_obj(&rt->ui, s_img.hr_rows[r].row);

    zvp_hires_mode_t eff_hr = rt->hires_photo_suspended ? rt->hires_suspended_mode : rt->hires.mode;
    uint8_t cr = 0u, cd = 0u, cf = 0u, crt = 2u;
    bool hires_on = hires_unpack_mode(eff_hr, &cr, &cd, &cf, &crt);
    bool os_on = hires_on && (cr == 0u || cr == 1u);

    if (r == 3) {
        zvp_ui_v2_show_simple_lock(
            &rt->ui,
            ZVP_TR("色度采样由硬件固定", "Hardware-Fixed Chroma", "Chroma cố định phần cứng", "クロマ形式はハード固定", "Chroma ถูกล็อกตามฮาร์ดแวร์", "Chroma Tetap di Hardware", "色度取樣為硬體固定"),
            ZVP_TR("超采样色度由输出目标分辨率自动决定，不可单独更改。", "Chroma format is fixed in camera hardware per target resolution.", "Lấy mẫu màu cố định theo độ phân giải đích.", "出力解像度に応じてハードウェアで固定されています。", "รูปแบบสีถูกกำหนดตายตัวตามความละเอียดปลายทาง", "Chroma ditentukan otomatis oleh resolusi target.", "色度取樣依目標解析度自動決定。"),
            ZVP_TR("1. 目标=4K: 固定 8-bit 4:2:0（支持机内回放）。", "1. Target = 4K: fixed at 8-bit 4:2:0 (in-camera playback OK).", "1. Đích = 4K: cố định 8-bit 4:2:0 (xem lại trên máy OK).", "1. 目標=4K: 8-bit 4:2:0 固定（カメラ内再生可）。", "1. เป้าหมาย=4K: ล็อก 8-bit 4:2:0 (ดูย้อนหลังในกล้องได้)", "1. Target=4K: tetap 8-bit 4:2:0 (bisa diputar di kamera).", "1. 目標=4K: 固定 8-bit 4:2:0。"),
            ZVP_TR("2. 目标=FHD: 固定 4:2:2（可切 10-bit/8-bit，需电脑回放）。", "2. Target = FHD: fixed at 4:2:2 (10/8-bit, export to PC).", "2. Đích = FHD: cố định 4:2:2 (xem trên PC).", "2. 目標=FHD: 4:2:2 固定（10/8-bit切替可・PC再生）。", "2. เป้าหมาย=FHD: ล็อก 4:2:2 (10/8-bit ดูบน PC)", "2. Target=FHD: tetap 4:2:2 (putar di PC).", "2. 目標=FHD: 固定 4:2:2（需匯出電腦重播）。"),
            ZVP_TR("提示: 修改第一行“目标输出分辨率”即可切换。", "Note: Change Target Resolution on the first row to switch.", "Lưu ý: Đổi ở dòng đầu tiên để chuyển 4K / FHD.", "注意: 1行目の出力解像度から切り替えてください。", "หมายเหตุ: เปลี่ยนได้ที่แถวแรก (Target Resolution)", "Catatan: Ubah Target Resolusi di baris pertama.", "提示: 請修改第一行目標解析度切換。"));
    } else if (!os_on) {
        zvp_ui_v2_show_simple_lock(
            &rt->ui,
            ZVP_TR("超采样尚未开启", "Oversampling Is OFF (Stock)", "Oversampling đang tắt", "オーバーサンプリング無効", "Oversampling ปิดอยู่", "Oversampling Nonaktif", "超採樣尚未開啟"),
            ZVP_TR("当前输出为“原厂”，请先选择 4K 或 FHD 目标。", "Target Output is currently Stock; select 4K or FHD first.", "Hiện đang ở chế độ Gốc, hãy chọn 4K hoặc FHD trước.", "現在純正出力のため、まず 4K または FHD を選んでください。", "ขณะนี้ใช้ค่าเดิมอยู่ โปรดเลือก 4K หรือ FHD ก่อน", "Mode saat ini Bawaan; pilih Target 4K atau FHD dulu.", "目前為原廠輸出，請先選擇 4K 或 FHD。"),
            ZVP_TR("1. 将第一行“目标输出分辨率”切换为 4K 或 FHD。", "1. Cycle Row 1 (Oversampling Target) to 4K or FHD.", "1. Chỉnh dòng 1 sang 4K hoặc FHD.", "1. 1行目の出力解像度を 4K または FHD に切替。", "1. สลับแถวที่ 1 เป็น 4K หรือ FHD", "1. Ubah baris 1 ke 4K atau FHD.", "1. 將第一行切換為 4K 或 FHD。"),
            ZVP_TR("2. 若选 4K，请在索尼菜单文件格式选择 XAVC S 4K。", "2. For 4K oversampling, set Sony menu File Format to XAVC S 4K.", "2. Nếu chọn 4K, đặt Menu máy ảnh sang XAVC S 4K.", "2. 4K選択時は本体メニューも XAVC S 4K にしてください。", "2. หากเลือก 4K ให้ตั้งเมนูกล้องเป็น XAVC S 4K", "2. Untuk 4K, atur menu kamera ke XAVC S 4K.", "2. 選 4K 時相機選單請設 XAVC S 4K。"),
            ZVP_TR("提示: 开启 4K / FHD 后下方位深与码率将自动解锁。", "Note: Bit depth & bitrate unlock once 4K or FHD is active.", "Lưu ý: Độ sâu bit & bitrate sẽ mở khóa sau khi bật.", "注意: 有効化後にビット深度とビットレートが解除されます。", "หมายเหตุ: ตัวเลือกบิตและบิตเรตจะปลดล็อกเมื่อเปิด 4K / FHD", "Catatan: Bit & bitrate terbuka setelah 4K/FHD aktif.", "提示: 開啟後下方選項將自動解鎖。"));
    } else {
        zvp_ui_v2_show_simple_lock(
            &rt->ui,
            ZVP_TR("4K 超采样固定 8-bit", "4K Oversampling Is 8-bit Only", "4K chỉ hỗ trợ 8-bit", "4K超解像は 8-bit 固定", "4K รองรับเฉพาะ 8-bit", "4K Tetap 8-bit", "4K 超採樣固定 8-bit"),
            ZVP_TR("硬件限制：4K 输出下无法开启 10-bit 色彩位深。", "Hardware limit: ZV-E10 4K pipeline supports 8-bit 4:2:0 only.", "Giới hạn phần cứng: 4K chỉ xuất 8-bit 4:2:0.", "ハード制限: 4K出力時は 8-bit 4:2:0 のみ対応です。", "ข้อจำกัดฮาร์ดแวร์: 4K รองรับเฉพาะ 8-bit 4:2:0", "Batas hardware: 4K hanya mendukung 8-bit 4:2:0.", "硬體限制：4K 僅支援 8-bit。"),
            ZVP_TR("1. 若需 10-bit 4:2:2，请把目标分辨率切至 FHD。", "1. Switch Oversampling Target to FHD for 10-bit 4:2:2.", "1. Đổi đích sang FHD để quay 10-bit 4:2:2.", "1. 10-bit 4:2:2 が必要な場合は FHD を選んでください。", "1. เลือกเป้าหมายเป็น FHD หากต้องการ 10-bit 4:2:2", "1. Pilih Target FHD untuk 10-bit 4:2:2.", "1. 如需 10-bit 4:2:2 請切至 FHD。"),
            ZVP_TR("2. 4K 超采样下可在最下方切换 150M / 200M 码率。", "2. You can still cycle 150M / 200M bitrate for 4K below.", "2. Vẫn có thể chọn 150M / 200M cho 4K ở dưới.", "2. 4Kでも下のビットレート (150M/200M) は変更可能です。", "2. ยังปรับบิตเรต 150M / 200M ที่แถวล่างได้", "2. Anda tetap bisa ubah bitrate 150M / 200M di bawah.", "2. 4K 下仍可切換 150M / 200M 位元率。"),
            ZVP_TR("提示: 24/25p 使用 6K 超采，30p 使用 4.9K 超采。", "Note: Uses 6K oversampling at 24/25p, 4.9K at 30p.", "Lưu ý: 24/25p dùng 6K, 30p dùng 4.9K.", "注意: 24/25pは6K、30pは4.9K超サンプリング動作。", "หมายเหตุ: 24/25p ใช้ 6K, 30p ใช้ 4.9K", "Catatan: 24/25p pakai 6K, 30p pakai 4.9K.", "提示: 24/25p 用 6K，30p 用 4.9K。"));
    }
}

static void on_hf_sub_locked(void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || r < 0 || r >= 4) return;
    zvp_ui_set_focus_obj(&rt->ui, s_img.hf_rows[r].row);
    zvp_ui_v2_show_simple_lock(
        &rt->ui,
        ZVP_TR("已处于原厂码率", "Already at Stock Bitrate", "Đang ở mức gốc", "現在純正ビットレートです", "อยู่ที่บิตเรตเดิมแล้ว", "Sudah di Bawaan", "已處於原廠位元率"),
        ZVP_TR("50/60p 与 100/120p 均已为原厂默认码率，无需重置。", "Both 50/60p and 100/120p are already at Stock bitrate.", "Cả 50/60p và 100/120p đều đang ở mặc định.", "50/60p と 100/120p はどちらも純正値です。", "ทั้ง 50/60p และ 100/120p ใช้ค่าเดิมอยู่แล้ว", "Keduanya sudah di bitrate bawaan.", "目前皆為原廠位元率，無需重設。"),
        ZVP_TR("1. 按上方 50p/60p 或 100p/120p 选择 100M-200M。", "1. Select 100M-200M on 50/60p or 100/120p rows above.", "1. Chọn 100M-200M ở các dòng trên.", "1. 上の行で 100M-200M を選択して高ビットレート化。", "1. เลือก 100M-200M จากแถวด้านบน", "1. Pilih 100M-200M di baris atas.", "1. 於上方切換至 100M-200M。"),
        ZVP_TR("2. 相机菜单需同步设为 XAVC S HD 对应高帧率。", "2. Set Sony camera menu File Format to XAVC S HD 50-120p.", "2. Đặt Menu máy ảnh thành XAVC S HD 50-120p.", "2. 本体メニューも XAVC S HD 50-120p に合わせてください。", "2. ตั้งเมนูกล้องเป็น XAVC S HD 50-120p ด้วย", "2. Atur menu kamera ke XAVC S HD 50-120p.", "2. 相機選單設為 XAVC S HD 高幀率。"),
        ZVP_TR("提示: 提升码率时 High@L5.1 / 8 slices 自动生效。", "Note: High@L5.1 & 8 slices apply automatically when boosted.", "Lưu ý: Tự động bật High@L5.1 & 8 slices.", "注意: 拡張時は High@L5.1 / 8スライスが自動適用されます。", "หมายเหตุ: เปิดใช้งาน High@L5.1 / 8 slices อัตโนมัติ", "Catatan: High@L5.1 & 8 slices aktif otomatis.", "提示: 提升時自動套用 High@L5.1。"));
}

#endif

#if ZVP_FEAT_CRAW
static void on_er_sub_locked(void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || r < 0 || r >= 4) return;
    zvp_ui_set_focus_obj(&rt->ui, s_img.er_rows[r].row);
    if (r == 3) {
        zvp_ui_v2_show_simple_lock(
            &rt->ui,
            ZVP_TR("存储目标: 仅限 USB PC", "Storage Fixed: USB PC Only", "Chỉ hỗ trợ qua USB PC", "保存先固定: USB PC専用", "บันทึกได้เฉพาะ USB PC", "Penyimpanan: Khusus USB PC", "僅限 USB PC 儲存"),
            ZVP_TR("机内 SD 卡带宽不足，直录 SSD 功能尚在开发中。", "Internal SD bus cannot sustain uncompressed/cRAW; direct SSD pending.", "Thẻ SD không đủ băng thông; tính năng ghi SSD đang phát triển.", "SDカードの帯域不足のため、現在はUSB PC転送専用です。", "แบนด์วิดท์ SD ไม่พอ ขณะนี้ส่งออกทาง USB PC เท่านั้น", "Bandwidth SD tidak cukup; hanya via USB PC Remote.", "SD 卡頻寬不足，暫限 USB PC。"),
            ZVP_TR("1. 请使用 USB 数据线连接电脑端抓流程序。", "1. Connect camera to PC via USB and run capture client.", "1. Kết nối máy ảnh với PC qua USB để thu RAW.", "1. USBでPCに接続して専用ツールで収録してください。", "1. ต่อสาย USB เข้ากับ PC แล้วใช้โปรแกรมรับภาพ", "1. Sambung ke PC via USB untuk merekam.", "1. 請透過 USB 連接電腦端程式。"),
            ZVP_TR("2. 外录启用期间将禁用 SD 卡录制。", "2. SD card recording is disabled while USB ExtRec is armed.", "2. Khi bật ghi USB sẽ tạm tắt ghi vào thẻ SD.", "2. 有効中はSDカードへの録画は無効になります。", "2. ขณะเปิดใช้งานจะไม่สามารถบันทึกลง SD ได้", "2. Perekaman kartu SD dinonaktifkan saat USB ExtRec aktif.", "2. 外錄啟用期間禁用 SD 卡寫入。"),
            ZVP_TR("提示: 需把相机切换至 PC 遥控模式并处于录像档。", "Note: Requires Movie mode + USB PC Remote.", "Lưu ý: Cần chuyển chế độ quay phim & USB PC Remote.", "注意: 動画モード + PCリモート接続が必要です。", "หมายเหตุ: ต้องอยู่ในโหมดวิดีโอและเชื่อมต่อ USB PC", "Catatan: Perlu mode Video + USB PC Remote.", "提示: 需處於錄影檔並啟用電腦遙控。"));
    } else {
        zvp_ui_v2_show_simple_lock(
            &rt->ui,
            ZVP_TR("外录进行中，参数已锁定", "Locked While Recording", "Đang quay, đã khóa", "収録中のためロック中", "ล็อกขณะกำลังบันทึก", "Terkunci Saat Merekam", "錄製中已鎖定"),
            ZVP_TR("USB RAW 正在传输帧数据，停止录影后可改规格。", "Stop USB recording before changing output resolution or bit format.", "Hãy dừng ghi trước khi đổi độ phân giải hoặc định dạng.", "収録を停止してから解像度や形式を変更してください。", "หยุดการบันทึกก่อนเปลี่ยนความละเอียดหรือรูปแบบไฟล์", "Hentikan rekaman sebelum mengubah format.", "請先停止錄影再修改輸出規格。"),
            ZVP_TR("1. 先停止当前电脑端/相机端录制。", "1. Stop the active USB recording capture.", "1. Dừng quay trên máy tính / máy ảnh.", "1. 現在の収録を停止してください。", "1. หยุดการบันทึกที่กำลังทำงานอยู่", "1. Hentikan rekaman USB yang aktif.", "1. 先停止目前錄製。"),
            ZVP_TR("2. 停止后即可切换 FHD / 3:2 与 cRAW。", "2. Once stopped, adjust format and re-start capture.", "2. Sau đó chỉnh định dạng và quay lại.", "2. 停止後に解像度・RAW形式を切り替えられます。", "2. เมื่อหยุดแล้วจึงเปลี่ยนความละเอียดได้", "2. Setelah berhenti, ubah lalu mulai lagi.", "2. 停止後即可切換。"),
            ZVP_TR("提示: 录制期间切换传感器输出尺寸会导致帧丢弃。", "Note: Changing sensor geometry mid-stream causes stream drop.", "Lưu ý: Đổi giữa chừng sẽ làm hỏng luồng RAW.", "注意: 収録中の変更はデータ破損の原因になります。", "หมายเหตุ: การเปลี่ยนขนาดภาพระหว่างบันทึกจะทำให้เฟรมเสีย", "Catatan: Perubahan saat rekam dapat memutus aliran data.", "提示: 錄影中切換會造成掉幀。"));
    }
}
#endif

#if ZVP_ENABLE_RAW14_PATCH
static void on_raw_unlock_enable(void *ud)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    (void)ud;
    if (!rt) return;
    raw14_set_enabled(rt, true, "lock_pop");
    zvp_ui_v2_hide_lock_popup(&rt->ui);
    zvp_ui_refresh(&rt->ui);
}

static void on_raw_sub_locked(void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || r < 1 || r > 6) return;
    zvp_ui_set_focus_obj(&rt->ui, s_img.raw_rows[r].row);
    if (r >= 4) {
        zvp_ui_v2_show_simple_lock(
            &rt->ui,
            ZVP_TR("硬件固定 12-bit (电子快门)", "Silent Shutter Fixed at 12-bit", "Màn trập điện tử cố định 12-bit", "サイレント撮影は 12-bit 固定", "ชัตเตอร์เงียบล็อกที่ 12-bit", "Rana Senyap Tetap 12-bit", "靜音快門硬體固定 12-bit"),
            ZVP_TR("传感器电子快门读出管线在硬件层面仅支持 12-bit。", "Sony ZV-E10 electronic/silent shutter readout is hardware-locked to 12-bit.", "Cảm biến khi dùng màn trập im lặng chỉ xuất tối đa 12-bit.", "電子シャッター読出はハードウェア仕様上 12-bit 固定です。", "วงจรอ่านข้อมูลชัตเตอร์อิเล็กทรอนิกส์รองรับสูงสุด 12-bit เท่านั้น", "Pembacaan rana senyap terkunci 12-bit secara hardware.", "電子快門讀出管線硬體僅支援 12-bit。"),
            ZVP_TR("1. 请在索尼菜单切换为机械快门（关闭静音拍摄）。", "1. Switch to Mechanical Shutter (Silent Shooting: OFF) for 14-bit.", "1. Tắt Chụp im lặng để dùng màn trập cơ 14-bit.", "1. 14-bit撮影するにはサイレント撮影を「切」にしてください。", "1. ปิด Silent Shooting เพื่อใช้ชัตเตอร์กลไก 14-bit", "1. Matikan Silent Shooting untuk memakai 14-bit.", "1. 關閉靜音拍攝以使用機械快門 14-bit。"),
            ZVP_TR("2. 打开本页“启用 RAW 位深修改”即可设置机械连拍 14-bit。", "2. Enable the 14-bit patch above to force Mech Burst/Bracket to 14-bit.", "2. Bật tùy chọn 14-bit ở trên cho chụp cơ liên tiếp.", "2. 上の有効化スイッチで機械連写 14-bit が使えます。", "2. เปิดใช้งานแพตช์ด้านบนสำหรับโหมดถ่ายต่อเนื่อง 14-bit", "2. Aktifkan sakelar di atas untuk Burst/Bracket 14-bit.", "2. 開啟上方開關即可設為 14-bit。"),
            ZVP_TR("提示: 机械连拍/包围 14-bit 实测画质与宽容度更优。", "Note: Mechanical shutter 14-bit provides higher dynamic range.", "Lưu ý: Màn trập cơ 14-bit cho dải tương phản tốt hơn.", "注意: 機械シャッターの14-bitはダイナミックレンジで有利です。", "หมายเหตุ: 14-bit บนชัตเตอร์กลไกให้ไดนามิกเรนจ์สูงกว่า", "Catatan: 14-bit rana mekanik memberi dynamic range lebih luas.", "提示: 機械快門 14-bit 動態範圍較佳。"));
    } else {
        zvp_ui_v2_lock_desc_t d;
        memset(&d, 0, sizeof(d));
        d.title = ZVP_TR("RAW 位深修改尚未启用", "14-bit RAW Patch Is OFF", "Chế độ 14-bit RAW đang tắt", "14-bit RAW パッチ無効", "แพตช์ RAW 14-bit ปิดอยู่", "Patch RAW 14-bit Nonaktif", "RAW 位深修改尚未啟用");
        d.why = ZVP_TR("请先打开第一行开关，才能调整机械单拍/连拍/包围位深。", "Enable the master switch above before customizing Mech Single/Burst/Bracket.", "Hãy bật công tắc ở dòng đầu trước khi chỉnh từng chế độ.", "上のスイッチを有効にしてから各モードのビット深度を変更してください。", "เปิดสวิตช์หลักด้านบนก่อนปรับค่าแต่ละโหมด", "Aktifkan sakelar utama di atas sebelum mengatur bit RAW.", "請先開啟第一行總開關。");
        d.guide_hdr = ZVP_TR("启用方式：", "To enable:", "Cách bật:", "有効化手順:", "วิธีเปิดใช้งาน:", "Cara mengaktifkan:", "啟用方式：");
        d.guide1 = ZVP_TR("1. 打开上方“启用 RAW 位深修改”（或点下方按钮）。", "1. Toggle Enable 14-bit RAW Patch ON above (or tap below).", "1. Bật dòng đầu tiên (hoặc bấm nút dưới).", "1. 上のスイッチをオンにする（下のボタン可）。", "1. เปิดสวิตช์ด้านบน (หรือกดปุ่มด้านล่าง)", "1. Nyalakan sakelar di atas (atau ketuk).", "1. 開啟上方總開關。");
        d.guide2 = ZVP_TR("2. 重启相机会自动恢复原厂默认位深设置。", "2. Reboot restores stock Sony RAW bit depth automatically.", "2. Khởi động lại máy sẽ tự về mặc định Sony.", "2. 再起動で自動的に純正設定へ戻ります。", "2. การรีสตาร์ทจะคืนค่าเป็นของเดิมอัตโนมัติ", "2. Restart mengembalikan pengaturan bawaan otomatis.", "2. 重啟將自動恢復原廠設定。");
        d.note_red = ZVP_TR("提示: 14-bit 机械连拍速度会略慢于 12-bit 原厂设置。", "Note: 14-bit Mech Burst shoots slightly slower than stock 12-bit.", "Lưu ý: Chụp liên tiếp 14-bit chậm hơn chút so với 12-bit.", "注意: 14-bit連写は12-bitより僅かに遅くなります。", "หมายเหตุ: การถ่ายต่อเนื่อง 14-bit จะช้ากว่า 12-bit เล็กน้อย", "Catatan: Burst 14-bit sedikit lebih lambat dari 12-bit.", "提示: 14-bit 連拍速度會略慢。");
        d.action_lbl = ZVP_TR("立即启用 14-bit RAW", "Enable 14-bit RAW Patch", "Bật 14-bit RAW ngay", "14-bit RAW を有効化", "เปิดใช้งาน 14-bit RAW", "Aktifkan 14-bit RAW", "立即啟用 14-bit RAW");
        d.on_action = on_raw_unlock_enable;
        zvp_ui_v2_show_lock_popup(&rt->ui, &d);
    }
}
#endif

#if ZVP_FEAT_CRAW
static void on_er_sub_press(void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_img.er_rows[r].row);
    if (r == 0) {
        er_toggle_armed(rt, "sub_sw");
    }
}

static void on_er_sub_cycle(int delta, void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_img.er_rows[r].row);
    int step = (delta > 0) ? 1 : -1;
    if (r == 1) {
        uint8_t nxt = (uint8_t)((s_img.er_res + 3 + step) % 3);
        er_apply_res(rt, nxt);
    } else if (r == 2) {
        uint8_t nxt = (uint8_t)((s_img.er_uncomp + 2 + step) % 2);
        er_apply_uncomp(rt, nxt);
    }
}
#endif

#if ZVP_ENABLE_RAW14_PATCH
static void on_raw_sub_press(void *ud)
{
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    zvp_ui_set_focus_obj(&rt->ui, s_img.raw_rows[r].row);
    if (r == 0) {
        bool raw_on = (rt->raw14.enabled != 0u) && zvp_raw14_patch_is_applied();
        raw14_set_enabled(rt, !raw_on, "sub_sw");
    }
}

static void on_raw_sub_cycle(int delta, void *ud)
{
    (void)delta;
    int r = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || r < 1 || r > 3) return;
    zvp_ui_set_focus_obj(&rt->ui, s_img.raw_rows[r].row);
    uint8_t row = (uint8_t)(r - 1);
    uint8_t cur_bit = raw14_bit_ro(&rt->raw14, row);
    raw14_apply(rt, row, cur_bit ? 0u : 1u, "sub_cycle");
}
#endif

/* ============================================================================
 * Build
 * ========================================================================== */

#if ZVP_FEAT_HIRES || ZVP_FEAT_CRAW
static zvp_img_row_kind_t s_img_lock_target;

static void img_unlock_and_open(void *ud)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    (void)ud;
    if (!rt) return;

#if ZVP_FEAT_CRAW
    if (rt->craw.mode == ZVP_CRAW_LIRO_RAW_W0) {
        (void)zvp_craw_set_mode(&rt->craw, ZVP_CRAW_LIRO_BYPASS);
        er_apply_og_for_res(rt, s_img.er_res, false);
    }
#endif
#if ZVP_FEAT_HIRES
    trigger_hires_disable_all(rt, "lock_pop_unlock", true);
#endif
    switch (s_img_lock_target) {
#if ZVP_FEAT_HIRES
    case ZVP_IMG_KIND_OPENGATE:
        sync_pickers_from_rt(rt);
        imaging_enter_subpage(&rt->ui, ZVP_IMG_SUB_OPENGATE);
        break;
    case ZVP_IMG_KIND_OVERSAMPLE:
        sync_pickers_from_rt(rt);
        imaging_enter_subpage(&rt->ui, ZVP_IMG_SUB_HIRES);
        break;
    case ZVP_IMG_KIND_HIGHFPS:
        imaging_enter_subpage(&rt->ui, ZVP_IMG_SUB_HIGHFPS);
        break;
#endif
#if ZVP_FEAT_CRAW
    case ZVP_IMG_KIND_EXTREC:
        imaging_enter_subpage(&rt->ui, ZVP_IMG_SUB_EXTREC);
        break;
#endif
    default:
        break;
    }
}

static void on_main_row_locked(void *ud)
{
    int idx = (int)(intptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || idx < 0 || idx >= s_img.main_count) return;

    s_img.last_main_focus = s_img.main_rows[idx].row;
    s_img_lock_target = s_img.main_kinds[idx];

    bool craw_on = false;
#if ZVP_FEAT_CRAW
    craw_on = (rt->craw.mode == ZVP_CRAW_LIRO_RAW_W0);
#endif
    bool og_on = false, os_on = false, highfps_on = false;
#if ZVP_FEAT_HIRES
    zvp_hires_mode_t eff_hr = rt->hires_photo_suspended ? rt->hires_suspended_mode : rt->hires.mode;
    zvp_opengate_mode_t eff_og = rt->hires_photo_suspended ? rt->og_suspended_mode : rt->opengate.mode;
    uint8_t cr = 0u, cd = 0u, cf = 0u, crt = 2u;
    bool hires_on = hires_unpack_mode(eff_hr, &cr, &cd, &cf, &crt);
    bool bin_on = (eff_og == ZVP_OPENGATE_MODE_BINNING_24P ||
                   eff_og == ZVP_OPENGATE_MODE_BINNING_30P ||
                   eff_og == ZVP_OPENGATE_MODE_OG32_50P ||
                   eff_og == ZVP_OPENGATE_MODE_OG32_60P);
    og_on = !craw_on && bin_on;
    os_on = !craw_on && !bin_on && hires_on && (cr == 0u || cr == 1u);
    highfps_on = (rt->hires.hd60_rate != 0u) || rt->hires.hd60_100m || (rt->hires.hd120_rate != 0u);
#endif

    const char *why = ZVP_TR("当前已有互斥拍摄模式处于启用状态。",
                             "Another mutually exclusive video mode is active.",
                             "Đang bật chế độ quay xung đột.",
                             "別の排他動画モードが有効です。",
                             "มีโหมดวิดีโออื่นที่ขัดแย้งกันเปิดอยู่",
                             "Mode video lain yang saling eksklusif sedang aktif.",
                             "目前已有互斥拍攝模式處於啟用狀態。");
    if (highfps_on) {
        why = ZVP_TR("当前正使用 FHD 高帧率码率 (50-120p)，无法同时叠加该模式。",
                     "FHD High-FPS Bitrate (50-120p) is active right now.",
                     "Đang bật Bitrate FHD High-FPS (50-120p).",
                     "現在 FHD 高FPS (50-120p) が有効なため併用不可。",
                     "กำลังเปิด FHD High-FPS Bitrate (50-120p) อยู่",
                     "FHD High-FPS Bitrate (50-120p) sedang aktif.",
                     "目前正使用 FHD 高幀率位元率 (50-120p)。");
    } else if (og_on) {
        why = ZVP_TR("当前正使用 OpenGate 3:2 片门模式，无法同时叠加该模式。",
                     "OpenGate 3:2 is currently active right now.",
                     "OpenGate 3:2 đang hoạt động.",
                     "現在 OpenGate 3:2 が有効なため併用不可。",
                     "กำลังเปิดใช้งาน OpenGate 3:2 อยู่",
                     "OpenGate 3:2 sedang aktif.",
                     "目前正使用 OpenGate 3:2 片門模式。");
    } else if (os_on) {
        why = ZVP_TR("当前正使用 4K / FHD (6K/4.9K) 超采样，无法同时运行。",
                     "4K / FHD Oversampling (6K / 4.9K) is currently active.",
                     "Đang bật 4K / FHD Oversampling (6K / 4.9K).",
                     "現在 4K / FHD オーバーサンプリングが有効です。",
                     "กำลังเปิด 4K / FHD Oversampling (6K / 4.9K) อยู่",
                     "4K / FHD Oversampling (6K / 4.9K) sedang aktif.",
                     "目前正使用 4K / FHD 超採樣模式。");
    } else if (craw_on) {
        why = ZVP_TR("当前正使用 USB RAW (cRAW) 外录，无法同时运行。",
                     "USB ExtRec (cRAW) is currently armed right now.",
                     "USB ExtRec (cRAW) đang bật.",
                     "現在 USB RAW 外部収録が待機中です。",
                     "กำลังเปิด USB ExtRec (cRAW) อยู่",
                     "USB ExtRec (cRAW) sedang aktif.",
                     "目前正使用 USB RAW 外錄模式。");
    }

    zvp_ui_v2_lock_desc_t d;
    memset(&d, 0, sizeof(d));
    d.guide1 = ZVP_TR("1. 将当前启用模式恢复原厂 / 关闭（或点下方一键切换）。",
                      "1. Set active mode back to Stock / OFF (or tap below).",
                      "1. Tắt chế độ đang bật về gốc (hoặc bấm bên dưới).",
                      "1. 現在のモードを純正/切に戻す (下のボタン可)。",
                      "1. ปิดโหมดที่เปิดอยู่กลับเป็นค่าเดิม (หรือกดด้านล่าง)",
                      "1. Kembalikan mode aktif ke Bawaan / OFF (atau ketuk).",
                      "1. 將目前模式恢復原廠 / 關閉（或點下方按鈕）。");
    d.on_action = img_unlock_and_open;

    switch (s_img_lock_target) {
    case ZVP_IMG_KIND_OPENGATE:
        d.title = ZVP_TR("无法打开: OpenGate 3:2", "Cannot Open: OpenGate 3:2", "Khong mo duoc: OpenGate 3:2", "開けません: OpenGate 3:2", "เปิดไม่ได้: OpenGate 3:2", "Terkunci: OpenGate 3:2", "無法開啟: OpenGate 3:2");
        d.why = why;
        d.guide_hdr = ZVP_TR("解锁并启用 OpenGate 3:2：", "To unlock & use OpenGate 3:2:", "Cách mở khóa OpenGate 3:2:", "OpenGate 3:2 を使うには:", "วิธีปลดล็อก OpenGate 3:2:", "Cara buka OpenGate 3:2:", "解鎖並啟用 OpenGate 3:2：");
        d.guide2 = ZVP_TR("2. 相机菜单 -> 文件格式设为 XAVC S HD (24/25/30p)。", "2. Camera Menu -> File Format: XAVC S HD (24/25/30p).", "2. Menu máy ảnh -> File Format: XAVC S HD.", "2. 本体の記録方式を XAVC S HD (24/25/30p) に。", "2. เมนูกล้อง -> รูปแบบไฟล์: XAVC S HD (24/25/30p)", "2. Menu Kamera -> Format File: XAVC S HD.", "2. 相機選單 -> 檔案格式設為 XAVC S HD。");
        d.note_red = ZVP_TR("提示: OpenGate 无法与 4K 超采样或高帧率同时使用。", "Note: OpenGate cannot run with Oversampling or High-FPS.", "Lưu ý: OpenGate không chạy chung với Oversampling/High-FPS.", "注意: 超解像や高FPSと同時使用できません。", "หมายเหตุ: OpenGate ใช้ร่วมกับ Oversampling หรือ High-FPS ไม่ได้", "Catatan: OpenGate tidak bisa jalan dengan Oversampling / High-FPS.", "提示: OpenGate 無法與超採樣或高幀率同時使用。");
        d.action_lbl = ZVP_TR("恢复原厂并打开 OpenGate", "Set Stock & Open OpenGate", "Đặt gốc & mở OpenGate", "純正に戻して OpenGate", "คืนค่าเดิมและเปิด OpenGate", "Reset & Buka OpenGate", "恢復原廠並開啟 OpenGate");
        break;
    case ZVP_IMG_KIND_OVERSAMPLE:
        d.title = ZVP_TR("无法打开: 4K / FHD 超采样", "Cannot Open: 4K / FHD Oversampling", "Khong mo duoc: Oversampling", "開けません: 4K / FHD 超解像", "เปิดไม่ได้: Oversampling", "Terkunci: Oversampling", "無法開啟: 超採樣");
        d.why = why;
        d.guide_hdr = ZVP_TR("解锁并启用超采样：", "To unlock & use Oversampling:", "Cách mở khóa Oversampling:", "超解像を使うには:", "วิธีปลดล็อก Oversampling:", "Cara buka Oversampling:", "解鎖並啟用超採樣：");
        d.guide2 = ZVP_TR("2. 相机菜单设 XAVC S 4K 或 XAVC S HD (24/25/30p)。", "2. Camera Menu -> File Format: XAVC S 4K or HD (24-30p).", "2. Chọn XAVC S 4K hoặc HD (24-30p).", "2. 本体の記録方式を 4K または HD (24-30p) に。", "2. เมนูกล้องตั้ง XAVC S 4K หรือ HD (24-30p)", "2. Pilih XAVC S 4K atau HD (24-30p) di kamera.", "2. 相機選單設 XAVC S 4K 或 HD。");
        d.note_red = ZVP_TR("提示: 超采样仅适用 24/25p(6K) 与 30p(4.9K)，与高帧率互斥。", "Note: 24/25p=6K & 30p=4.9K only; locked if High-FPS active.", "Lưu ý: Chỉ hỗ trợ 24-30p, khóa khi bật High-FPS.", "注意: 24-30p専用のため高FPSやOpenGateと排他です。", "หมายเหตุ: ใช้เฉพาะ 24-30p ห้ามใช้ร่วมกับ High-FPS", "Catatan: Khusus 24-30p; terkunci saat High-FPS aktif.", "提示: 僅適用 24-30p，與高幀率互斥。");
        d.action_lbl = ZVP_TR("恢复原厂并打开超采样", "Set Stock & Open Oversampling", "Đặt gốc & mở Oversampling", "純正に戻して超解像へ", "คืนค่าเดิมและเปิด Oversampling", "Reset & Buka Oversampling", "恢復原廠並開啟超採樣");
        break;
    case ZVP_IMG_KIND_HIGHFPS:
        d.title = ZVP_TR("无法打开: FHD 高帧率码率", "Cannot Open: FHD High-FPS Bitrate", "Khong mo duoc: FHD High-FPS", "開けません: FHD 高FPS", "เปิดไม่ได้: FHD High-FPS", "Terkunci: FHD High-FPS", "無法開啟: FHD 高幀率");
        d.why = why;
        d.guide_hdr = ZVP_TR("解锁并启用 FHD 高帧率：", "To unlock & use FHD High-FPS:", "Cách mở khóa FHD High-FPS:", "FHD 高FPS を使うには:", "วิธีปลดล็อก FHD High-FPS:", "Cara buka FHD High-FPS:", "解鎖並啟用 FHD 高幀率：");
        d.guide2 = ZVP_TR("2. 相机菜单设 XAVC S HD 50p/60p 或 100p/120p。", "2. Camera Menu -> File Format: XAVC S HD (50-120p).", "2. Menu máy -> XAVC S HD (50-120p).", "2. 本体メニューを XAVC S HD (50-120p) に。", "2. เมนูกล้องตั้ง XAVC S HD (50-120p)", "2. Pilih XAVC S HD (50-120p) di menu kamera.", "2. 相機選單設 XAVC S HD (50-120p)。");
        d.note_red = ZVP_TR("提示: 50-120p 无法与 OpenGate 或 6K/4.9K 超采样同开。", "Note: 50-120p cannot run with OpenGate or Oversampling.", "Lưu ý: Không chạy chung OpenGate hay Oversampling.", "注意: OpenGate や超解像と併用できません。", "หมายเหตุ: ใช้ร่วมกับ OpenGate หรือ Oversampling ไม่ได้", "Catatan: Tidak bisa dipakai bersama OpenGate / Oversampling.", "提示: 無法與 OpenGate 或超採樣同時啟用。");
        d.action_lbl = ZVP_TR("恢复原厂并打开高帧率", "Set Stock & Open High-FPS", "Đặt gốc & mở High-FPS", "純正に戻して高FPSへ", "คืนค่าเดิมและเปิด High-FPS", "Reset & Buka High-FPS", "恢復原廠並開啟高幀率");
        break;
    default:
        d.title = ZVP_TR("无法打开: USB RAW 外录", "Cannot Open: USB ExtRec (cRAW)", "Khong mo duoc: USB ExtRec", "開けません: USB 外部収録", "เปิดไม่ได้: USB ExtRec", "Terkunci: USB ExtRec", "無法開啟: USB 外錄");
        d.why = why;
        d.guide_hdr = ZVP_TR("解锁并启用 USB 外录：", "To unlock & use USB ExtRec:", "Cách mở khóa USB ExtRec:", "USB 外部収録を使うには:", "วิธีปลดล็อก USB ExtRec:", "Cara buka USB ExtRec:", "解鎖並啟用 USB 外錄：");
        d.guide2 = ZVP_TR("2. 拨盘切至录像档，并通过 USB 电脑遥控触发录制。", "2. Switch dial to Movie mode & connect USB PC Remote.", "2. Chuyển sang quay phim & kết nối USB PC.", "2. 動画モードで USB PC リモート接続。", "2. สลับโหมดวิดีโอและต่อ USB PC Remote", "2. Pindah ke mode Video & sambung USB PC.", "2. 切至錄影檔並使用 USB 電腦遙控。");
        d.note_red = ZVP_TR("提示: 启用 USB 外录时将禁用其他视频分辨率修改。", "Note: USB ExtRec cannot share pipeline with HiRes/High-FPS.", "Lưu ý: Không dùng chung với HiRes/High-FPS.", "注意: 他の解像度パッチと同時使用不可。", "หมายเหตุ: ใช้ร่วมกับแพตช์ความละเอียดอื่นไม่ได้", "Catatan: Tidak bisa digabung dengan mod video lain.", "提示: 無法與其他畫質修改同時啟用。");
        d.action_lbl = ZVP_TR("恢复原厂并打开外录", "Set Stock & Open ExtRec", "Đặt gốc & mở ExtRec", "純正に戻して外録へ", "คืนค่าเดิมและเปิด ExtRec", "Reset & Buka ExtRec", "恢復原廠並開啟外錄");
        break;
    }

    zvp_ui_v2_show_lock_popup(&rt->ui, &d);
}
#endif

static void add_main_row(zvp_img_row_kind_t kind, const char *title, const char *sub,
                         bool has_switch, bool has_pill, bool has_chevron)
{
    if (s_img.main_count >= ZVP_IMG_MAX_MAIN_ROWS) return;
    int idx = s_img.main_count++;
    s_img.main_kinds[idx] = kind;
    zvp_ui_v2_make_row(s_img.main_list, title, sub, has_switch, has_pill, has_chevron,
                       true, on_main_row_press, NULL, (void *)(intptr_t)idx,
                       &s_img.main_rows[idx]);
#if ZVP_FEAT_HIRES || ZVP_FEAT_CRAW
    if (kind == ZVP_IMG_KIND_OPENGATE || kind == ZVP_IMG_KIND_OVERSAMPLE ||
        kind == ZVP_IMG_KIND_HIGHFPS || kind == ZVP_IMG_KIND_EXTREC) {
        s_img.main_rows[idx].on_locked = on_main_row_locked;
    }
#endif
}

static void imaging_build(zvp_ui_t *ui, lv_obj_t *page)
{
    memset(&s_img, 0, sizeof(s_img));
    s_img.page = page;
    s_img.submode = ZVP_IMG_SUB_MAIN;
#if ZVP_FEAT_HIRES
    s_img.og_depth = 0u;
    s_img.og_fmt = 0u;
    s_img.og_rate = 2u; /* default 150M */
    s_img.os_res = 0u;
    s_img.os_depth = 0u;
    s_img.os_fmt = 0u;
    s_img.os_rate = 2u;
#endif

    s_img.main_list = zvp_ui_v2_list_create(page, 0, 0, 640, 352, 8, true);

#if ZVP_FEAT_HIRES
    add_main_row(ZVP_IMG_KIND_OPENGATE,
                 ZVP_TR("OpenGate 3:2 片门", "OpenGate 3:2", "OpenGate 3:2", "OpenGate 3:2", "OpenGate 3:2", "OpenGate 3:2", "OpenGate 3:2 片門"),
                 ZVP_TR("3:2 全传感器读取 · XAVC S FHD", "3:2 24p · 10bit 4:2:2 150M", "Doc 3:2 toan cam bien", "3:2 全センサー読出", "อ่านเซ็นเซอร์เต็ม 3:2", "Baca sensor penuh 3:2", "3:2 全感測器讀取"),
                 true, false, true);

    add_main_row(ZVP_IMG_KIND_OVERSAMPLE,
                 ZVP_TR("4K / FHD 超采样", "4K / FHD Oversampling", "4K / FHD Oversampling", "4K / FHD オーバーサンプリング", "4K / FHD Oversampling", "Oversampling 4K / FHD", "4K / FHD 超採樣"),
                 ZVP_TR("24/25p = 6K · 30p = 4.9K -> 4K / FHD", "24/25p = 6K · 30p = 4.9K -> 4K / FHD", "24/25p = 6K · 30p = 4.9K -> 4K / FHD", "24/25p = 6K · 30p = 4.9K -> 4K / FHD", "24/25p = 6K · 30p = 4.9K -> 4K / FHD", "24/25p = 6K · 30p = 4.9K -> 4K / FHD", "24/25p = 6K · 30p = 4.9K -> 4K / FHD"),
                 false, true, true);

    add_main_row(ZVP_IMG_KIND_HIGHFPS,
                 ZVP_TR("FHD 高帧率码率", "FHD High-FPS Bitrate", "Bitrate FHD High-FPS", "FHD 高FPSビットレート", "บิตเรต FHD เฟรมเรตสูง", "Bitrate FHD High-FPS", "FHD 高幀率位元率"),
                 ZVP_TR("50/60p: 100-200M · 100/120p: 150-200M (L5.1)", "50/60p: 100-200M · 100/120p: 150-200M (L5.1)", "50/60p: 100-200M · 100/120p: 150-200M (L5.1)", "50/60p: 100-200M · 100/120p: 150-200M (L5.1)", "50/60p: 100-200M · 100/120p: 150-200M (L5.1)", "50/60p: 100-200M · 100/120p: 150-200M (L5.1)", "50/60p: 100-200M · 100/120p: 150-200M (L5.1)"),
                 false, true, true);
#endif

#if ZVP_FEAT_CRAW
    add_main_row(ZVP_IMG_KIND_EXTREC,
                 ZVP_TR("USB RAW 外录 (cRAW)", "USB ExtRec (cRAW)", "Ghi USB cRAW", "USB RAW 外部収録", "บันทึก USB cRAW", "Rekam Eksternal USB (cRAW)", "USB RAW 外錄 (cRAW)"),
                 ZVP_TR("cRAW / 12-bit RAW 电脑遥控外录", "cRAW / 12-bit RAW over USB PC Remote", "cRAW / 12-bit RAW qua USB", "cRAW / 12-bit RAW USB PCリモート", "cRAW / 12-bit RAW ผ่าน USB PC", "cRAW / 12-bit RAW via USB PC Remote", "cRAW / 12-bit RAW 電腦遙控外錄"),
                 true, false, true);
#endif

#if ZVP_FEAT_SAFETY_SHUTTER
    add_main_row(ZVP_IMG_KIND_SAFETY,
                 ZVP_TR("安全快门", "Safety Shutter", "Tốc độ an toàn", "安全シャッター", "ชัตเตอร์ปลอดภัย", "Rana Aman", "安全快門"),
                 ZVP_TR("按焦距动态保护最低快门速度", "Focal-length minimum shutter speed floor", "Bảo vệ tốc độ màn trập tối thiểu", "焦点距離連動シャッター下限", "คุมความเร็วชัตเตอร์ขั้นต่ำตามทางยาวโฟกัส", "Batas rana minimum sesuai fokal lensa", "依焦距動態保護最低快門速度"),
                 false, true, true);
#endif

#if ZVP_FEAT_BEAUTY_PROBE
    add_main_row(ZVP_IMG_KIND_BEAUTY,
                 ZVP_TR("人像美颜", "Portrait Beauty", "Làm đẹp", "美肌", "บิวตี้", "Kecantikan", "人像美顏"),
                 ZVP_TR("FC 拍前美肤预设 + 拍后自动修图工作台", "FC skin soften + post-shot retouch studio", "Làm mịn da FC + hậu kỳ ảnh chân dung", "FC美肌プリセット + 撮影後レタッチ", "ปรับผิว FC + สตูดิโอแต่งภาพหลังถ่าย", "Halus kulit FC + studio retouch", "FC 拍前美膚預設 + 拍後修圖工作台"),
                 false, true, true);
#endif

#if ZVP_ENABLE_RAW14_PATCH
    add_main_row(ZVP_IMG_KIND_RAW14,
                 ZVP_TR("14-bit RAW 位深", "RAW Bit Depth", "Độ sâu bit RAW", "RAW ビット深度", "ความลึกบิต RAW", "Kedalaman Bit RAW", "14-bit RAW 位深"),
                 ZVP_TR("解锁机械连拍 / 包围 14-bit RAW", "Unlock 14-bit RAW for Mech Burst / Bracket", "Mở khóa RAW 14-bit chụp liên tiếp", "連写 / ブラケット 14-bit RAW 解禁", "ปลดล็อก RAW 14-bit สำหรับถ่ายต่อเนื่อง", "Buka RAW 14-bit untuk Burst / Bracket", "解鎖機械連拍 / 包圍 14-bit RAW"),
                 true, false, true);
#endif

#if ZVP_FEAT_VIDEO_META
    add_main_row(ZVP_IMG_KIND_VMETA,
                 ZVP_TR("视频元数据 .JSON", "Video Metadata", "Metadata Video", "動画メタデータ", "ข้อมูลเมตาวิดีโอ", "Metadata Video", "影片中繼資料 .JSON"),
                 ZVP_TR("停录后自动生成 .JSON 镜头参数", "Write .JSON lens / camera log on stop rec", "Ghi tệp .JSON thông số khi dừng quay", "録画停止時に .JSON メタデータ出力", "บันทึกไฟล์ .JSON หลังหยุดอัด", "Tulis .JSON info saat berhenti rekam", "停錄後自動產生 .JSON 鏡頭參數"),
                 true, false, false);
#endif

#if ZVP_FEAT_FILTER_LOG
    add_main_row(ZVP_IMG_KIND_FLOG,
                 ZVP_TR("滤镜日志记录", "Filter Record", "Nhật ký bộ lọc", "フィルタ記録", "บันทึกฟิลเตอร์", "Catatan Filter", "濾鏡日誌記錄"),
                 ZVP_TR("拍照记录当前创意样式与 LUT", "Log Look + LUT to /ZVP/filter_log.csv", "Ghi Look + LUT vào filter_log.csv", "撮影時の Look と LUT を CSV 記録", "บันทึก Look และ LUT ลง filter_log.csv", "Catat Look + LUT ke filter_log.csv", "拍照記錄目前風格與 LUT"),
                 true, false, false);
#endif

#if ZVP_ENABLE_AWB_PATCH
    add_main_row(ZVP_IMG_KIND_AWB,
                 ZVP_TR("白平衡优先优化", "AWB Optimize", "Tối ưu AWB", "AWB 最適化", "ปรับแต่ง AWB", "Optimasi AWB", "白平衡優先最佳化"),
                 ZVP_TR("自动白平衡 氛围 -1 · 白色 +97", "Auto WB Ambience -1 · White +97", "AWB Không khí -1 · Trắng +97", "AWB 雰囲気 -1 · 白 +97", "AWB บรรยากาศ -1 · ขาว +97", "AWB Suasana -1 · Putih +97", "自動白平衡 氛圍 -1 · 白色 +97"),
                 true, false, false);
#endif

#if ZVP_FEAT_REC_LOCK
    add_main_row(ZVP_IMG_KIND_RECLOCK,
                 ZVP_TR("录制自动锁定", "Rec Lock", "Khóa khi quay", "録画時自動ロック", "ล็อกขณะบันทึก", "Kunci Rekam", "錄製自動鎖定"),
                 ZVP_TR("开始录影时自动锁定 AWB / AE", "Auto lock AWB / AE while recording", "Tự khóa AWB / AE khi đang quay", "録画中の AWB / AE 自動固定", "ล็อก AWB / AE อัตโนมัติขณะถ่าย", "Kunci AWB / AE otomatis saat rekam", "開始錄影時自動鎖定 AWB / AE"),
                 false, true, false);
#endif

    /* Subpage 1: OpenGate 3:2 */
#if ZVP_FEAT_HIRES
    s_img.sub_opengate = zvp_ui_make_panel(page, 0, 0, 640, 397, 0);
    lv_obj_set_style_border_width(s_img.sub_opengate, 0, 0);
    (void)zvp_ui_v2_subhead_create(s_img.sub_opengate,
                                   ZVP_TR("OpenGate 3:2", "OpenGate 3:2", "OpenGate 3:2", "OpenGate 3:2", "OpenGate 3:2", "OpenGate 3:2", "OpenGate 3:2"),
                                   on_img_sub_back, NULL, &s_img.btn_og_back, NULL);
    lv_obj_t *og_list = zvp_ui_v2_list_create(s_img.sub_opengate, 0, 45, 640, 304, 6, true);
    zvp_ui_v2_make_subrow(og_list,
                          ZVP_TR("启用 OpenGate 3:2", "Enable OpenGate 3:2", "Bật OpenGate 3:2", "OpenGate 3:2 有効化", "เปิดใช้งาน OpenGate 3:2", "Aktifkan OpenGate 3:2", "啟用 OpenGate 3:2"),
                          ZVP_TR("开启 3:2 全片门读写与 MP4 tkhd 比例", "3:2 sensor readout + MP4 DAR", "Đọc cảm biến 3:2 + tỷ lệ MP4", "3:2センサー読出 + MP4比率", "อ่านเซ็นเซอร์ 3:2 + อัตราส่วน MP4", "Baca sensor 3:2 + rasio MP4", "開啟 3:2 全片門讀寫與 MP4 tkhd 比例"),
                          ZVP_UI_SUBROW_SWITCH, true, on_og_sub_press, NULL, (void *)0, &s_img.og_rows[0]);
    zvp_ui_v2_make_subrow(og_list,
                          ZVP_TR("帧率", "Framerate", "Tốc độ khung", "フレームレート", "เฟรมเรต", "Framerate", "幀率"),
                          NULL, ZVP_UI_SUBROW_CYCLE, true, NULL, on_og_sub_cycle, (void *)1, &s_img.og_rows[1]);
    zvp_ui_v2_make_subrow(og_list,
                          ZVP_TR("色彩位深", "Bit Depth", "Độ sâu màu", "ビット深度", "ความลึกสี", "Kedalaman Bit", "色彩位深"),
                          NULL, ZVP_UI_SUBROW_CYCLE, true, NULL, on_og_sub_cycle, (void *)2, &s_img.og_rows[2]);
    zvp_ui_v2_make_subrow(og_list,
                          ZVP_TR("色度采样", "Chroma", "Lấy mẫu màu", "クロマ", "ซับแซมปลิง", "Chroma", "色度取樣"),
                          NULL, ZVP_UI_SUBROW_CYCLE, true, NULL, on_og_sub_cycle, (void *)3, &s_img.og_rows[3]);
    zvp_ui_v2_make_subrow(og_list,
                          ZVP_TR("目标码率", "Bitrate", "Tốc độ bit", "ビットレート", "บิตเรต", "Bitrate", "目標位元率"),
                          NULL, ZVP_UI_SUBROW_CYCLE, true, NULL, on_og_sub_cycle, (void *)4, &s_img.og_rows[4]);
    s_img.og_status_box = zvp_ui_v2_make_sub_status(s_img.sub_opengate, &s_img.og_status_lbl);
    lv_obj_add_flag(s_img.sub_opengate, LV_OBJ_FLAG_HIDDEN);

    /* Subpage 2: 4K / FHD Oversampling */
    s_img.sub_hires = zvp_ui_make_panel(page, 0, 0, 640, 397, 0);
    lv_obj_set_style_border_width(s_img.sub_hires, 0, 0);
    (void)zvp_ui_v2_subhead_create(s_img.sub_hires,
                                   ZVP_TR("4K / FHD 超采样", "4K / FHD Oversampling", "4K / FHD Oversampling", "4K / FHD オーバーサンプリング", "4K / FHD Oversampling", "Oversampling 4K / FHD", "4K / FHD 超採樣"),
                                   on_img_sub_back, NULL, &s_img.btn_hr_back, NULL);
    lv_obj_t *hr_list = zvp_ui_v2_list_create(s_img.sub_hires, 0, 45, 640, 304, 6, true);
    zvp_ui_v2_make_subrow(hr_list,
                          ZVP_TR("目标输出分辨率", "Oversampling Target", "Độ phân giải đích", "出力解像度", "ความละเอียดเป้าหมาย", "Target Resolusi", "目標輸出解析度"),
                          ZVP_TR("24/25p = 6K · 30p = 4.9K 超采样", "24/25p = 6K · 30p = 4.9K Oversampling", "24/25p = 6K · 30p = 4.9K", "24/25p = 6K · 30p = 4.9K", "24/25p = 6K · 30p = 4.9K", "24/25p = 6K · 30p = 4.9K", "24/25p = 6K · 30p = 4.9K 超採樣"),
                          ZVP_UI_SUBROW_CYCLE, true, NULL, on_hr_sub_cycle, (void *)0, &s_img.hr_rows[0]);
    zvp_ui_v2_make_subrow(hr_list,
                          ZVP_TR("帧率与超采", "Framerate / Mode", "FPS / Siêu lấy mẫu", "FPS / 超解像", "เฟรมเรต / โหมด", "FPS / Mode", "幀率與超採"),
                          ZVP_TR("24p/25p = 6K 超采 · 30p = 4.9K 超采", "24/25p = 6K Oversampling · 30p = 4.9K Oversampling", "24/25p = 6K · 30p = 4.9K", "24/25p = 6K · 30p = 4.9K", "24/25p = 6K · 30p = 4.9K", "24/25p = 6K · 30p = 4.9K", "24/25p = 6K 超採 · 30p = 4.9K 超採"),
                          ZVP_UI_SUBROW_CYCLE, true, NULL, on_hr_sub_cycle, (void *)1, &s_img.hr_rows[1]);
    zvp_ui_v2_make_subrow(hr_list,
                          ZVP_TR("色彩位深", "Bit Depth", "Độ sâu màu", "ビット深度", "ความลึกสี", "Kedalaman Bit", "色彩位深"),
                          NULL, ZVP_UI_SUBROW_CYCLE, true, NULL, on_hr_sub_cycle, (void *)2, &s_img.hr_rows[2]);
    s_img.hr_rows[2].on_locked = on_hr_sub_locked;
    zvp_ui_v2_make_subrow(hr_list,
                          ZVP_TR("色度采样", "Chroma", "Lấy mẫu màu", "クロマ", "ซับแซมปลิง", "Chroma", "色度取樣"),
                          NULL, ZVP_UI_SUBROW_PILL, true, NULL, NULL, (void *)3, &s_img.hr_rows[3]);
    s_img.hr_rows[3].on_locked = on_hr_sub_locked;
    zvp_ui_v2_make_subrow(hr_list,
                          ZVP_TR("目标码率", "Bitrate", "Tốc độ bit", "ビットレート", "บิตเรต", "Bitrate", "目標位元率"),
                          NULL, ZVP_UI_SUBROW_CYCLE, true, NULL, on_hr_sub_cycle, (void *)4, &s_img.hr_rows[4]);
    s_img.hr_rows[4].on_locked = on_hr_sub_locked;
    s_img.hr_status_box = zvp_ui_v2_make_sub_status(s_img.sub_hires, &s_img.hr_status_lbl);
    lv_obj_add_flag(s_img.sub_hires, LV_OBJ_FLAG_HIDDEN);

    /* Subpage 3: FHD High-FPS Bitrate */
    s_img.sub_highfps = zvp_ui_make_panel(page, 0, 0, 640, 397, 0);
    lv_obj_set_style_border_width(s_img.sub_highfps, 0, 0);
    (void)zvp_ui_v2_subhead_create(s_img.sub_highfps,
                                   ZVP_TR("FHD 高帧率码率", "FHD High-FPS Bitrate", "Bitrate FHD High-FPS", "FHD 高FPSビットレート", "บิตเรต FHD เฟรมเรตสูง", "Bitrate FHD High-FPS", "FHD 高幀率位元率"),
                                   on_img_sub_back, NULL, &s_img.btn_hf_back, NULL);
    lv_obj_t *hf_list = zvp_ui_v2_list_create(s_img.sub_highfps, 0, 45, 640, 304, 6, false);
    zvp_ui_v2_make_subrow(hf_list,
                          ZVP_TR("FHD 50p / 60p 码率", "FHD 50p / 60p Bitrate", "FHD 50p / 60p", "FHD 50p / 60p", "บิตเรต FHD 50p / 60p", "Bitrate FHD 50p / 60p", "FHD 50p / 60p 位元率"),
                          ZVP_TR("XAVC S HD 50p/60p (High@L5.1 · 8 slices)", "XAVC S HD 50p/60p (High@L5.1 · 8 slices)", "XAVC S HD 50/60p (High@L5.1)", "XAVC S HD 50/60p (High@L5.1)", "XAVC S HD 50/60p (High@L5.1)", "XAVC S HD 50/60p (High@L5.1)", "XAVC S HD 50p/60p (High@L5.1)"),
                          ZVP_UI_SUBROW_CYCLE, false, NULL, on_hf_sub_cycle, (void *)0, &s_img.hf_rows[0]);
    zvp_ui_v2_make_subrow(hf_list,
                          ZVP_TR("FHD 100p / 120p 码率", "FHD 100p / 120p Bitrate", "FHD 100p / 120p", "FHD 100p / 120p", "บิตเรต FHD 100p / 120p", "Bitrate FHD 100p / 120p", "FHD 100p / 120p 位元率"),
                          ZVP_TR("XAVC S HD 100p/120p (High@L5.1 · 8 slices)", "XAVC S HD 100p/120p (High@L5.1 · 8 slices)", "XAVC S HD 100/120p (High@L5.1)", "XAVC S HD 100/120p (High@L5.1)", "XAVC S HD 100/120p (High@L5.1)", "XAVC S HD 100/120p (High@L5.1)", "XAVC S HD 100p/120p (High@L5.1)"),
                          ZVP_UI_SUBROW_CYCLE, false, NULL, on_hf_sub_cycle, (void *)1, &s_img.hf_rows[1]);
    zvp_ui_v2_make_subrow(hf_list,
                          ZVP_TR("恢复原厂码率", "Reset High-FPS to Stock", "Khôi phục gốc", "純正へ戻す", "คืนค่าเดิม", "Reset ke Bawaan", "恢復原廠位元率"),
                          ZVP_TR("将 50/60p 与 100/120p 一键恢复原厂", "Restore 50/60p & 100/120p to stock bitrate", "Đặt lại 50/60p & 100/120p về gốc", "50/60p と 100/120p を純正値へ戻す", "รีเซ็ต 50/60p และ 100/120p เป็นค่าเดิม", "Kembalikan 50/60p & 100/120p ke bawaan", "將 50/60p 與 100/120p 恢復原廠"),
                          ZVP_UI_SUBROW_ACTION, false, on_hf_sub_reset, NULL, (void *)2, &s_img.hf_rows[2]);
    s_img.hf_rows[2].on_locked = on_hf_sub_locked;
    zvp_ui_v2_make_subrow(hf_list,
                          ZVP_TR("相机菜单提示", "Camera Menu Required", "Lưu ý Menu máy", "本体メニュー設定", "คำแนะนำเมนูกล้อง", "Catatan Menu Kamera", "相機選單提示"),
                          ZVP_TR("需在相机菜单选 XAVC S HD 50/60p 或 100/120p", "Select XAVC S HD 50/60p or 100/120p on camera", "Chọn XAVC S HD trên menu máy ảnh", "カメラ側で XAVC S HD 50/60p 等を選択", "ตั้งค่า XAVC S HD ที่เมนูกล้อง", "Pilih XAVC S HD di menu kamera", "需在相機選單選 XAVC S HD"),
                          ZVP_UI_SUBROW_PILL, false, NULL, NULL, (void *)3, &s_img.hf_rows[3]);
    s_img.hf_status_box = zvp_ui_v2_make_sub_status(s_img.sub_highfps, &s_img.hf_status_lbl);
    lv_obj_add_flag(s_img.sub_highfps, LV_OBJ_FLAG_HIDDEN);
#endif

    /* Subpage 4: USB ExtRec (cRAW) */
#if ZVP_FEAT_CRAW
    s_img.sub_extrec = zvp_ui_make_panel(page, 0, 0, 640, 397, 0);
    lv_obj_set_style_border_width(s_img.sub_extrec, 0, 0);
    (void)zvp_ui_v2_subhead_create(s_img.sub_extrec,
                                   ZVP_TR("USB RAW 外录 (cRAW)", "USB ExtRec (cRAW)", "Ghi USB cRAW", "USB RAW 外部収録", "บันทึก USB cRAW", "Rekam USB (cRAW)", "USB RAW 外錄"),
                                   on_img_sub_back, NULL, &s_img.btn_er_back, NULL);
    lv_obj_t *er_list = zvp_ui_v2_list_create(s_img.sub_extrec, 0, 45, 640, 304, 6, false);
    zvp_ui_v2_make_subrow(er_list,
                          ZVP_TR("启用 USB 外录就绪", "USB ExtRec (PC Remote)", "Bật ghi USB cRAW", "USB 外部収録待機", "เปิดพร้อมบันทึก USB", "Aktifkan Rekam USB", "啟用 USB 外錄"),
                          ZVP_TR("仅限 USB 电脑遥控外录 · 禁用 SD 卡写入", "USB PC Remote ONLY (SD card disabled)", "Chỉ qua USB PC (Tắt ghi thẻ SD)", "USB PC専用 (SD書込無効)", "เฉพาะ USB PC เท่านั้น (ปิด SD)", "Khusus USB PC (SD nonaktif)", "僅限 USB 電腦遙控 · 禁用 SD 卡"),
                          ZVP_UI_SUBROW_SWITCH, false, on_er_sub_press, NULL, (void *)0, &s_img.er_rows[0]);
    zvp_ui_v2_make_subrow(er_list,
                          ZVP_TR("输出画面规格", "Output Resolution", "Độ phân giải xuất", "出力フォーマット", "ความละเอียดเอาต์พุต", "Resolusi Output", "輸出畫面規格"),
                          ZVP_TR("FHD 30P (2016x1134) / 3:2 (2016x1336)", "FHD 30P (2016x1134) / 3:2 (2016x1336)", "FHD 30P / 3:2 30P / 3:2 24P", "FHD 30P / 3:2 30P / 3:2 24P", "FHD 30P / 3:2 30P / 3:2 24P", "FHD 30P / 3:2 30P / 3:2 24P", "FHD 30P / 3:2 30P / 3:2 24P"),
                          ZVP_UI_SUBROW_CYCLE, false, NULL, on_er_sub_cycle, (void *)1, &s_img.er_rows[1]);
    s_img.er_rows[1].on_locked = on_er_sub_locked;
    zvp_ui_v2_make_subrow(er_list,
                          ZVP_TR("RAW 编码格式", "Encoding Format", "Định dạng RAW", "RAW エンコード", "รูปแบบเข้ารหัส", "Format Encoding", "RAW 編碼格式"),
                          ZVP_TR("硬件 cRAW (1B/px) 或无压真 12-bit (2B/px)", "Hardware cRAW (1B/px) or Uncomp 12-bit (2B/px)", "cRAW (1B/px) hoặc RAW 12-bit (2B/px)", "cRAW (1B/px) / 非圧縮12-bit (2B/px)", "cRAW (1B/px) หรือ RAW 12-bit", "cRAW (1B/px) / RAW 12-bit (2B/px)", "硬體 cRAW / 無壓 12-bit RAW"),
                          ZVP_UI_SUBROW_CYCLE, false, NULL, on_er_sub_cycle, (void *)2, &s_img.er_rows[2]);
    s_img.er_rows[2].on_locked = on_er_sub_locked;
    zvp_ui_v2_make_subrow(er_list,
                          ZVP_TR("存储路径", "Storage Target", "Đích lưu trữ", "保存先", "ปลายทางบันทึก", "Target Penyimpanan", "儲存路徑"),
                          ZVP_TR("直接录至 SSD 功能开发中 (暂限 USB PC)", "Direct SSD recording coming soon", "Ghi trực tiếp SSD đang phát triển", "SSD直録は開発中", "บันทึกตรงลง SSD เร็วๆ นี้", "Rekam langsung SSD segera hadir", "直接錄至 SSD 開發中"),
                          ZVP_UI_SUBROW_PILL, false, NULL, NULL, (void *)3, &s_img.er_rows[3]);
    s_img.er_rows[3].on_locked = on_er_sub_locked;
    s_img.er_status_box = zvp_ui_v2_make_sub_status(s_img.sub_extrec, &s_img.er_status_lbl);
    lv_obj_add_flag(s_img.sub_extrec, LV_OBJ_FLAG_HIDDEN);
#endif

    /* Subpage 5: Safety Shutter (delegates to page_safety.c) */
#if ZVP_FEAT_SAFETY_SHUTTER
    s_img.sub_safety = zvp_ui_make_panel(page, 0, 0, 640, 397, 0);
    lv_obj_set_style_border_width(s_img.sub_safety, 0, 0);
    zvp_ui_safety_subpage_build(ui, s_img.sub_safety, imaging_exit_to_main);
    lv_obj_add_flag(s_img.sub_safety, LV_OBJ_FLAG_HIDDEN);
#endif

    /* Subpage 6: RAW Bit Depth */
#if ZVP_ENABLE_RAW14_PATCH
    s_img.sub_raw = zvp_ui_make_panel(page, 0, 0, 640, 397, 0);
    lv_obj_set_style_border_width(s_img.sub_raw, 0, 0);
    (void)zvp_ui_v2_subhead_create(s_img.sub_raw,
                                   ZVP_TR("14-bit RAW 位深", "RAW Bit Depth", "Độ sâu bit RAW", "RAW ビット深度", "ความลึกบิต RAW", "Kedalaman Bit RAW", "14-bit RAW 位深"),
                                   on_img_sub_back, NULL, &s_img.btn_raw_back, NULL);
    lv_obj_t *rw_list = zvp_ui_v2_list_create(s_img.sub_raw, 0, 45, 640, 304, 6, true);
    zvp_ui_v2_make_subrow(rw_list,
                          ZVP_TR("启用 RAW 位深修改", "Enable 14-bit RAW Patch", "Bật 14-bit RAW", "14-bit RAW パッチ有効化", "เปิดใช้งานแพตช์ RAW 14-bit", "Aktifkan Patch RAW 14-bit", "啟用 14-bit RAW 修改"),
                          ZVP_TR("覆盖原厂 RAW 采样位深 (重启自动恢复)", "Override RAW bit depth (reboot restores stock)", "Thay đổi bit RAW (khởi động lại về gốc)", "RAW深度上書 (再起動で純正復元)", "เปลี่ยนบิต RAW (รีสตาร์ทกลับค่าเดิม)", "Ubah bit RAW (reboot kembali bawaan)", "覆蓋原廠 RAW 位深 (重啟恢復)"),
                          ZVP_UI_SUBROW_SWITCH, true, on_raw_sub_press, NULL, (void *)0, &s_img.raw_rows[0]);
    zvp_ui_v2_make_subrow(rw_list,
                          ZVP_TR("机械单拍", "Mech Single", "Cơ · Đơn", "機械 · 単写", "กลไก · ทีละภาพ", "Mek · Tunggal", "機械單拍"),
                          NULL, ZVP_UI_SUBROW_CYCLE, true, NULL, on_raw_sub_cycle, (void *)1, &s_img.raw_rows[1]);
    zvp_ui_v2_make_subrow(rw_list,
                          ZVP_TR("机械连拍", "Mech Burst", "Cơ · Liên tiếp", "機械 · 連写", "กลไก · ต่อเนื่อง", "Mek · Burst", "機械連拍"),
                          ZVP_TR("与机械包围共用底层路径", "Shares path with Mech Bracket", "Dùng chung với Bracket cơ", "ブラケットと共通経路", "ใช้พาธร่วมกับบราเก็ต", "Berbagi jalur dengan Mek Bracket", "與機械包圍共用底層路徑"),
                          ZVP_UI_SUBROW_CYCLE, true, NULL, on_raw_sub_cycle, (void *)2, &s_img.raw_rows[2]);
    zvp_ui_v2_make_subrow(rw_list,
                          ZVP_TR("机械包围曝光", "Mech Bracket", "Cơ · Bracket", "機械 · ブラケット", "กลไก · บราเก็ต", "Mek · Bracket", "機械包圍曝光"),
                          ZVP_TR("与机械连拍共用底层路径", "Shares path with Mech Burst", "Dùng chung với Liên tiếp cơ", "連写と共通経路", "ใช้พาธร่วมกับถ่ายต่อเนื่อง", "Berbagi jalur dengan Mek Burst", "與機械連拍共用底層路徑"),
                          ZVP_UI_SUBROW_CYCLE, true, NULL, on_raw_sub_cycle, (void *)3, &s_img.raw_rows[3]);
    zvp_ui_v2_make_subrow(rw_list,
                          ZVP_TR("静音单拍", "Silent Single", "Tĩnh · Đơn", "静音 · 単写", "เงียบ · ทีละภาพ", "Senyap · Tunggal", "靜音單拍"),
                          ZVP_TR("硬件固定 12-bit", "Hardware fixed at 12-bit", "Cố định phần cứng 12-bit", "ハードウェア固定 12-bit", "ฮาร์ดแวร์ล็อก 12-bit", "Terkunci hardware 12-bit", "硬體固定 12-bit"),
                          ZVP_UI_SUBROW_PILL, true, NULL, NULL, (void *)4, &s_img.raw_rows[4]);
    zvp_ui_v2_make_subrow(rw_list,
                          ZVP_TR("静音连拍", "Silent Burst", "Tĩnh · Liên tiếp", "静音 · 連写", "เงียบ · ต่อเนื่อง", "Senyap · Burst", "靜音連拍"),
                          ZVP_TR("硬件固定 12-bit", "Hardware fixed at 12-bit", "Cố định phần cứng 12-bit", "ハードウェア固定 12-bit", "ฮาร์ดแวร์ล็อก 12-bit", "Terkunci hardware 12-bit", "硬體固定 12-bit"),
                          ZVP_UI_SUBROW_PILL, true, NULL, NULL, (void *)5, &s_img.raw_rows[5]);
    zvp_ui_v2_make_subrow(rw_list,
                          ZVP_TR("静音包围", "Silent Bracket", "Tĩnh · Bracket", "静音 · ブラケット", "เงียบ · บราเก็ต", "Senyap · Bracket", "靜音包圍"),
                          ZVP_TR("硬件固定 12-bit", "Hardware fixed at 12-bit", "Cố định phần cứng 12-bit", "ハードウェア固定 12-bit", "ฮาร์ดแวร์ล็อก 12-bit", "Terkunci hardware 12-bit", "硬體固定 12-bit"),
                          ZVP_UI_SUBROW_PILL, true, NULL, NULL, (void *)6, &s_img.raw_rows[6]);
    s_img.raw_status_box = zvp_ui_v2_make_sub_status(s_img.sub_raw, &s_img.raw_status_lbl);
    for (int i = 1; i <= 6; ++i) {
        s_img.raw_rows[i].on_locked = on_raw_sub_locked;
    }
    lv_obj_add_flag(s_img.sub_raw, LV_OBJ_FLAG_HIDDEN);
#endif

#if ZVP_FEAT_BEAUTY_PROBE
    /* 5. 二级子页：人像美颜 */
    s_img.sub_beauty = lv_obj_create(page);
    lv_obj_set_pos(s_img.sub_beauty, 0, 0);
    lv_obj_set_size(s_img.sub_beauty, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(s_img.sub_beauty, 0, 0);
    lv_obj_set_style_border_width(s_img.sub_beauty, 0, 0);
    lv_obj_set_style_pad_all(s_img.sub_beauty, 0, 0);
    lv_obj_clear_flag(s_img.sub_beauty, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_img.sub_beauty, LV_OBJ_FLAG_HIDDEN);
    zvp_ui_beauty_subpage_build(ui, s_img.sub_beauty, imaging_exit_to_main);
#endif
}

static void imaging_build_layers(zvp_ui_t *ui, lv_obj_t *scr)
{
#if ZVP_FEAT_SAFETY_SHUTTER
    zvp_ui_safety_toast_build(ui, scr);
#else
    (void)ui;
    (void)scr;
#endif
}

/* ============================================================================
 * Refresh (Including Mutual-Exclusion Greyed-Out Locking)
 * ========================================================================== */

static zvp_ui_v2_row_t *find_main_row(zvp_img_row_kind_t kind)
{
    for (int i = 0; i < s_img.main_count; ++i) {
        if (s_img.main_kinds[i] == kind) {
            return &s_img.main_rows[i];
        }
    }
    return NULL;
}

static const char *movie_sync_warn(const zvp_runtime_t *rt)
{
    if (!rt) return "";
    if (rt->movie_sync_rc == -EBUSY) {
        return ZVP_TR(" · [录影中]", " · [Rec locked]", " · [Đang quay]", " · [録画中]", " · [กำลังอัด]", " · [Terkunci rekam]", " · [錄影中]");
    }
    if (rt->movie_sync_rc == -ENOTSUP) {
        return ZVP_TR(" · [PAL 需手动切规格]", " · [PAL: manual spec]", " · [PAL: chọn thủ công]", " · [PAL: 手動選択]", " · [PAL: ตั้งค่าเอง]", " · [PAL: atur manual]", " · [PAL 需手動切規格]");
    }
    if (rt->movie_sync_rc == -ENOSYS) {
        return ZVP_TR(" · [制式读取失败]", " · [TV sys err]", " · [Lỗi hệ TV]", " · [方式読取失敗]", " · [อ่านระบบไม่สำเร็จ]", " · [Err sistem TV]", " · [制式讀取失敗]");
    }
    return "";
}

static void imaging_refresh(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    if (!rt) return;

    static const char *const k_d_txt[2] = { "10-bit", "8-bit" };
    static const char *const k_f_txt[2] = { "4:2:2", "4:2:0" };
    static const char *const k_r_txt[4] = { "50M", "100M", "150M", "200M" };
    static const char *const k_60_txt[4] = { "Stock 50M", "100M", "150M", "200M" };
    static const char *const k_120_txt[3] = { "Stock 100M", "150M", "200M" };

    /* 1. Compute active mode states & mutual-exclusion flags */
    bool craw_on = false;
#if ZVP_FEAT_CRAW
    craw_on = (rt->craw.mode == ZVP_CRAW_LIRO_RAW_W0);
    bool er_rec = (rt->craw.shm_snap.rec_state != 0u);
    if (craw_on) {
        if (rt->opengate.mode == ZVP_OPENGATE_MODE_BINNING_24P) s_img.er_res = 2u;
        else if (rt->opengate.mode == ZVP_OPENGATE_MODE_BINNING_30P ||
                 (rt->craw.shm_snap.flags & ZVP_CRAW_FLAG_W0_OPENGATE) != 0u) s_img.er_res = 1u;
        else s_img.er_res = 0u;
        s_img.er_uncomp = (rt->craw.shm_snap.flags & (1u << 18)) ? 1u : 0u;
    }
#endif

    bool og_on = false;
    bool os_on = false;
    bool highfps_on = false;
    bool photo_paused = false;
    uint8_t cur_res = 0u, cur_depth = 0u, cur_fmt = 0u, cur_rate = 2u;
    uint8_t hd60_r = 0u, hd120_r = 0u;

#if ZVP_FEAT_HIRES
    zvp_hires_mode_t eff_hr = rt->hires_photo_suspended ? rt->hires_suspended_mode : rt->hires.mode;
    zvp_opengate_mode_t eff_og = rt->hires_photo_suspended ? rt->og_suspended_mode : rt->opengate.mode;
    bool hires_on = hires_unpack_mode(eff_hr, &cur_res, &cur_depth, &cur_fmt, &cur_rate);
    bool bin_on = (eff_og == ZVP_OPENGATE_MODE_BINNING_24P ||
                   eff_og == ZVP_OPENGATE_MODE_BINNING_30P ||
                   eff_og == ZVP_OPENGATE_MODE_OG32_50P ||
                   eff_og == ZVP_OPENGATE_MODE_OG32_60P);
    og_on = !craw_on && bin_on;
    os_on = !craw_on && !bin_on && hires_on && (cur_res == 0u || cur_res == 1u);
    hd60_r = (rt->hires.hd60_rate <= 3u) ? rt->hires.hd60_rate : (rt->hires.hd60_100m ? 1u : 0u);
    hd120_r = (rt->hires.hd120_rate <= 2u) ? rt->hires.hd120_rate : 0u;
    highfps_on = (hd60_r != 0u) || (hd120_r != 0u);
    photo_paused = rt->hires_photo_suspended && (og_on || os_on);
#endif

    /* Never lock an already-active mode so user can always enter and turn it OFF */
    bool lock_og   = !og_on      && (os_on || highfps_on || craw_on);
    bool lock_os   = !os_on      && (og_on || highfps_on || craw_on);
    bool lock_hfps = !highfps_on && (og_on || os_on      || craw_on);
    bool lock_craw = !craw_on    && (og_on || os_on      || highfps_on);

    const char *lock_reason = "";
    if (highfps_on) {
        lock_reason = ZVP_TR("已锁定: FHD 高帧率启用中 (设回原厂解锁)",
                             "Locked: FHD High-FPS active (set Stock to unlock)",
                             "Đã khóa: FHD High-FPS đang bật",
                             "ロック中: FHD 高FPS 有効 (純正で解除)",
                             "ล็อกอยู่: FHD High-FPS เปิดอยู่",
                             "Terkunci: FHD High-FPS aktif (set Stock untuk buka)",
                             "已鎖定: FHD 高幀率啟用中");
    } else if (og_on) {
        lock_reason = ZVP_TR("已锁定: OpenGate 3:2 启用中",
                             "Locked: OpenGate 3:2 active",
                             "Đã khóa: OpenGate 3:2 đang bật",
                             "ロック中: OpenGate 3:2 有効",
                             "ล็อกอยู่: OpenGate 3:2 เปิดอยู่",
                             "Terkunci: OpenGate 3:2 aktif",
                             "已鎖定: OpenGate 3:2 啟用中");
    } else if (os_on) {
        lock_reason = ZVP_TR("已锁定: 超采样模式启用中",
                             "Locked: Oversampling active",
                             "Đã khóa: Oversampling đang bật",
                             "ロック中: オーバーサンプリング有効",
                             "ล็อกอยู่: Oversampling เปิดอยู่",
                             "Terkunci: Oversampling aktif",
                             "已鎖定: 超採樣模式啟用中");
    } else if (craw_on) {
        lock_reason = ZVP_TR("已锁定: USB RAW 外录启用中",
                             "Locked: USB ExtRec active",
                             "Đã khóa: USB ExtRec đang bật",
                             "ロック中: USB 外部収録有効",
                             "ล็อกอยู่: USB ExtRec เปิดอยู่",
                             "Terkunci: USB ExtRec aktif",
                             "已鎖定: USB RAW 外錄啟用中");
    }

    /* 2. Update Main rows & Subpages */
#if ZVP_FEAT_HIRES
    {
        static const char *const k_og_fps[5] = { "24p", "25p", "30p", "50p", "60p" };
        zvp_ui_v2_row_t *r_og = find_main_row(ZVP_IMG_KIND_OPENGATE);
        char sub[96];
        if (lock_og) {
            snprintf(sub, sizeof(sub), "%s", lock_reason);
        } else if (og_on) {
            const char *fps_s = (eff_og == ZVP_OPENGATE_MODE_BINNING_24P) ? "24p"
                              : (eff_og == ZVP_OPENGATE_MODE_OG32_50P) ? "50p"
                              : (eff_og == ZVP_OPENGATE_MODE_OG32_60P) ? "60p"
                              : ((s_img.og_fps == 1u) ? "25p" : "30p");
            uint8_t bd = (hires_on && (cur_res == 2u || cur_res == 3u)) ? cur_depth : s_img.og_depth;
            uint8_t bf = (hires_on && (cur_res == 2u || cur_res == 3u)) ? cur_fmt : s_img.og_fmt;
            uint8_t br = (hires_on && (cur_res == 2u || cur_res == 3u)) ? cur_rate : s_img.og_rate;
            snprintf(sub, sizeof(sub), "3:2 %s · %s %s %s%s",
                     fps_s, k_d_txt[bd & 1u], k_f_txt[bf & 1u], k_r_txt[br & 3u],
                     photo_paused ? ZVP_TR(" (拍照暂停)", " (Paused)", " (Tam dung)", " (待機)", " (พัก)", " (Jeda)", " (暫停)") : "");
        } else {
            snprintf(sub, sizeof(sub), "3:2 %s · %s %s %s",
                     k_og_fps[s_img.og_fps % 5u],
                     k_d_txt[s_img.og_depth & 1u],
                     k_f_txt[s_img.og_fmt & 1u],
                     k_r_txt[s_img.og_rate & 3u]);
        }
        zvp_ui_v2_row_set(r_og, og_on, lock_og, NULL, ZVP_UI_TONE_GREEN, sub);

        if (s_img.sub_opengate) {
            uint8_t fi = (s_img.og_fps < 5u) ? s_img.og_fps : 0u;
            const char *fps_s = k_og_fps[fi];
            const char *fps_desc = (fi >= 3u)
                ? ZVP_TR("需相机菜单先选 XAVC S HD 50p/60p",
                         "Match Sony menu XAVC S HD 50p/60p",
                         "Chon XAVC S HD 50p/60p tren may",
                         "本体側で XAVC S HD 50p/60p 選択",
                         "เลือก XAVC S HD 50p/60p บนกล้อง",
                         "Pilih XAVC S HD 50p/60p di kamera",
                         "需相機選單先選 XAVC S HD 50p/60p")
                : NULL;
            zvp_ui_v2_subrow_set(&s_img.og_rows[0], og_on, false, NULL, ZVP_UI_TONE_GREEN, NULL);
            zvp_ui_v2_subrow_set(&s_img.og_rows[1], false, false, fps_s,
                                 og_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, fps_desc);
            zvp_ui_v2_subrow_set(&s_img.og_rows[2], false, false, k_d_txt[s_img.og_depth & 1u],
                                 og_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);
            zvp_ui_v2_subrow_set(&s_img.og_rows[3], false, false, k_f_txt[s_img.og_fmt & 1u],
                                 og_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL,
                                 (s_img.og_fmt == 1u)
                                     ? ZVP_TR("4:2:0 支持机内回放", "In-camera playback supported", "Xem trên máy OK", "カメラ内再生可", "ดูในกล้องได้", "Bisa diputar di kamera", "4:2:0 支援機內重播")
                                     : ZVP_TR("4:2:2 需导出电脑回放", "Export to PC for playback", "Xem trên PC", "PC再生のみ", "ดูบน PC เท่านั้น", "Putar di PC saja", "4:2:2 需匯出電腦重播"));
            zvp_ui_v2_subrow_set(&s_img.og_rows[4], false, false, k_r_txt[s_img.og_rate & 3u],
                                 og_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);

            if (s_img.status_override[0]) {
                zvp_ui_v2_set_sub_status(s_img.og_status_box, s_img.og_status_lbl,
                                         s_img.status_override, ZVP_UI_TONE_AMBER);
            } else if (og_on) {
                char og_st[160];
                snprintf(og_st, sizeof(og_st),
                         ZVP_TR("当前: OpenGate 3:2 %s · %s %s %s%s",
                                "Active: OpenGate 3:2 %s · %s %s %s%s",
                                "Bat: OpenGate 3:2 %s · %s %s %s%s",
                                "有効: OpenGate 3:2 %s · %s %s %s%s",
                                "ทำงาน: OpenGate 3:2 %s · %s %s %s%s",
                                "Aktif: OpenGate 3:2 %s · %s %s %s%s",
                                "目前: OpenGate 3:2 %s · %s %s %s%s"),
                         fps_s, k_d_txt[s_img.og_depth & 1u], k_f_txt[s_img.og_fmt & 1u],
                         k_r_txt[s_img.og_rate & 3u], movie_sync_warn(rt));
                zvp_ui_v2_set_sub_status(s_img.og_status_box, s_img.og_status_lbl,
                                         og_st, photo_paused ? ZVP_UI_TONE_AMBER : ZVP_UI_TONE_GREEN);
            } else {
                zvp_ui_v2_set_sub_status(s_img.og_status_box, s_img.og_status_lbl,
                                         ZVP_TR("已关闭 · 打开开关将自动切换机身至 XAVC S FHD",
                                                "OFF · Enabling auto-syncs camera to XAVC S FHD",
                                                "Đang tắt · Bật sẽ chuyển sang XAVC S FHD",
                                                "切 · 有効化で XAVC S FHD へ自動連動",
                                                "ปิด · เปิดเพื่อซิงค์ไปที่ XAVC S FHD อัตโนมัติ",
                                                "OFF · Aktifkan untuk sinkron XAVC S FHD",
                                                "已關閉 · 開啟將自動切換機身至 XAVC S FHD"),
                                         ZVP_UI_TONE_NEUTRAL);
            }
        }
    }

    {
        static const char *const k_os_fps_pill[3] = { "24p (6K)", "25p (6K)", "30p (4.9K)" };
        static const char *const k_os_fps_tag[3]  = { "6K 24p", "6K 25p", "4.9K 30p" };
        const char *fps_pill = k_os_fps_pill[s_img.os_fps % 3u];
        const char *fps_tag  = k_os_fps_tag[s_img.os_fps % 3u];
        zvp_ui_v2_row_t *r_os = find_main_row(ZVP_IMG_KIND_OVERSAMPLE);
        const char *os_pill = ZVP_TR("原厂", "Stock", "Gốc", "純正", "เดิม", "Bawaan", "原廠");
        zvp_ui_tone_t os_tone = ZVP_UI_TONE_NEUTRAL;
        char sub[96];
        if (os_on) {
            os_pill = photo_paused
                ? ZVP_TR("暂停", "Paused", "Tam dung", "待機", "พัก", "Jeda", "暫停")
                : ((cur_res == 1u) ? "4K" : "FHD");
            os_tone = photo_paused ? ZVP_UI_TONE_AMBER : ZVP_UI_TONE_GREEN;
            snprintf(sub, sizeof(sub), "%s -> %s · %s %s %s",
                     fps_tag, (cur_res == 1u) ? "4K" : "FHD",
                     k_d_txt[cur_depth & 1u], k_f_txt[cur_fmt & 1u], k_r_txt[cur_rate & 3u]);
        } else if (lock_os) {
            snprintf(sub, sizeof(sub), "%s", lock_reason);
        } else {
            snprintf(sub, sizeof(sub), "24/25p: 6K · 30p: 4.9K -> 4K / FHD");
        }
        zvp_ui_v2_row_set(r_os, os_on, lock_os, os_pill, os_tone, sub);

        if (s_img.sub_hires) {
            uint8_t tgt = os_on ? ((cur_res == 1u) ? 1u : 2u) : 0u;
            uint8_t res = os_on ? cur_res : s_img.os_res;
            uint8_t d   = os_on ? cur_depth : s_img.os_depth;
            uint8_t f   = os_on ? cur_fmt : s_img.os_fmt;
            uint8_t r   = os_on ? cur_rate : s_img.os_rate;
            if (res == 1u) { d = 1u; f = 1u; } else { f = 0u; }

            const char *tgt_txt = (tgt == 1u) ? "4K"
                                : (tgt == 2u) ? "FHD"
                                : ZVP_TR("原厂", "Stock", "Gốc", "純正", "เดิม", "Bawaan", "原廠");
            const char *fps_sub = (s_img.os_fps == 0u)
                ? ZVP_TR("24p = 6K 超采（相机菜单选 24p）", "24p = 6K Oversampling (match Sony menu 24p)", "24p = 6K (Menu 24p)", "24p = 6K 超解像 (本体 24p)", "24p = 6K (เมนู 24p)", "24p = 6K (menu 24p)", "24p = 6K 超採（選單 24p）")
                : (s_img.os_fps == 1u)
                    ? ZVP_TR("25p = 6K 超采（相机菜单选 25p PAL）", "25p = 6K Oversampling (match Sony menu 25p PAL)", "25p = 6K (Menu 25p)", "25p = 6K 超解像 (本体 25p)", "25p = 6K (เมนู 25p)", "25p = 6K (menu 25p)", "25p = 6K 超採（選單 25p）")
                    : ZVP_TR("30p = 4.9K 超采（相机菜单选 30p）", "30p = 4.9K Oversampling (match Sony menu 30p)", "30p = 4.9K (Menu 30p)", "30p = 4.9K 超解像 (本体 30p)", "30p = 4.9K (เมนู 30p)", "30p = 4.9K (menu 30p)", "30p = 4.9K 超採（選單 30p）");
            zvp_ui_v2_subrow_set(&s_img.hr_rows[0], os_on, false, tgt_txt,
                                 os_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);
            zvp_ui_v2_subrow_set(&s_img.hr_rows[1], false, false, fps_pill,
                                 os_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, fps_sub);
            zvp_ui_v2_subrow_set(&s_img.hr_rows[2], false, !os_on || (res == 1u),
                                 k_d_txt[d & 1u],
                                 os_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL,
                                 (res == 1u)
                                     ? ZVP_TR("4K 超采样固定 8-bit", "4K oversampling fixed at 8-bit", "4K cố định 8-bit", "4K は 8-bit 固定", "4K ล็อก 8-bit", "4K tetap 8-bit", "4K 超採樣固定 8-bit")
                                     : ZVP_TR("FHD 支持 10-bit 与 8-bit", "FHD supports 10-bit & 8-bit", "FHD hỗ trợ 10/8-bit", "FHD は 10/8-bit 対応", "FHD รองรับ 10/8-bit", "FHD mendukung 10/8-bit", "FHD 支援 10-bit 與 8-bit"));
            zvp_ui_v2_subrow_set(&s_img.hr_rows[3], false, true,
                                 k_f_txt[f & 1u], ZVP_UI_TONE_NEUTRAL,
                                 (res == 1u)
                                     ? ZVP_TR("4K 固定 4:2:0 · 支持机内回放", "4K fixed 4:2:0 · In-cam playback OK", "4K cố định 4:2:0", "4K 固定 4:2:0 · 本体再生可", "4K ล็อก 4:2:0 · ดูในกล้องได้", "4K tetap 4:2:0 · Putar di kamera OK", "4K 固定 4:2:0")
                                     : ZVP_TR("FHD 固定 4:2:2 · 需导出电脑回放", "FHD fixed 4:2:2 · PC playback only", "FHD cố định 4:2:2", "FHD 固定 4:2:2 · PC再生のみ", "FHD ล็อก 4:2:2 · ดูบน PC", "FHD tetap 4:2:2 · Putar di PC saja", "FHD 固定 4:2:2"));
            zvp_ui_v2_subrow_set(&s_img.hr_rows[4], false, !os_on, k_r_txt[r & 3u],
                                 os_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);

            if (s_img.status_override[0]) {
                zvp_ui_v2_set_sub_status(s_img.hr_status_box, s_img.hr_status_lbl,
                                         s_img.status_override, ZVP_UI_TONE_AMBER);
            } else if (os_on) {
                char hr_st[160];
                snprintf(hr_st, sizeof(hr_st),
                         ZVP_TR("已启用: %s -> %s · %s %s %s%s",
                                "Active: %s -> %s · %s %s %s%s",
                                "Bat: %s -> %s · %s %s %s%s",
                                "有効: %s -> %s · %s %s %s%s",
                                "ทำงาน: %s -> %s · %s %s %s%s",
                                "Aktif: %s -> %s · %s %s %s%s",
                                "已啟用: %s -> %s · %s %s %s%s"),
                         fps_tag, (res == 1u) ? "4K" : "FHD", k_d_txt[d & 1u], k_f_txt[f & 1u],
                         k_r_txt[r & 3u], movie_sync_warn(rt));
                zvp_ui_v2_set_sub_status(s_img.hr_status_box, s_img.hr_status_lbl,
                                         hr_st, photo_paused ? ZVP_UI_TONE_AMBER : ZVP_UI_TONE_GREEN);
            } else {
                zvp_ui_v2_set_sub_status(s_img.hr_status_box, s_img.hr_status_lbl,
                                         ZVP_TR("原厂输出 · 切换目标分辨率即可开启超采样",
                                                "Stock · Select Target Output (4K / FHD) to enable",
                                                "Gốc · Chọn độ phân giải đích để bật",
                                                "純正出力 · 目標解像度を選ぶと有効化",
                                                "ค่าเดิม · เลือกความละเอียดเพื่อเปิดใช้งาน",
                                                "Bawaan · Pilih Target Resolusi untuk aktifkan",
                                                "原廠輸出 · 切換目標解析度即可開啟"),
                                         ZVP_UI_TONE_NEUTRAL);
            }
        }
    }

    {
        zvp_ui_v2_row_t *r_hf = find_main_row(ZVP_IMG_KIND_HIGHFPS);
        char pill[24], sub[96];
        zvp_ui_tone_t hf_tone = ZVP_UI_TONE_NEUTRAL;
        if (highfps_on) {
            hf_tone = ZVP_UI_TONE_GREEN;
            if (hd60_r != 0u && hd120_r != 0u) {
                snprintf(pill, sizeof(pill), "Active");
            } else if (hd60_r != 0u) {
                snprintf(pill, sizeof(pill), "%s", k_r_txt[hd60_r]);
            } else {
                snprintf(pill, sizeof(pill), "%s", k_120_txt[hd120_r]);
            }
            snprintf(sub, sizeof(sub), "50/60p: %s · 100/120p: %s (L5.1)",
                     k_60_txt[hd60_r], k_120_txt[hd120_r]);
        } else {
            snprintf(pill, sizeof(pill), "%s", ZVP_TR("原厂", "Stock", "Gốc", "純正", "เดิม", "Bawaan", "原廠"));
            if (lock_hfps) {
                snprintf(sub, sizeof(sub), "%s", lock_reason);
            } else {
                snprintf(sub, sizeof(sub), "50/60p: 100-200M · 100/120p: 150-200M (L5.1)");
            }
        }
        zvp_ui_v2_row_set(r_hf, highfps_on, lock_hfps, pill, hf_tone, sub);

        if (s_img.sub_highfps) {
            zvp_ui_v2_subrow_set(&s_img.hf_rows[0], hd60_r != 0u, false, k_60_txt[hd60_r],
                                 (hd60_r != 0u) ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);
            zvp_ui_v2_subrow_set(&s_img.hf_rows[1], hd120_r != 0u, false, k_120_txt[hd120_r],
                                 (hd120_r != 0u) ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);
            zvp_ui_v2_subrow_set(&s_img.hf_rows[2], false, !highfps_on,
                                 ZVP_TR("恢复原厂", "Reset", "Đặt lại", "戻す", "รีเซ็ต", "Reset", "恢復"),
                                 highfps_on ? ZVP_UI_TONE_AMBER : ZVP_UI_TONE_NEUTRAL, NULL);
            zvp_ui_v2_subrow_set(&s_img.hf_rows[3], false, false, "L5.1 OK",
                                 ZVP_UI_TONE_AMBER, NULL);

            char hf_st[160];
            if (highfps_on) {
                snprintf(hf_st, sizeof(hf_st),
                         ZVP_TR("已启用: 50/60p=%s · 100/120p=%s · 机身请选 XAVC S HD",
                                "Active: 50/60p=%s · 100/120p=%s · Set camera to XAVC S HD",
                                "Bat: 60p=%s 120p=%s · Chon XAVC S HD tren may",
                                "有効: 60p=%s 120p=%s · 本体を XAVC S HD へ",
                                "ทำงาน: 60p=%s 120p=%s · ตั้งกล้องที่ XAVC S HD",
                                "Aktif: 50/60p=%s · 100/120p=%s · Pilih XAVC S HD di kamera",
                                "已啟用: 50/60p=%s · 100/120p=%s · 請選 XAVC S HD"),
                         k_60_txt[hd60_r], k_120_txt[hd120_r]);
                zvp_ui_v2_set_sub_status(s_img.hf_status_box, s_img.hf_status_lbl, hf_st, ZVP_UI_TONE_GREEN);
            } else {
                zvp_ui_v2_set_sub_status(s_img.hf_status_box, s_img.hf_status_lbl,
                                         ZVP_TR("原厂码率 · 在上方提升 50/60p 或 100/120p 码率",
                                                "Stock bitrate · Cycle 50/60p or 100/120p above to unlock",
                                                "Gốc · Chỉnh bitrate 50/60p hoặc 100/120p ở trên",
                                                "純正ビットレート · 上の項目で高ビットレート化",
                                                "ค่าเดิม · ปรับบิตเรต 50/60p หรือ 100/120p ด้านบน",
                                                "Bawaan · Ubah bitrate 50/60p atau 100/120p di atas",
                                                "原廠位元率 · 在上方提升 50/60p 或 100/120p"),
                                         ZVP_UI_TONE_NEUTRAL);
            }
        }
    }
#endif /* ZVP_FEAT_HIRES */

#if ZVP_FEAT_CRAW
    {
        zvp_ui_v2_row_t *r_er = find_main_row(ZVP_IMG_KIND_EXTREC);
        uint32_t er_mode_reg = 0u;
        bool er_mode_ok = false, er_is_movie = true;
#if !defined(ZVP_HOST_TEST)
        if (rt->craw.ops.phys_read &&
            rt->craw.ops.phys_read(0xFC0A122Cu, &er_mode_reg, sizeof(er_mode_reg)) == 0) {
            er_mode_ok = true;
            er_is_movie = (er_mode_reg == 0x4BBu);
        }
#endif
        const bool er_is_og = (s_img.er_res == 1u || s_img.er_res == 2u);
        const bool er_is_unc = (s_img.er_uncomp != 0u);
        const char *er_res_tag = (s_img.er_res == 2u) ? "3:2 24P"
                               : (s_img.er_res == 1u) ? "3:2 30P"
                                                      : "FHD 30P";
        const char *er_fmt_str = er_is_unc ? "12-bit RAW" : "cRAW";
        const char *er_dim_str = er_is_og ? "2016x1336" : "2016x1134";

        char er_sub[112];
        if (lock_craw) {
            snprintf(er_sub, sizeof(er_sub), "%s", lock_reason);
        } else if (er_mode_ok && !er_is_movie) {
            snprintf(er_sub, sizeof(er_sub), "%s",
                     ZVP_TR("当前非视频档 · 请拨盘切至录像模式",
                            "Not in Movie mode · Switch dial to Movie",
                            "Khong phai che do quay · Chuyen sang quay phim",
                            "非動画モード · 動画モードへ切替",
                            "ไม่ใช่โหมดวิดีโอ · สลับเป็นโหมดวิดีโอ",
                            "Bukan mode Video · Pindah ke mode Video",
                            "目前非影片檔 · 請切至錄影模式"));
        } else {
            snprintf(er_sub, sizeof(er_sub), "%s · %s · %s (%u slots)",
                     er_rec ? "REC" : (craw_on ? "READY" : "PC Remote"),
                     er_res_tag, er_fmt_str, (unsigned)rt->craw.total_slots);
        }
        zvp_ui_v2_row_set(r_er, craw_on, lock_craw, NULL, ZVP_UI_TONE_GREEN, er_sub);

        if (s_img.sub_extrec) {
            bool busy = er_rec;
            zvp_ui_v2_subrow_set(&s_img.er_rows[0], craw_on, false, NULL, ZVP_UI_TONE_GREEN, NULL);
            zvp_ui_v2_subrow_set(&s_img.er_rows[1], false, busy, er_res_tag,
                                 craw_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);
            zvp_ui_v2_subrow_set(&s_img.er_rows[2], false, busy, er_fmt_str,
                                 craw_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);
            zvp_ui_v2_subrow_set(&s_img.er_rows[3], false, true, "USB PC", ZVP_UI_TONE_AMBER, NULL);

            char st_buf[160];
            if (er_mode_ok && !er_is_movie) {
                snprintf(st_buf, sizeof(st_buf),
                         ZVP_TR("! 非视频档 (0x%03x) · 请切至录像档 · %s %s",
                                "! Not Movie mode (0x%03x) · Switch to Movie · %s %s",
                                "! Khong phai mode quay (0x%03x) · %s %s",
                                "! 非動画 (0x%03x) 動画へ · %s %s",
                                "! ไม่ใช่โหมดวิดีโอ (0x%03x) · %s %s",
                                "! Bukan Video (0x%03x) · %s %s",
                                "! 非影片檔 (0x%03x) · %s %s"),
                         (unsigned)er_mode_reg, er_dim_str, er_fmt_str);
                zvp_ui_v2_set_sub_status(s_img.er_status_box, s_img.er_status_lbl, st_buf, ZVP_UI_TONE_AMBER);
            } else {
                snprintf(st_buf, sizeof(st_buf),
                         "%s %s (%u slots) · Sync rc=%d M10=%u · %s f=%u d=%u",
                         er_dim_str, er_fmt_str, (unsigned)rt->craw.total_slots,
                         (int)s_img.er_sync_rc, (unsigned)rt->opengate.mode,
                         er_rec ? "REC" : (craw_on ? "READY" : "OFF"),
                         (unsigned)rt->craw.shm_snap.write_seq,
                         (unsigned)rt->craw.shm_snap.drop_seq);
                zvp_ui_v2_set_sub_status(s_img.er_status_box, s_img.er_status_lbl, st_buf,
                                         er_rec ? ZVP_UI_TONE_RED : (craw_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL));
            }
        }
    }
#endif

#if ZVP_FEAT_SAFETY_SHUTTER
    {
        zvp_ui_v2_row_t *r_saf = find_main_row(ZVP_IMG_KIND_SAFETY);
        char saf_sum[96];
        bool saf_act = false;
        zvp_ui_safety_format_summary(rt, saf_sum, sizeof(saf_sum), &saf_act);
        const int ui_lang = ZVP_TR(1, 0, 2, 3, 4, 5, 6);
        zvp_ui_v2_row_set(r_saf, saf_act, false,
                          zvp_safety_preset_label(rt->safety.preset, ui_lang),
                          saf_act ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, saf_sum);
        zvp_ui_safety_subpage_refresh(ui, rt);
    }
#endif

#if ZVP_FEAT_BEAUTY_PROBE
    {
        zvp_ui_v2_row_t *r_bt = find_main_row(ZVP_IMG_KIND_BEAUTY);
        char bt_sum[96];
        bool bt_act = false;
        zvp_ui_beauty_format_card_summary(bt_sum, sizeof(bt_sum), &bt_act);
        for (int k = 0; bt_sum[k]; ++k) {
            if (bt_sum[k] == '\n') bt_sum[k] = ' ';
        }
        zvp_ui_v2_row_set(r_bt, bt_act, false,
                          bt_act ? ZVP_TR("已启用", "ON", "Bật", "有効", "เปิด", "Aktif", "已啟用")
                                 : ZVP_TR("待命", "Ready", "Chờ", "待機", "พร้อม", "Siap", "待命"),
                          bt_act ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, bt_sum);
        zvp_ui_beauty_subpage_refresh(ui, rt);
    }
#endif

#if ZVP_ENABLE_RAW14_PATCH
    {
        zvp_ui_v2_row_t *r_rw = find_main_row(ZVP_IMG_KIND_RAW14);
        bool raw_on = (rt->raw14.enabled != 0u) && zvp_raw14_patch_is_applied();
        char raw_sum[96];
        raw14_format_summary(&rt->raw14, raw_sum, sizeof(raw_sum));
        zvp_ui_v2_row_set(r_rw, raw_on, false, NULL, ZVP_UI_TONE_GREEN,
                          raw_on ? raw_sum
                                 : ZVP_TR("原厂默认 · 机械单拍 14-bit / 其余 12-bit",
                                          "Stock OFF · Mech Single 14-bit / others 12-bit",
                                          "Tat goc · Co don 14-bit / con lai 12-bit",
                                          "純正 (切) · 機械単写 14-bit / 他 12-bit",
                                          "ค่าเดิม · กลไกเดี่ยว 14-bit / อื่นๆ 12-bit",
                                          "Bawaan OFF · Mek Tunggal 14-bit / lain 12-bit",
                                          "原廠預設 · 機械單拍 14-bit / 其餘 12-bit"));

        if (s_img.sub_raw) {
            zvp_ui_v2_subrow_set(&s_img.raw_rows[0], raw_on, false, NULL, ZVP_UI_TONE_GREEN, NULL);
            for (uint8_t r = 0u; r < 3u; ++r) {
                uint8_t bit = raw14_bit_ro(&rt->raw14, r);
                zvp_ui_v2_subrow_set(&s_img.raw_rows[r + 1], false, !raw_on,
                                     bit ? "14-bit" : "12-bit",
                                     (raw_on && bit) ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, NULL);
            }
            for (uint8_t r = 3u; r < 6u; ++r) {
                zvp_ui_v2_subrow_set(&s_img.raw_rows[r + 1], false, true,
                                     "12-bit", ZVP_UI_TONE_NEUTRAL, NULL);
            }
            zvp_ui_v2_set_sub_status(s_img.raw_status_box, s_img.raw_status_lbl,
                                     raw_on ? raw_sum
                                            : ZVP_TR("已关闭 · 原厂 RAW 位深 (重启自动恢复)",
                                                     "OFF · Stock RAW bit depth",
                                                     "Đang tắt · Bit RAW gốc",
                                                     "切 · 純正 RAW ビット深度",
                                                     "ปิด · ความลึกบิต RAW เดิม",
                                                     "OFF · Kedalaman RAW bawaan",
                                                     "已關閉 · 原廠 RAW 位深"),
                                     raw_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL);
        }
    }
#endif

#if ZVP_FEAT_VIDEO_META
    {
        zvp_ui_v2_row_t *r_vm = find_main_row(ZVP_IMG_KIND_VMETA);
        bool vm_on = rt->video_meta.enabled;
        char vm_sum[112];
        snprintf(vm_sum, sizeof(vm_sum),
                 ZVP_TR("已写 %u / 失败 %u · 停录写 .JSON",
                        "Written %u / fail %u · Stop -> .JSON",
                        "Đã ghi %u / lỗi %u",
                        "書込 %u / 失敗 %u · 停止で.JSON出力",
                        "เขียน %u / พลาด %u · หยุด -> .JSON",
                        "Tertulis %u / gagal %u · Stop -> .JSON",
                        "已寫 %u / 失敗 %u · 停錄寫 .JSON"),
                 (unsigned)rt->video_meta.written_count, (unsigned)rt->video_meta.failed_count);
        zvp_ui_v2_row_set(r_vm, vm_on, false, NULL, ZVP_UI_TONE_GREEN, vm_sum);
    }
#endif

#if ZVP_FEAT_FILTER_LOG
    {
        zvp_ui_v2_row_t *r_fg = find_main_row(ZVP_IMG_KIND_FLOG);
        bool fg_on = rt->flog.enabled;
        char fg_sum[160];
        if (!fg_on) {
            snprintf(fg_sum, sizeof(fg_sum), "%s",
                     ZVP_TR("已关闭 · 拍照不写日志",
                            "Disabled · Paused",
                            "Đã tắt nhật ký lọc",
                            "無効 · 静止画記録を停止中",
                            "ปิดอยู่ · หยุดบันทึก",
                            "Mati · Dijeda",
                            "已關閉 · 拍照不寫日誌"));
        } else if (rt->flog.recorded_count > 0u) {
            snprintf(fg_sum, sizeof(fg_sum),
                     ZVP_TR("已记 %u (%s -> %s)",
                            "Logged %u (%s -> %s)",
                            "Ghi %u (%s -> %s)",
                            "記録 %u (%s -> %s)",
                            "บันทึก %u (%s -> %s)",
                            "Tercatat %u (%s -> %s)",
                            "已記 %u (%s -> %s)"),
                     (unsigned)rt->flog.recorded_count,
                     rt->flog.last_file[0] ? rt->flog.last_file : "-",
                     rt->flog.last_look[0] ? rt->flog.last_look : "-");
        } else {
            snprintf(fg_sum, sizeof(fg_sum), "%s",
                     ZVP_TR("拍照写 /ZVP/filter_log.csv",
                            "Logs DSC + LUT to /ZVP/filter_log.csv",
                            "Ghi DSC + LUT vào filter_log.csv",
                            "撮影時に filter_log.csv へ記録",
                            "บันทึก DSC + LUT ลง /ZVP/filter_log.csv",
                            "Catat DSC + LUT ke /ZVP/filter_log.csv",
                            "拍照寫 /ZVP/filter_log.csv"));
        }
        zvp_ui_v2_row_set(r_fg, fg_on, false, NULL, ZVP_UI_TONE_GREEN, fg_sum);
    }
#endif

#if ZVP_ENABLE_AWB_PATCH
    {
        zvp_ui_v2_row_t *r_awb = find_main_row(ZVP_IMG_KIND_AWB);
        bool awb_on = rt->awb_opt_enabled && zvp_awb_patch_is_applied();
        zvp_ui_v2_row_set(r_awb, awb_on, false, NULL, ZVP_UI_TONE_GREEN,
                          awb_on
                              ? ZVP_TR("氛围 -1 · 白色 +97 (标准不变)",
                                       "Ambience -1 · White +97 (Std stock)",
                                       "Ấm -1 · Trắng +97",
                                       "雰囲気 -1 · 白 +97 (標準純正)",
                                       "บรรยากาศ -1 · ขาว +97",
                                       "Suasana -1 · Putih +97 (Std bawaan)",
                                       "氛圍 -1 · 白色 +97 (標準不變)")
                              : ZVP_TR("原厂 · 氛围 -24 / 白色 +88",
                                       "Stock · Ambience -24 / White +88",
                                       "Gốc · Ấm -24 / Trắng +88",
                                       "純正 · 雰囲気 -24 / 白 +88",
                                       "เดิม · บรรยากาศ -24 / ขาว +88",
                                       "Bawaan · Suasana -24 / Putih +88",
                                       "原廠 · 氛圍 -24 / 白色 +88"));
    }
#endif

#if ZVP_FEAT_REC_LOCK
    {
        zvp_ui_v2_row_t *r_rl = find_main_row(ZVP_IMG_KIND_RECLOCK);
        zvp_rec_lock_mode_t m = rt->rec_lock.mode;
        bool rl_on = (m != ZVP_REC_LOCK_OFF);
        const char *pill_txt = ZVP_TR("关闭", "OFF", "Tắt", "切", "ปิด", "OFF", "關閉");
        const char *desc_txt = ZVP_TR("录影不自动锁定", "No auto lock", "Không khóa tự động", "録画時自動ロックなし", "ไม่ล็อกอัตโนมัติ", "Tanpa kunci otomatis", "錄影不自動鎖定");
        if (m == ZVP_REC_LOCK_AWB) {
            pill_txt = "AWB";
            desc_txt = ZVP_TR("录影锁自动白平衡", "Lock AWB while recording", "Khóa AWB khi quay", "録画中 AWB 固定", "ล็อก AWB ขณะอัด", "Kunci AWB saat rekam", "錄影鎖自動白平衡");
        } else if (m == ZVP_REC_LOCK_AE) {
            pill_txt = "AE";
            desc_txt = ZVP_TR("录影锁自动曝光", "Lock AE while recording", "Khóa AE khi quay", "録画中 AE 固定", "ล็อก AE ขณะอัด", "Kunci AE saat rekam", "錄影鎖自動曝光");
        } else if (m == ZVP_REC_LOCK_BOTH) {
            pill_txt = "AWB+AE";
            desc_txt = ZVP_TR("录影同步锁 AWB/AE", "Lock AWB & AE while recording", "Khóa AWB & AE", "録画中 AWB/AE 固定", "ล็อก AWB และ AE", "Kunci AWB & AE saat rekam", "錄影同步鎖 AWB/AE");
        }
        zvp_ui_v2_row_set(r_rl, rl_on, false, pill_txt,
                          rl_on ? ZVP_UI_TONE_GREEN : ZVP_UI_TONE_NEUTRAL, desc_txt);
    }
#endif
    (void)imaging_sub_container;
}

static void imaging_sync_overlay(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
#if ZVP_FEAT_SAFETY_SHUTTER
    if (rt && !rt->input.menu_visible && !rt->input.lut_drawer_open &&
        rt->safety_toast_until_ms != 0u) {
        zvp_ui_show_safety_toast(ui, rt);
    } else {
        zvp_ui_safety_toast_hide();
    }
#else
    (void)ui;
    (void)rt;
#endif
}

/* ============================================================================
 * Key Dispatch
 * ========================================================================== */

static bool imaging_handle_modal_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
#if ZVP_FEAT_HIRES
    if (s_img.submode == ZVP_IMG_SUB_OPENGATE) {
        return zvp_ui_v2_sub_on_key(ui, s_img.btn_og_back, s_img.og_rows, 5,
                                    act_mask, imaging_exit_to_main);
    }
    if (s_img.submode == ZVP_IMG_SUB_HIRES) {
        return zvp_ui_v2_sub_on_key(ui, s_img.btn_hr_back, s_img.hr_rows, 5,
                                    act_mask, imaging_exit_to_main);
    }
    if (s_img.submode == ZVP_IMG_SUB_HIGHFPS) {
        return zvp_ui_v2_sub_on_key(ui, s_img.btn_hf_back, s_img.hf_rows, 4,
                                    act_mask, imaging_exit_to_main);
    }
#endif
#if ZVP_FEAT_CRAW
    if (s_img.submode == ZVP_IMG_SUB_EXTREC) {
        return zvp_ui_v2_sub_on_key(ui, s_img.btn_er_back, s_img.er_rows, 4,
                                    act_mask, imaging_exit_to_main);
    }
#endif
#if ZVP_FEAT_SAFETY_SHUTTER
    if (s_img.submode == ZVP_IMG_SUB_SAFETY) {
        return zvp_ui_safety_subpage_on_key(ui, rt, act_mask);
    }
#endif
#if ZVP_FEAT_BEAUTY_PROBE
    if (s_img.submode == ZVP_IMG_SUB_BEAUTY) {
        return zvp_ui_beauty_subpage_on_key(ui, rt, act_mask);
    }
#endif
#if ZVP_ENABLE_RAW14_PATCH
    if (s_img.submode == ZVP_IMG_SUB_RAW) {
        return zvp_ui_v2_sub_on_key(ui, s_img.btn_raw_back, s_img.raw_rows, 7,
                                    act_mask, imaging_exit_to_main);
    }
#endif
    (void)rt;
    return false;
}

static bool imaging_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    (void)rt;
    if (s_img.submode != ZVP_IMG_SUB_MAIN) {
        return false;
    }
    return zvp_ui_v2_list_on_key(ui, s_img.main_rows, s_img.main_count, act_mask);
}

static void imaging_on_leave(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)rt;
#if ZVP_FEAT_SAFETY_SHUTTER
    zvp_ui_safety_reset_state();
#endif
#if ZVP_FEAT_BEAUTY_PROBE
    zvp_ui_beauty_reset_state();
    zvp_beauty_probe_clear_overrides("page_leave");
#endif
    if (s_img.submode != ZVP_IMG_SUB_MAIN) {
        imaging_enter_subpage(ui, ZVP_IMG_SUB_MAIN);
    }
}

static void imaging_reset_state(void)
{
    s_img.submode = ZVP_IMG_SUB_MAIN;
    s_img.last_main_focus = (s_img.main_count > 0) ? s_img.main_rows[0].row : NULL;
#if ZVP_FEAT_HIRES
    s_img.status_override[0] = '\0';
#endif
#if ZVP_FEAT_SAFETY_SHUTTER
    zvp_ui_safety_reset_state();
#endif
#if ZVP_FEAT_BEAUTY_PROBE
    zvp_ui_beauty_reset_state();
#endif
}

const zvp_ui_page_ops_t g_zvp_ui_page_imaging = {
    .build             = imaging_build,
    .build_layers      = imaging_build_layers,
    .refresh           = imaging_refresh,
    .sync_overlay      = imaging_sync_overlay,
    .get_initial_focus = imaging_initial_focus,
    .on_key            = imaging_on_key,
    .handle_modal_key  = imaging_handle_modal_key,
    .on_leave          = imaging_on_leave,
    .reset_state       = imaging_reset_state,
};
