#include "zvp_dcim_scan.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DCIM_SUB_DIR_NAME_MAX  32
#define DCIM_SUB_REL_MAX       48
#define DCIM_MAX_SUB_DIRS      64 /* 每个盘符最多收集的子目录数 */
#define DCIM_MAX_CANDIDATES    2048 /* 候选条目内存上限（与原单目录扫描一致） */

typedef struct dcim_jpg_entry {
    uint32_t key;
    char     name[64];
    char     path[ZVP_DCIM_SCAN_PATH_MAX];
} dcim_jpg_entry_t;

static int dcim_jpg_cmp_desc(const void *a, const void *b)
{
    const dcim_jpg_entry_t *ea = (const dcim_jpg_entry_t *)a;
    const dcim_jpg_entry_t *eb = (const dcim_jpg_entry_t *)b;
    if (ea->key != eb->key) {
        return (ea->key > eb->key) ? -1 : 1;
    }
    return strcmp(eb->name, ea->name);
}

static char ascii_upper(char c)
{
    return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
}

static bool ascii_ieq(const char *a, const char *b)
{
    for (size_t i = 0u;; ++i) {
        if (ascii_upper(a[i]) != ascii_upper(b[i])) return false;
        if (a[i] == '\0') return true;
    }
}

static bool has_jpg_ext(const char *name)
{
    size_t n = strlen(name);
    if (n < 5u) return false;
    return name[n - 4u] == '.' &&
           ascii_upper(name[n - 3u]) == 'J' &&
           ascii_upper(name[n - 2u]) == 'P' &&
           ascii_upper(name[n - 1u]) == 'G';
}

/* 枚举单盘 DCIM 下的子目录名（*.* 失败再试 *）；调用前 find_buf 由外层持有 */
static uint32_t collect_dcim_subdirs(const zvp_dcim_find_ops_t *ops, char drive,
                                     char sub_names[][DCIM_SUB_DIR_NAME_MAX], uint32_t max_subs,
                                     void *find_buf)
{
    static const char *const k_globs[] = { "*.*", "*" };
    uint32_t sub_cnt = 0u;
    for (size_t g = 0u; g < sizeof(k_globs) / sizeof(k_globs[0]) && sub_cnt == 0u; ++g) {
        char pat[96];
        int pn = snprintf(pat, sizeof(pat), "%c:/DCIM/%s", drive, k_globs[g]);
        if (pn <= 0 || (size_t)pn >= sizeof(pat)) continue;
        memset(find_buf, 0, ZVP_DCIM_SCAN_FIND_BUF_SIZE);
        if (ops->find_first(pat, 0x80u, find_buf) != 0) continue;
        do {
            const char *name = NULL;
            uint8_t attr = 0u;
            memcpy(&name, find_buf, sizeof(name));
            memcpy(&attr, (const uint8_t *)find_buf + 38u, 1u);
            if (!name || !name[0] || strcmp(name, ".") == 0 || strcmp(name, "..") == 0) continue;
            if ((attr & 0x10u) == 0u || (attr & 0x08u) != 0u) continue;
            if (strchr(name, '/') || strchr(name, '\\')) continue;
            size_t nl = strlen(name);
            if (nl >= DCIM_SUB_DIR_NAME_MAX) continue;
            bool dup = false;
            for (uint32_t i = 0u; i < sub_cnt; ++i) {
                if (ascii_ieq(sub_names[i], name)) { dup = true; break; }
            }
            if (dup) continue;
            memcpy(sub_names[sub_cnt], name, nl + 1u);
            if (++sub_cnt >= max_subs) break;
        } while (ops->find_next(find_buf) == 0);
    }
    return sub_cnt;
}

int zvp_dcim_list_jpgs(const zvp_dcim_find_ops_t *ops, uint32_t mounts, void *find_buf,
                       char (*out_paths)[ZVP_DCIM_SCAN_PATH_MAX], int max_cnt)
{
    if (!ops || !ops->find_first || !ops->find_next || !find_buf || !out_paths || max_cnt <= 0) {
        return 0;
    }

    /* 先收集完 A:/B: 两盘的全部目标目录（不边枚举目录边扫描，避免嵌套 Fsys_FindFirst 覆盖游标） */
    const uint32_t dir_cap_per_drive = DCIM_MAX_SUB_DIRS;
    const uint32_t total_cap = 2u * dir_cap_per_drive;
    char (*rel_dirs)[DCIM_SUB_REL_MAX] = (char (*)[DCIM_SUB_REL_MAX])calloc(
        total_cap, sizeof(*rel_dirs));
    char *rel_drives = (char *)calloc(total_cap, sizeof(*rel_drives));
    if (!rel_dirs || !rel_drives) {
        free(rel_dirs);
        free(rel_drives);
        return 0;
    }
    uint32_t dir_cnt = 0u;
    static const char k_drv[2] = { 'A', 'B' };
    for (int di = 0; di < 2; ++di) {
        if ((mounts & (1u << di)) == 0u) continue;
        char (*subs)[DCIM_SUB_DIR_NAME_MAX] =
            (char (*)[DCIM_SUB_DIR_NAME_MAX])calloc(dir_cap_per_drive, sizeof(*subs));
        if (!subs) continue;
        uint32_t sc = collect_dcim_subdirs(ops, k_drv[di], subs, dir_cap_per_drive, find_buf);
        for (uint32_t s = 0u; s < sc && dir_cnt < total_cap; ++s) {
            snprintf(rel_dirs[dir_cnt], DCIM_SUB_REL_MAX, "DCIM/%s", subs[s]);
            rel_drives[dir_cnt] = k_drv[di];
            dir_cnt++;
        }
        free(subs);
        if (sc == 0u && dir_cnt < total_cap) {
            /* 兼容异常 PrFILE2 通配符行为：回退标准目录 */
            snprintf(rel_dirs[dir_cnt], DCIM_SUB_REL_MAX, "DCIM/100MSDCF");
            rel_drives[dir_cnt] = k_drv[di];
            dir_cnt++;
        }
    }

    int cap = 128;
    int cnt = 0;
    dcim_jpg_entry_t *arr = (dcim_jpg_entry_t *)malloc((size_t)cap * sizeof(*arr));
    if (!arr) {
        free(rel_dirs);
        free(rel_drives);
        return 0;
    }

    for (uint32_t r = 0u; r < dir_cnt; ++r) {
        char pat[96];
        int pn = snprintf(pat, sizeof(pat), "%c:/%s/*.JPG", rel_drives[r], rel_dirs[r]);
        if (pn <= 0 || (size_t)pn >= sizeof(pat)) continue;
        memset(find_buf, 0, ZVP_DCIM_SCAN_FIND_BUF_SIZE);
        if (ops->find_first(pat, 0x80u, find_buf) != 0) continue;
        do {
            const char *fname = NULL;
            uint8_t attr = 0u;
            uint64_t fsz = 0u;
            uint16_t mdate = 0u, mtime = 0u;
            memcpy(&fname, find_buf, sizeof(fname));
            memcpy(&fsz, (const uint8_t *)find_buf + 8u, 8u);
            memcpy(&mdate, (const uint8_t *)find_buf + 20u, 2u);
            memcpy(&mtime, (const uint8_t *)find_buf + 22u, 2u);
            memcpy(&attr, (const uint8_t *)find_buf + 38u, 1u);
            if (!fname || !fname[0] || strcmp(fname, ".") == 0 || strcmp(fname, "..") == 0) continue;
            if ((attr & 0x18u) != 0u || fsz == 0u || !has_jpg_ext(fname)) continue;

            if (cnt >= cap) {
                if (cap >= DCIM_MAX_CANDIDATES) continue;
                int ncap = cap * 2;
                dcim_jpg_entry_t *narr = (dcim_jpg_entry_t *)realloc(arr, (size_t)ncap * sizeof(*arr));
                if (!narr) continue;
                arr = narr;
                cap = ncap;
            }
            dcim_jpg_entry_t *e = &arr[cnt];
            char full[ZVP_DCIM_SCAN_PATH_MAX];
            int sn = snprintf(full, sizeof(full), "%c:/%s/%s", rel_drives[r], rel_dirs[r], fname);
            if (sn <= 0 || (size_t)sn >= sizeof(full)) continue;
            e->key = ((uint32_t)mdate << 16) | (uint32_t)mtime;
            snprintf(e->name, sizeof(e->name), "%s", fname);
            memcpy(e->path, full, (size_t)sn + 1u);
            cnt++;
        } while (ops->find_next(find_buf) == 0);
    }

    free(rel_dirs);
    free(rel_drives);

    if (cnt > 1) {
        qsort(arr, (size_t)cnt, sizeof(*arr), dcim_jpg_cmp_desc);
    }
    int out_n = (cnt < max_cnt) ? cnt : max_cnt;
    for (int i = 0; i < out_n; ++i) {
        snprintf(out_paths[i], ZVP_DCIM_SCAN_PATH_MAX, "%s", arr[i].path);
    }
    free(arr);
    return out_n;
}
