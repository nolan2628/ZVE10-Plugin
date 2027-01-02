#include "zvp_dcim_scan.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct mock_node {
    const char *dir;      /* 所在目录完整路径（如 "B:/DCIM/20270102"） */
    const char *name;     /* 目录项名称 */
    uint8_t     attr;
    uint16_t    mdate;
    uint16_t    mtime;
    uint64_t    size;
} mock_node_t;

static mock_node_t s_nodes[256];
static int s_node_cnt = 0;

static bool s_strict_star_glob = false;      /* *.* 不匹配无扩展名项（模拟严格通配符） */
static bool s_dcim_root_unreadable = false;  /* 枚举 DCIM 目录本身失败 */
static bool s_loose_jpg_glob = false;        /* *.JPG 也返回非 JPG 项 */

static bool s_scan_active = false;
static bool s_nested_find_called = false;
static int  s_scan_pos = 0;
static int  s_scan_cnt = 0;
static const mock_node_t *s_matches[512];

static char ascii_up(char c)
{
    return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
}

static bool ends_with_jpg_ci(const char *s)
{
    size_t n = strlen(s);
    if (n < 4u) return false;
    return s[n - 4u] == '.' && ascii_up(s[n - 3u]) == 'J' &&
           ascii_up(s[n - 2u]) == 'P' && ascii_up(s[n - 1u]) == 'G';
}

static bool glob_match(const char *glob, const char *name)
{
    if (strcmp(glob, "*") == 0) return true;
    if (strcmp(glob, "*.*") == 0) {
        if (s_strict_star_glob && strchr(name, '.') == NULL) return false;
        return true;
    }
    if (strcmp(glob, "*.JPG") == 0) {
        if (ends_with_jpg_ci(name)) return true;
        return s_loose_jpg_glob;
    }
    return false;
}

static void mock_fill_info(void *info, const mock_node_t *n)
{
    memset(info, 0, ZVP_DCIM_SCAN_FIND_BUF_SIZE);
    const char *np = n->name;
    memcpy(info, &np, sizeof(np));
    memcpy((uint8_t *)info + 8u, &n->size, sizeof(n->size));
    memcpy((uint8_t *)info + 20u, &n->mdate, 2u);
    memcpy((uint8_t *)info + 22u, &n->mtime, 2u);
    memcpy((uint8_t *)info + 38u, &n->attr, 1u);
}

static int mock_find_first(const char *pat, uint32_t attr, void *info)
{
    (void)attr;
    if (s_scan_active) {
        s_nested_find_called = true;
    }
    s_scan_active = false;
    s_scan_pos = 0;
    s_scan_cnt = 0;

    const char *slash = strrchr(pat, '/');
    if (!slash) return -1;
    char dir[64];
    size_t dlen = (size_t)(slash - pat);
    assert(dlen < sizeof(dir));
    memcpy(dir, pat, dlen);
    dir[dlen] = '\0';
    const char *glob = slash + 1;

    if (s_dcim_root_unreadable && (strcmp(dir, "A:/DCIM") == 0 || strcmp(dir, "B:/DCIM") == 0)) {
        return -2;
    }

    for (int i = 0; i < s_node_cnt; ++i) {
        if (strcmp(s_nodes[i].dir, dir) != 0) continue;
        if (!glob_match(glob, s_nodes[i].name)) continue;
        assert(s_scan_cnt < (int)(sizeof(s_matches) / sizeof(s_matches[0])));
        s_matches[s_scan_cnt++] = &s_nodes[i];
    }
    if (s_scan_cnt == 0) return -1;
    s_scan_active = true;
    mock_fill_info(info, s_matches[0]);
    return 0;
}

static int mock_find_next(void *info)
{
    if (!s_scan_active) return -1;
    ++s_scan_pos;
    if (s_scan_pos >= s_scan_cnt) {
        s_scan_active = false;
        return -1;
    }
    mock_fill_info(info, s_matches[s_scan_pos]);
    return 0;
}

static void add_node(const char *dir, const char *name, uint8_t attr,
                     uint16_t mdate, uint16_t mtime, uint64_t size)
{
    assert(s_node_cnt < (int)(sizeof(s_nodes) / sizeof(s_nodes[0])));
    s_nodes[s_node_cnt++] = (mock_node_t){ dir, name, attr, mdate, mtime, size };
}

static void reset_fs(void)
{
    s_node_cnt = 0;
    s_strict_star_glob = false;
    s_dcim_root_unreadable = false;
    s_loose_jpg_glob = false;
    s_scan_active = false;
    s_nested_find_called = false;
    s_scan_pos = 0;
    s_scan_cnt = 0;
}

static void test_cross_folder_sort_and_max_cnt(void)
{
    reset_fs();
    /* DCIM 根目录：混入 "." / ".." / 卷标 / 普通文件，必须只取子目录 */
    add_node("B:/DCIM", ".", 0x10u, 0x5000u, 0x1000u, 0u);
    add_node("B:/DCIM", "..", 0x10u, 0x5000u, 0x1000u, 0u);
    add_node("B:/DCIM", "100MSDCF", 0x10u, 0x5000u, 0x1000u, 0u);
    add_node("B:/DCIM", "20270102", 0x10u, 0x5001u, 0x1000u, 0u);
    add_node("B:/DCIM", "20270103", 0x10u, 0x5002u, 0x1000u, 0u);
    add_node("B:/DCIM", "VOL", 0x08u, 0x5000u, 0x1000u, 0u);
    add_node("B:/DCIM", "README.TXT", 0x20u, 0x6000u, 0x6000u, 1024u);

    /* 100MSDCF 内最新照片也比日期目录里的旧，验证跨目录全局时间排序而非目录拼接 */
    add_node("B:/DCIM/100MSDCF", "DSC00001.JPG", 0x20u, 0x58E7u, 0x1000u, 100u);
    add_node("B:/DCIM/100MSDCF", "DSC00002.JPG", 0x20u, 0x58E7u, 0x2000u, 100u);
    add_node("B:/DCIM/100MSDCF", "DSC9998.JPG", 0x20u, 0x58E7u, 0x7000u, 0u); /* 0B 幽灵项 */
    add_node("B:/DCIM/100MSDCF", "DIR.JPG", 0x10u, 0x58E7u, 0x7000u, 100u);    /* 同名目录项 */
    add_node("B:/DCIM/100MSDCF", "DSC00003.ARW", 0x20u, 0x58E7u, 0x7000u, 100u);

    add_node("B:/DCIM/20270102", "DSC00010.jpg", 0x20u, 0x58E7u, 0x3000u, 100u); /* 小写扩展名 */
    add_node("B:/DCIM/20270102", "DSC00009.JPG", 0x20u, 0x58E7u, 0x2500u, 100u);

    /* 最新两张同 mdate/mtime，按文件名降序 tie-break（与原逻辑一致） */
    add_node("B:/DCIM/20270103", "DSC00011.JPG", 0x20u, 0x58E8u, 0x4000u, 100u);
    add_node("B:/DCIM/20270103", "DSC00013.JPG", 0x20u, 0x58E8u, 0x4000u, 100u);
    add_node("B:/DCIM/20270103", "DSC00012.JPG", 0x20u, 0x58E8u, 0x3800u, 100u);

    /* A 盘另有一张子目录照片：仅挂载 B 盘时不应出现 */
    add_node("A:/DCIM", "20270103", 0x10u, 0x5002u, 0x1000u, 0u);
    add_node("A:/DCIM/20270103", "DSC00020.JPG", 0x20u, 0x58E8u, 0x5000u, 100u);

    uint8_t fbuf[ZVP_DCIM_SCAN_FIND_BUF_SIZE];
    zvp_dcim_find_ops_t ops = { mock_find_first, mock_find_next };
    char out[16][ZVP_DCIM_SCAN_PATH_MAX];

    /* 仅 B 盘：7 张跨三个目录的 JPG 按时间/文件名降序排列 */
    int n = zvp_dcim_list_jpgs(&ops, 0x2u, fbuf, out, 16);
    assert(n == 7);
    const char *const k_expect_b[] = {
        "B:/DCIM/20270103/DSC00013.JPG",
        "B:/DCIM/20270103/DSC00011.JPG",
        "B:/DCIM/20270103/DSC00012.JPG",
        "B:/DCIM/20270102/DSC00010.jpg",
        "B:/DCIM/20270102/DSC00009.JPG",
        "B:/DCIM/100MSDCF/DSC00002.JPG",
        "B:/DCIM/100MSDCF/DSC00001.JPG",
    };
    for (int i = 0; i < 7; ++i) {
        if (strcmp(out[i], k_expect_b[i]) != 0) {
            fprintf(stderr, "mismatch [%d]: got %s expected %s\n", i, out[i], k_expect_b[i]);
        }
        assert(strcmp(out[i], k_expect_b[i]) == 0);
    }
    assert(!s_nested_find_called);
    assert(!s_scan_active);

    /* max_cnt 截断：仅取最新 1 张（位于日期目录而非 100MSDCF） */
    assert(zvp_dcim_list_jpgs(&ops, 0x2u, fbuf, out, 1) == 1);
    assert(strcmp(out[0], "B:/DCIM/20270103/DSC00013.JPG") == 0);
    assert(!s_nested_find_called);
    assert(!s_scan_active);

    /* 双盘挂载 A+B：A 盘的 DSC00020 插入到最新位置 */
    assert(zvp_dcim_list_jpgs(&ops, 0x3u, fbuf, out, 16) == 8);
    assert(strcmp(out[0], "A:/DCIM/20270103/DSC00020.JPG") == 0);
    assert(!s_nested_find_called);

    /* 宽松 glob 返回非 JPG 项时仍被扩展名过滤 */
    s_loose_jpg_glob = true;
    assert(zvp_dcim_list_jpgs(&ops, 0x2u, fbuf, out, 16) == 7);
    assert(!s_nested_find_called);
}

static void test_glob_and_standard_fallbacks(void)
{
    uint8_t fbuf[ZVP_DCIM_SCAN_FIND_BUF_SIZE];
    zvp_dcim_find_ops_t ops = { mock_find_first, mock_find_next };
    char out[8][ZVP_DCIM_SCAN_PATH_MAX];

    /* 1) *.* 不匹配无扩展名目录名时自动回退 * 通配符 */
    reset_fs();
    s_strict_star_glob = true;
    add_node("B:/DCIM", "100MSDCF", 0x10u, 0x5000u, 0x1000u, 0u);
    add_node("B:/DCIM", "20270101", 0x10u, 0x5000u, 0x1000u, 0u);
    add_node("B:/DCIM/100MSDCF", "DSC00001.JPG", 0x20u, 0x58E7u, 0x1000u, 100u);
    add_node("B:/DCIM/20270101", "DSC00005.JPG", 0x20u, 0x58E7u, 0x5000u, 100u);
    assert(zvp_dcim_list_jpgs(&ops, 0x2u, fbuf, out, 8) == 2);
    assert(strcmp(out[0], "B:/DCIM/20270101/DSC00005.JPG") == 0);
    assert(strcmp(out[1], "B:/DCIM/100MSDCF/DSC00001.JPG") == 0);
    assert(!s_nested_find_called);

    /* 2) DCIM 目录本身枚举失败时回退传统 DCIM/100MSDCF */
    reset_fs();
    s_dcim_root_unreadable = true;
    add_node("B:/DCIM/100MSDCF", "DSC00007.JPG", 0x20u, 0x58E7u, 0x1000u, 100u);
    assert(zvp_dcim_list_jpgs(&ops, 0x2u, fbuf, out, 8) == 1);
    assert(strcmp(out[0], "B:/DCIM/100MSDCF/DSC00007.JPG") == 0);
    assert(!s_nested_find_called);

    /* 3) 完全空卡返回 0 */
    reset_fs();
    assert(zvp_dcim_list_jpgs(&ops, 0x2u, fbuf, out, 8) == 0);

    /* 4) 参数保护 */
    assert(zvp_dcim_list_jpgs(NULL, 0x2u, fbuf, out, 8) == 0);
    assert(zvp_dcim_list_jpgs(&ops, 0x2u, NULL, out, 8) == 0);
    assert(zvp_dcim_list_jpgs(&ops, 0x2u, fbuf, NULL, 8) == 0);
    assert(zvp_dcim_list_jpgs(&ops, 0x2u, fbuf, out, 0) == 0);
}

int main(void)
{
    test_cross_folder_sort_and_max_cnt();
    test_glob_and_standard_fallbacks();
    printf("[OK] test_zvp_dcim_scan passed\n");
    return 0;
}
