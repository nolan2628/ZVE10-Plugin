#ifndef ZVP_DCIM_SCAN_H
#define ZVP_DCIM_SCAN_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ZVP_DCIM_SCAN_PATH_MAX      256u
#define ZVP_DCIM_SCAN_FIND_BUF_SIZE 2088u

typedef struct zvp_dcim_find_ops {
    int (*find_first)(const char *pat, uint32_t attr, void *info);
    int (*find_next)(void *info);
} zvp_dcim_find_ops_t;

/* 扫描已挂载 A:/B: 盘符下 DCIM 全部子目录（兼容 100MSDCF 标准目录、日期命名目录及多段目录）的 JPG，
 * 按 FAT mdate/mtime 降序、文件名降序返回最新 max_cnt 张完整路径（X:/DCIM/<sub>/<name>.JPG）。
 * 内部先收集完子目录名再逐个扫描文件，绝不嵌套调用 find_first 覆盖 PrFILE2 游标；
 * 若某盘 DCIM 子目录枚举为空/失败则回退传统 DCIM/100MSDCF。
 * find_buf 须为至少 2088 字节的可写临时缓冲；调用方负责外层串行化（如 zvp_hal_fsys_io_lock）。 */
int zvp_dcim_list_jpgs(const zvp_dcim_find_ops_t *ops, uint32_t mounts, void *find_buf,
                       char (*out_paths)[ZVP_DCIM_SCAN_PATH_MAX], int max_cnt);

#ifdef __cplusplus
}
#endif

#endif /* ZVP_DCIM_SCAN_H */
