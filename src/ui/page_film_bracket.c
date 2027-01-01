#include "zvp_ui_internal.h"
#if ZVP_FEAT_FILM_BRACKET

#define ZVP_FBRK_SUB_ROW_COUNT 5

typedef struct zvp_fbrk_sub_ctx {
    lv_obj_t           *root;
    lv_obj_t           *btn_back;
    zvp_ui_v2_subrow_t  rows[ZVP_FBRK_SUB_ROW_COUNT];
    lv_obj_t           *status_box;
    lv_obj_t           *status_lbl;
    void              (*on_exit)(zvp_ui_t *ui);
} zvp_fbrk_sub_ctx_t;

typedef struct zvp_fbrk_hud_ctx {
    lv_obj_t *win;
    lv_obj_t *lbl_progress;
    lv_obj_t *btn_exit;
    lv_obj_t *lbl_exit;
} zvp_fbrk_hud_ctx_t;

static zvp_fbrk_sub_ctx_t s_fbrk;
static zvp_fbrk_hud_ctx_t s_fbrk_hud;

/* ============================================================================
 * 槽位工具：值域 0=原厂 ST，1..num_slots-1=滤镜；槽位 C 额外允许 -1(无)
 * ========================================================================== */

static uint32_t fbrk_slot_count(const zvp_runtime_t *rt)
{
    uint32_t n = rt ? rt->lut.num_slots : 0u;
    return (n >= 1u) ? n : 1u;
}

static int fbrk_cycle_slot(int cur, int delta, uint32_t n, bool allow_none)
{
    int total = (int)n + (allow_none ? 1 : 0);
    if (total <= 0) {
        return 0;
    }
    int idx = cur + (allow_none ? 1 : 0); /* -1(无) -> 0，0 -> 1 ... */
    if (idx < 0) idx = 0;
    if (idx >= total) idx = total - 1;
    int steps = delta % total;
    idx = (idx + steps + total) % total;
    return allow_none ? (idx - 1) : idx;
}

static void fbrk_format_slot(const zvp_runtime_t *rt, int sel, char *buf, size_t cap)
{
    if (!buf || cap == 0u) {
        return;
    }
    if (sel == ZVP_FBRK_SLOT_NONE) {
        snprintf(buf, cap, "%s", ZVP_TR("无 (2 张模式)", "None (2 shots)", "Không (2 tấm)", "なし (2枚モード)", "ไม่มี (โหมด 2 ภาพ)", "Tanpa (2 foto)", "無 (2 張模式)"));
    } else if (sel == 0) {
        snprintf(buf, cap, "%s", ZVP_TR("原厂 ST", "Stock ST", "Gốc ST", "純正 ST", "เดิม ST", "ST Bawaan", "原廠 ST"));
    } else if (rt && (uint32_t)sel < rt->lut.num_slots && rt->lut.look_names[sel][0]) {
        snprintf(buf, cap, "%d %s", sel, rt->lut.look_names[sel]);
    } else {
        snprintf(buf, cap, "#%d", sel);
    }
}

void zvp_ui_fbrk_toggle_arm(zvp_runtime_t *rt, const char *src)
{
    if (!rt) {
        return;
    }
    if (zvp_fbrk_is_active(&rt->fbrk)) {
        (void)zvp_fbrk_cancel(&rt->fbrk, ZVP_FBRK_ERR_USER_CANCEL);
        zvp_logf("[fbrk] disarmed by %s", src ? src : "?");
        zvp_ui_refresh(&rt->ui);
        zvp_ui_sync_overlay(&rt->ui);
        return;
    }
#if ZVP_FEAT_DOUBLE_EXP
    if (zvp_dexp_is_active(&rt->dexp)) {
        zvp_logf("[fbrk] arm refused by %s: double exposure armed", src ? src : "?");
        zvp_ui_refresh(&rt->ui);
        return;
    }
#endif
    int rc = zvp_fbrk_arm(&rt->fbrk, zvp_monotonic_ms());
    if (rc == 0) {
        zvp_logf("[fbrk] armed by %s", src ? src : "?");
        /* 单点即时生效：直接关闭 C1 主菜单回到取景，画面切入槽位 A 并显示状态胶囊 */
        rt->input.menu_visible = false;
        zvp_ui_set_visible(&rt->ui, false);
    } else {
        zvp_logf("[fbrk] arm refused by %s rc=%d err=%s(%d)",
                 src ? src : "?", rc,
                 zvp_fbrk_err_name(rt->fbrk.last_err), (int)rt->fbrk.last_err);
        zvp_ui_refresh(&rt->ui);
    }
}

static void fbrk_apply_slot_step(zvp_runtime_t *rt, uint32_t row, int delta, const char *src)
{
    if (!rt || row > 2u) {
        return;
    }
    if (zvp_fbrk_is_active(&rt->fbrk)) {
        return;
    }
    uint32_t n = fbrk_slot_count(rt);
    zvp_fbrk_config_t cfg = rt->fbrk.cfg;
    if (row == 0u) {
        cfg.slot_a = (int16_t)fbrk_cycle_slot(cfg.slot_a, delta, n, false);
    } else if (row == 1u) {
        cfg.slot_b = (int16_t)fbrk_cycle_slot(cfg.slot_b, delta, n, false);
    } else {
        cfg.slot_c = (int16_t)fbrk_cycle_slot(cfg.slot_c, delta, n, true);
    }
    zvp_fbrk_set_config(&rt->fbrk, &cfg);
    zvp_runtime_save_prefs();
    zvp_logf("[fbrk] %s row=%u -> A=%d B=%d C=%d",
             src ? src : "?", (unsigned)row,
             (int)cfg.slot_a, (int)cfg.slot_b, (int)cfg.slot_c);
    zvp_ui_refresh(&rt->ui);
}

static int fbrk_load_favorites(zvp_runtime_t *rt)
{
    if (!rt) {
        return -1;
    }
    if (zvp_fbrk_is_active(&rt->fbrk)) {
        return -1;
    }
    const zvp_lut_ctx_t *lut = &rt->lut;
    int favs[3] = { 0, 0, 0 };
    int cnt = 0;
    for (uint32_t s = 1u; s < lut->num_slots && cnt < 3; ++s) {
        if (lut->favorite[s]) {
            favs[cnt++] = (int)s;
        }
    }
    if (cnt == 0) {
        zvp_logf("[fbrk] load favorites: none");
        return 0;
    }
    zvp_fbrk_config_t cfg = rt->fbrk.cfg;
    cfg.slot_a = (int16_t)favs[0];
    if (cnt >= 2) {
        cfg.slot_b = (int16_t)favs[1];
    } else if (cfg.slot_b == cfg.slot_a && fbrk_slot_count(rt) > 1u) {
        cfg.slot_b = (cfg.slot_a == 0) ? 1 : 0;
    }
    if (cnt >= 3) {
        cfg.slot_c = (int16_t)favs[2];
    } else if (cnt == 2) {
        cfg.slot_c = ZVP_FBRK_SLOT_NONE; /* 仅 2 款收藏时自动切 2 张模式 */
    }
    zvp_fbrk_set_config(&rt->fbrk, &cfg);
    zvp_runtime_save_prefs();
    zvp_logf("[fbrk] load favorites cnt=%d -> A=%d B=%d C=%d",
             cnt, (int)cfg.slot_a, (int)cfg.slot_b, (int)cfg.slot_c);
    return cnt;
}

/* ============================================================================
 * 配置子页（极简半透：A/B/C 槽位选择器 + 载入收藏前 3 款 + 武装开关）
 * ========================================================================== */

static void on_fbrk_back_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt && s_fbrk.on_exit) {
        s_fbrk.on_exit(&rt->ui);
    }
}

static void on_fbrk_sub_press(void *ud)
{
    uint32_t r = (uint32_t)(uintptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || r >= ZVP_FBRK_SUB_ROW_COUNT) return;
    zvp_ui_set_focus_obj(&rt->ui, s_fbrk.rows[r].row);
    if (r == 0u) {
        zvp_ui_fbrk_toggle_arm(rt, "sub_arm");
    } else if (r == 4u) {
        (void)fbrk_load_favorites(rt);
        zvp_ui_refresh(&rt->ui);
    }
}

static void on_fbrk_sub_cycle(int delta, void *ud)
{
    uint32_t r = (uint32_t)(uintptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || r < 1u || r > 3u) return;
    zvp_ui_set_focus_obj(&rt->ui, s_fbrk.rows[r].row);
    fbrk_apply_slot_step(rt, r - 1u, delta, "sub_cycle");
}

static void on_fbrk_sub_locked(void *ud)
{
    uint32_t r = (uint32_t)(uintptr_t)ud;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || r >= ZVP_FBRK_SUB_ROW_COUNT) return;
    zvp_ui_set_focus_obj(&rt->ui, s_fbrk.rows[r].row);
    if (zvp_fbrk_is_active(&rt->fbrk)) {
        zvp_ui_v2_show_simple_lock(
            &rt->ui,
            ZVP_TR("胶片包围武装中", "Film Bracket Armed", "Film Bracket đang bật", "フィルムブラケット待機中", "คร่อมฟิล์มพร้อมทำงานอยู่", "Bracket Film Siaga", "膠片包圍武裝中"),
            ZVP_TR("武装期间暂锁滤镜槽位更改。", "Slot changes are locked while Film Bracket is armed.", "Không thể đổi khe khi đang bật.", "待機中はスロット変更できません。", "ล็อกการแก้ไขช่องฟิลเตอร์ขณะเปิดพร้อมใช้งาน", "Slot dikunci saat Bracket Film siaga.", "武裝期間暫鎖槽位更改。"),
            ZVP_TR("1. 请先关闭上方“武装胶片包围”开关。", "1. Toggle Arm Film Bracket OFF above first.", "1. Tắt công tắc Arm Film Bracket ở trên.", "1. 上のスイッチをオフにしてください。", "1. ปิดสวิตช์เปิดใช้งานด้านบนก่อน", "1. Matikan sakelar di atas lebih dulu.", "1. 請先關閉上方開關。"),
            ZVP_TR("2. 修改槽位后再重新武装拍摄。", "2. Adjust slots A/B/C and re-arm.", "2. Chỉnh lại khe A/B/C rồi bật lại.", "2. スロット変更後に再有効化してください。", "2. ปรับช่อง A/B/C แล้วค่อยเปิดใหม่", "2. Atur ulang slot lalu aktifkan lagi.", "2. 修改後重新武裝。"),
            ZVP_TR("提示: 已武装状态会直接监听下一次物理快门。", "Note: Armed state intercepts the next shutter press.", "Lưu ý: Trạng thái bật sẽ chờ bấm nút chụp.", "注意: 待機中は次のシャッター押下で発動します。", "หมายเหตุ: สถานะพร้อมจะดักจับการกดชัตเตอร์ครั้งถัดไป", "Catatan: Menunggu tekan rana berikutnya.", "提示: 武裝狀態將監聽下次快門。"));
    } else {
        zvp_ui_v2_show_simple_lock(
            &rt->ui,
            ZVP_TR("无法武装: 互斥模式启用中", "Cannot Arm: Conflict Active", "Xung đột tính năng", "待機不可: 排他機能有効", "เปิดไม่ได้: มีโหมดอื่นเปิดอยู่", "Konflik Aktif", "無法武裝: 互斥模式啟用中"),
            ZVP_TR("当前有对焦包围或双重曝光处于启用状态。", "Focus Bracket or Double Exposure is active right now.", "Focus Bracket hoặc Double Exposure đang bật.", "フォーカスブラケットまたは多重露光が有効です。", "Focus Bracket หรือ Double Exposure กำลังเปิดอยู่", "Bracket Fokus / Eksposur Ganda aktif.", "目前有對焦包圍或雙重曝光啟用中。"),
            ZVP_TR("1. 前往 Tools 关闭当前冲突工具。", "1. Stop/disarm the conflicting tool in Tools.", "1. Tắt tính năng xung đột ở menu Tools.", "1. Tools から競合機能を解除してください。", "1. ปิดโหมดที่ขัดแย้งใน Tools ก่อน", "1. Nonaktifkan alat yang bentrok di Tools.", "1. 請先關閉衝突工具。"),
            ZVP_TR("2. 返回本页即可开启胶片模拟包围。", "2. Return here to arm Film Bracket.", "2. Quay lại đây để bật Film Bracket.", "2. その後この画面で有効化できます。", "2. กลับมาเปิดใช้หน้านี้ได้ทันที", "2. Kembali ke sini untuk mengaktifkan.", "2. 關閉後即可開啟。"),
            ZVP_TR("提示: 胶片包围与景深包围、双重曝光不可同时使用。", "Note: Film Bracket cannot run alongside Focus Bracket or Double Exp.", "Lưu ý: Không chạy chung Focus Bracket / Phơi kép.", "注意: フォーカスブラケットや多重露光と併用不可。", "หมายเหตุ: ใช้ร่วมกับ Focus Bracket หรือภาพซ้อนไม่ได้", "Catatan: Tidak bisa dipakai bersama Bracket Fokus / Eksposur Ganda.", "提示: 無法與景深包圍或雙重曝光同開。"));
    }
}

void zvp_ui_fbrk_subpage_build(zvp_ui_t *ui, lv_obj_t *parent,
                               void (*on_exit)(zvp_ui_t *ui))
{
    (void)ui;
    memset(&s_fbrk, 0, sizeof(s_fbrk));
    s_fbrk.root = parent;
    s_fbrk.on_exit = on_exit;

    (void)zvp_ui_v2_subhead_create(
        parent,
        ZVP_TR("胶片包围", "Film Bracket", "Bao phim", "フィルムブラケット", "ถ่ายคร่อมฟิล์ม", "Bracket Film", "膠片包圍"),
        on_fbrk_back_clicked, NULL, &s_fbrk.btn_back, NULL);

    lv_obj_t *list = zvp_ui_v2_list_create(parent, 0, 45, 640, 304, 6, false);

    zvp_ui_v2_make_subrow(
        list,
        ZVP_TR("武装胶片包围", "Arm Film Bracket", "Bật Film Bracket", "フィルムブラケット待機", "เปิดพร้อมถ่ายคร่อมฟิล์ม", "Siagakan Bracket Film", "武裝膠片包圍"),
        ZVP_TR("按物理快门拍 A 后自动连拍 B / C 滤镜", "Shoot A, then auto shoot slots B / C", "Chụp A, tự động chụp tiếp B / C", "A撮影後 B / C を連続自動撮影", "ถ่าย A แล้วถ่ายช่อง B / C อัตโนมัติ", "Potret A lalu otomatis slot B / C", "拍 A 後自動連拍 B / C 濾鏡"),
        ZVP_UI_SUBROW_SWITCH, false, on_fbrk_sub_press, NULL, (void *)(uintptr_t)0u, &s_fbrk.rows[0]);

    zvp_ui_v2_make_subrow(
        list,
        ZVP_TR("槽位 A (首张)", "Slot A (1st)", "Khe A (ảnh 1)", "スロット A (1枚目)", "ช่อง A (ใบที่ 1)", "Slot A (Ke-1)", "槽位 A (首張)"),
        NULL, ZVP_UI_SUBROW_CYCLE, false, NULL, on_fbrk_sub_cycle, (void *)(uintptr_t)1u, &s_fbrk.rows[1]);

    zvp_ui_v2_make_subrow(
        list,
        ZVP_TR("槽位 B (第 2 张)", "Slot B (2nd)", "Khe B (ảnh 2)", "スロット B (2枚目)", "ช่อง B (ใบที่ 2)", "Slot B (Ke-2)", "槽位 B (第 2 張)"),
        NULL, ZVP_UI_SUBROW_CYCLE, false, NULL, on_fbrk_sub_cycle, (void *)(uintptr_t)2u, &s_fbrk.rows[2]);

    zvp_ui_v2_make_subrow(
        list,
        ZVP_TR("槽位 C (第 3 张)", "Slot C (3rd)", "Khe C (ảnh 3)", "スロット C (3枚目)", "ช่อง C (ใบที่ 3)", "Slot C (Ke-3)", "槽位 C (第 3 張)"),
        NULL, ZVP_UI_SUBROW_CYCLE, false, NULL, on_fbrk_sub_cycle, (void *)(uintptr_t)3u, &s_fbrk.rows[3]);

    zvp_ui_v2_make_subrow(
        list,
        ZVP_TR("载入收藏前 3 款", "Load Top 3 Favorites", "Lấy 3 yêu thích", "お気に入り上位3件を読込", "โหลดรายการโปรด 3 อันดับ", "Muat 3 Favorit Teratas", "載入收藏前 3 款"),
        NULL, ZVP_UI_SUBROW_ACTION, false, on_fbrk_sub_press, NULL, (void *)(uintptr_t)4u, &s_fbrk.rows[4]);

    for (int i = 0; i < 5; ++i) {
        s_fbrk.rows[i].on_locked = on_fbrk_sub_locked;
    }

    s_fbrk.status_box = zvp_ui_v2_make_sub_status(parent, &s_fbrk.status_lbl);
}

void zvp_ui_fbrk_subpage_refresh(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    (void)ui;
    if (!rt || !s_fbrk.rows[0].row) return;
    const zvp_fbrk_ctx_t *fb = &rt->fbrk;
    bool active = zvp_fbrk_is_active(fb);
    bool fb_running = false;
    bool dexp_on = false;
#if ZVP_FEAT_FOCUS_BRACKET
    fb_running = zvp_fb_is_running(&rt->fb);
#endif
#if ZVP_FEAT_DOUBLE_EXP
    dexp_on = zvp_dexp_is_active(&rt->dexp);
#endif
    bool lock_arm = !active && (fb_running || dexp_on);

    zvp_ui_v2_subrow_set(&s_fbrk.rows[0], active, lock_arm, NULL, ZVP_UI_TONE_GREEN,
                         (!active && dexp_on) ? ZVP_TR("已锁定: 双重曝光启用中", "Locked: Double Exposure active", "Khoa: Double Exposure dang bat", "ロック中: 多重露光有効", "ล็อก: ภาพซ้อนทำงานอยู่", "Terkunci: Eksposur Ganda aktif", "已鎖定: 雙重曝光啟用中")
                         : (!active && fb_running) ? ZVP_TR("已锁定: 对焦包围运行中", "Locked: Focus Bracket running", "Khoa: Focus Bracket dang chay", "ロック中: フォーカスブラケット中", "ล็อก: คร่อมโฟกัสกำลังทำงาน", "Terkunci: Bracket Fokus berjalan", "已鎖定: 對焦包圍執行中")
                         : NULL);

    char vbuf[80];
    fbrk_format_slot(rt, (int)fb->cfg.slot_a, vbuf, sizeof(vbuf));
    zvp_ui_v2_subrow_set(&s_fbrk.rows[1], false, active, vbuf, ZVP_UI_TONE_AMBER, NULL);

    fbrk_format_slot(rt, (int)fb->cfg.slot_b, vbuf, sizeof(vbuf));
    zvp_ui_v2_subrow_set(&s_fbrk.rows[2], false, active, vbuf, ZVP_UI_TONE_AMBER, NULL);

    fbrk_format_slot(rt, (int)fb->cfg.slot_c, vbuf, sizeof(vbuf));
    zvp_ui_v2_subrow_set(&s_fbrk.rows[3], false, active, vbuf,
                         (fb->cfg.slot_c < 0) ? ZVP_UI_TONE_NEUTRAL : ZVP_UI_TONE_AMBER, NULL);

    zvp_ui_v2_subrow_set(&s_fbrk.rows[4], false, active,
                         ZVP_TR("填充", "Fill", "Điền", "読込", "เติม", "Isi", "填充"),
                         ZVP_UI_TONE_GREEN, NULL);

    if (s_fbrk.status_box && s_fbrk.status_lbl) {
        char sb[160];
        zvp_ui_tone_t tone = ZVP_UI_TONE_NEUTRAL;
        if (fb_running || dexp_on) {
            snprintf(sb, sizeof(sb), "%s",
                     dexp_on ? ZVP_TR("双重曝光开启中，胶片包围已锁定", "Double Exposure active; Film Bracket locked", "Double Exposure dang bat", "多重露光有効中はロック", "ล็อกระหว่างเปิดภาพซ้อน", "Eksposur Ganda aktif; terkunci", "雙重曝光開啟中，已鎖定")
                             : ZVP_TR("对焦包围运行中，胶片包围已锁定", "Focus Bracket running; Film Bracket locked", "Focus Bracket dang chay", "フォーカスブラケット中はロック", "ล็อกระหว่างถ่ายคร่อมโฟกัส", "Bracket Fokus berjalan; terkunci", "對焦包圍執行中，已鎖定"));
            tone = ZVP_UI_TONE_AMBER;
        } else if (active) {
            uint8_t total = fb->shots_total ? fb->shots_total : 2u;
            snprintf(sb, sizeof(sb),
                     ZVP_TR("已武装 %u/%u · 按物理快门拍 A 后自动补拍 B/C",
                            "Armed %u/%u · Press physical shutter for A, B/C auto",
                            "Bat %u/%u · Bam chup A, tu chup B/C",
                            "待機中 %u/%u · シャッターでA撮影後B/C連写",
                            "พร้อม %u/%u · กดชัตเตอร์ถ่าย A แล้วถ่าย B/C อัตโนมัติ",
                            "Siaga %u/%u · Tekan rana untuk A, B/C otomatis",
                            "已武裝 %u/%u · 按快門拍 A 後自動補拍 B/C"),
                     (unsigned)fb->progress, (unsigned)total);
            tone = ZVP_UI_TONE_GREEN;
        } else if (fb->last_err == ZVP_FBRK_ERR_IN_PLAYBACK || fb->last_err == ZVP_FBRK_ERR_RECORDING) {
            snprintf(sb, sizeof(sb), "%s",
                     ZVP_TR("当前处于回放/录像状态，无法开启",
                            "Playback/recording active, cannot arm",
                            "Đang phát lại/quay, không thể bật",
                            "再生/録画中は開始できません",
                            "ไม่สามารถเปิดขณะดูภาพหรืออัดวิดีโอ", "Mode putar/rekam aktif, tidak bisa siaga", "當前處於重播/錄影狀態，無法開啟"));
            tone = ZVP_UI_TONE_AMBER;
        } else {
            snprintf(sb, sizeof(sb),
                     ZVP_TR("%u 张模式 · 选择 A/B/C 槽位后开启上方武装开关",
                            "%u-shot · Set A/B/C slots then enable Arm switch",
                            "%u tấm · Chọn khe A/B/C rồi bật công tắc",
                            "%u枚 · A/B/C選択後に上のスイッチで開始",
                            "%u ภาพ · เลือกช่อง A/B/C แล้วเปิดสวิตช์",
                            "%u foto · Atur slot A/B/C lalu aktifkan sakelar",
                            "%u 張模式 · 選擇 A/B/C 後開啟上方武裝開關"),
                     (fb->cfg.slot_c >= 0) ? 3u : 2u);
        }
        zvp_ui_v2_set_sub_status(s_fbrk.status_box, s_fbrk.status_lbl, sb, tone);
    }
}

lv_obj_t *zvp_ui_fbrk_subpage_initial_focus(void)
{
    return s_fbrk.rows[0].row ? s_fbrk.rows[0].row : s_fbrk.btn_back;
}

bool zvp_ui_fbrk_subpage_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    (void)rt;
    if (!ui || !s_fbrk.rows[0].row) return false;
    return zvp_ui_v2_sub_on_key(ui, s_fbrk.btn_back, s_fbrk.rows, ZVP_FBRK_SUB_ROW_COUNT,
                                act_mask, s_fbrk.on_exit);
}

/* ============================================================================
 * 取景态半透状态胶囊（ZVP_FBRK_HUD_X/Y/W/H，单触退出）
 * ========================================================================== */

static void on_fbrk_hud_exit_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    if (zvp_fbrk_is_active(&rt->fbrk)) {
        (void)zvp_fbrk_cancel(&rt->fbrk, ZVP_FBRK_ERR_USER_CANCEL);
        zvp_logf("[fbrk] hud exit clicked");
        zvp_ui_refresh(&rt->ui);
        zvp_ui_sync_overlay(&rt->ui);
    }
}

void zvp_ui_fbrk_hud_build(zvp_ui_t *ui, lv_obj_t *scr)
{
    (void)ui;
    memset(&s_fbrk_hud, 0, sizeof(s_fbrk_hud));

    s_fbrk_hud.win = lv_obj_create(scr);
    lv_obj_set_pos(s_fbrk_hud.win, ZVP_FBRK_HUD_X, ZVP_FBRK_HUD_Y);
    lv_obj_set_size(s_fbrk_hud.win, ZVP_FBRK_HUD_W, ZVP_FBRK_HUD_H);
    lv_obj_set_style_bg_color(s_fbrk_hud.win, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(s_fbrk_hud.win, ZVP_UI_OPA_B1_DEEP, 0);
    lv_obj_set_style_border_width(s_fbrk_hud.win, 1, 0);
    lv_obj_set_style_border_color(s_fbrk_hud.win, ZVP_COLOR_WHITE, 0);
    lv_obj_set_style_border_opa(s_fbrk_hud.win, ZVP_UI_OPA_B1_DIVIDER, 0);
    lv_obj_set_style_radius(s_fbrk_hud.win, 0, 0);
    lv_obj_set_style_shadow_width(s_fbrk_hud.win, 0, 0);
    lv_obj_set_style_pad_all(s_fbrk_hud.win, 0, 0);
    lv_obj_clear_flag(s_fbrk_hud.win, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_fbrk_hud.win, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_fbrk_hud.win, on_fbrk_hud_exit_clicked, LV_EVENT_CLICKED, NULL);

    s_fbrk_hud.lbl_progress = zvp_ui_make_label(s_fbrk_hud.win, "", &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_set_pos(s_fbrk_hud.lbl_progress, 12, 9);
    lv_obj_set_width(s_fbrk_hud.lbl_progress, 288);
    lv_label_set_long_mode(s_fbrk_hud.lbl_progress, LV_LABEL_LONG_CLIP);

    (void)zvp_ui_make_divider(s_fbrk_hud.win, 304, 6, 1, 30, ZVP_UI_OPA_B1_DIVIDER);

    s_fbrk_hud.btn_exit = lv_button_create(s_fbrk_hud.win);
    lv_obj_set_pos(s_fbrk_hud.btn_exit, 306, 1);
    lv_obj_set_size(s_fbrk_hud.btn_exit, 92, 40);
    zvp_ui_style_frameless_item(s_fbrk_hud.btn_exit);
    lv_obj_add_event_cb(s_fbrk_hud.btn_exit, on_fbrk_hud_exit_clicked, LV_EVENT_CLICKED, NULL);
    s_fbrk_hud.lbl_exit = zvp_ui_make_label(s_fbrk_hud.btn_exit,
                                            ZVP_TR("退出(OK)", "Exit(OK)", "Thoát", "終了(OK)", "ออก(OK)", "Keluar(OK)", "退出(OK)"),
                                            &zvp_font_zh18, ZVP_COLOR_DANGER_RED);
    lv_obj_center(s_fbrk_hud.lbl_exit);

    lv_obj_add_flag(s_fbrk_hud.win, LV_OBJ_FLAG_HIDDEN);
}

void zvp_ui_fbrk_hud_refresh(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    (void)ui;
    if (!rt || !s_fbrk_hud.lbl_progress) return;
    const zvp_fbrk_ctx_t *fb = &rt->fbrk;
    char pbuf[64];
    char slot_letter = (fb->cur_slot_idx == 0u) ? 'A'
                     : ((fb->cur_slot_idx == 1u) ? 'B' : 'C');
    uint8_t total = fb->shots_total ? fb->shots_total : 2u;
    uint8_t shown = (uint8_t)((fb->progress < total) ? (fb->progress + 1u) : total);
    snprintf(pbuf, sizeof(pbuf), ZVP_TR("胶片包围 %c %u/%u", "Film %c %u/%u", "Phim %c %u/%u", "フィルム %c %u/%u", "ฟิล์ม %c %u/%u", "Film %c %u/%u", "膠片包圍 %c %u/%u"),
             slot_letter, (unsigned)shown, (unsigned)total);
    zvp_ui_set_label_if_changed(s_fbrk_hud.lbl_progress, pbuf);
}

void zvp_ui_fbrk_hud_sync(zvp_ui_t *ui, bool show_hud)
{
    (void)ui;
    if (!s_fbrk_hud.win) return;
    if (show_hud) {
        zvp_ui_fbrk_hud_refresh(ui, zvp_runtime_get());
        lv_obj_clear_flag(s_fbrk_hud.win, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_fbrk_hud.win, LV_OBJ_FLAG_HIDDEN);
    }
}

bool zvp_ui_fbrk_hud_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    (void)ui;
    if (!rt || !(act_mask & ZVP_ACT_NAV_ENTER)) return false;
    if (zvp_fbrk_is_active(&rt->fbrk)) {
        (void)zvp_fbrk_cancel(&rt->fbrk, ZVP_FBRK_ERR_USER_CANCEL);
        zvp_logf("[fbrk] hud exit by OK key");
        zvp_ui_refresh(&rt->ui);
        zvp_ui_sync_overlay(&rt->ui);
        return true;
    }
    return false;
}

void zvp_ui_fbrk_format_summary(const zvp_runtime_t *rt, char *buf, size_t cap, bool *out_active)
{
    if (!rt || !buf || cap == 0u) return;
    const zvp_fbrk_ctx_t *fb = &rt->fbrk;
    bool active = zvp_fbrk_is_active(fb);
    if (out_active) *out_active = active;
    char sa[48], sb[48], sc[48];
    fbrk_format_slot(rt, (int)fb->cfg.slot_a, sa, sizeof(sa));
    fbrk_format_slot(rt, (int)fb->cfg.slot_b, sb, sizeof(sb));
    fbrk_format_slot(rt, (int)fb->cfg.slot_c, sc, sizeof(sc));
    if (active) {
        snprintf(buf, cap,
                 ZVP_TR("已武装: A %s · B %s · C %s",
                        "Armed: A %s · B %s · C %s",
                        "Đã bật: A %s · B %s · C %s",
                        "待機中: A %s · B %s · C %s",
                        "พร้อม: A %s · B %s · C %s", "Siaga: A %s · B %s · C %s", "已武裝: A %s · B %s · C %s"),
                 sa, sb, sc);
    } else {
        snprintf(buf, cap,
                 ZVP_TR("未启用 · A %s · B %s · C %s",
                        "Idle · A %s · B %s · C %s",
                        "Tắt · A %s · B %s · C %s",
                        "停止 · A %s · B %s · C %s",
                        "ปิด · A %s · B %s · C %s", "Nonaktif · A %s · B %s · C %s", "未啟用 · A %s · B %s · C %s"),
                 sa, sb, sc);
    }
}

void zvp_ui_fbrk_reset_state(void)
{
}

#endif /* ZVP_FEAT_FILM_BRACKET */
