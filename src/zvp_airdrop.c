#define _GNU_SOURCE
#include "zvp_airdrop.h"
#include "zvp_runtime.h"
#include "hal/zvp_hal.h"
#ifdef LV_USE_TJPGD
#undef LV_USE_TJPGD
#endif
#define LV_USE_TJPGD 1
#include "tjpgd.h"

#if ZVP_FEAT_FILE_SHARE

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if !defined(ZVP_HOST_TEST)
#include <dlfcn.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/wait.h>
__asm__(".symver dlsym, dlsym@GLIBC_2.4");

typedef int (*fn_ad_pt_create_t)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);
typedef int (*fn_ad_pt_detach_t)(pthread_t);
typedef int (*fn_ad_pt_attr_init_t)(pthread_attr_t *);
typedef int (*fn_ad_pt_attr_setstack_t)(pthread_attr_t *, size_t);
typedef int (*fn_ad_pt_attr_destroy_t)(pthread_attr_t *);
typedef int (*fn_ad_pt_sigmask_t)(int, const sigset_t *, sigset_t *);
typedef int (*fn_ad_ioctl_t)(int, unsigned long, ...);
typedef int (*fn_ad_upm_gen_id_t)(uint32_t owner_id, uint32_t *out_id);
typedef int (*fn_ad_upm_rel_id_t)(uint32_t id);
typedef int (*fn_ad_upm_set_dis_apo_t)(uint32_t id);
typedef int (*fn_ad_upm_clr_dis_apo_t)(uint32_t id);
typedef int (*fn_ad_init_wlan_t)(void);
typedef int (*fn_ad_port_start_bcm_t)(void);
typedef int (*fn_ad_port_stop_bcm_t)(void);
#endif

#define AD_RUN_DIR       "/tmp/zve10_ad"
#define AD_SYNC_DIR      "/tmp/zve10_ad_tosd"
#define AD_SYNC_READY    "/tmp/zve10_ad_tosd/.ready"
#define AD_SYNC_DONE     "/tmp/zve10_ad_tosd/.done"
#define AD_NVRAM_PATH    "/usr/share/network/nvram/2_4GHz_high_5GHz_high/bcm4339_H_H_09.txt"
#define AD_GPIO_IOCTL    0xc0104702UL

static const char *const k_ad_ram_files[4] = {
    "bcm4339_nexmon.bin",
    "zve10_ad_probe.elf",
    "owl.elf",
    "zve10_airdrop.elf",
};

/* Sony libInfraFsys (PrFILE2) requires strict 8.3 filenames when writing to SD */
static const char *const k_ad_sd_files[4] = {
    "BCM4339.BIN",
    "ADPROBE.ELF",
    "OWL.ELF",
    "AIRDROP.ELF",
};

static const uint8_t k_ad_exec[4] = { 0u, 1u, 1u, 1u };

typedef struct zvp_ad_ctx {
    pthread_mutex_t lock;
    zvp_ad_state_t  state;
    bool            starting;
    bool            stopping;
    bool            scanning;
    bool            sending;
    bool            cancel_req;
    bool            stop_scan_req;
    bool            stack_up;
    int             progress_pct;
    char            status_text[ZVP_AD_STATUS_LEN];

    uint32_t        peer_count;
    zvp_ad_peer_t   peers[ZVP_AD_MAX_PEERS];

    zvp_ad_photo_t *photos;
    uint32_t        photo_count;
    uint32_t        photo_index;

    pid_t           owl_pid;
    pid_t           scan_pid;
    pid_t           send_pid;
    pid_t           ble_pid;
    uint32_t        upm_apo_id;
    bool            upm_apo_disabled;
} zvp_ad_ctx_t;

static zvp_ad_ctx_t s_ad = {
    .lock = PTHREAD_MUTEX_INITIALIZER,
    .state = ZVP_AD_OFF,
    .owl_pid = -1,
    .scan_pid = -1,
    .send_pid = -1,
};

static bool s_ram_synced = false;

static void ad_set_status(zvp_ad_state_t st, int pct, const char *msg)
{
    pthread_mutex_lock(&s_ad.lock);
    if (s_ad.cancel_req) {
        pthread_mutex_unlock(&s_ad.lock);
        return;
    }
    s_ad.state = st;
    if (pct >= 0) s_ad.progress_pct = pct;
    if (msg) snprintf(s_ad.status_text, sizeof(s_ad.status_text), "%s", msg);
    pthread_mutex_unlock(&s_ad.lock);
}

#if !defined(ZVP_HOST_TEST)

static pthread_mutex_t s_stack_lock = PTHREAD_MUTEX_INITIALIZER;
static pid_t s_module_pid = -1;

static bool ad_cancelled(void)
{
    pthread_mutex_lock(&s_ad.lock);
    bool cancelled = s_ad.cancel_req;
    pthread_mutex_unlock(&s_ad.lock);
    return cancelled;
}

/* Module entry/exit may block in the SDIO driver. Keep it outside im.elf,
 * bound the wait, and never overlap another operation with a stuck child.
 * Caller holds s_stack_lock; child only uses async-signal-safe syscalls.
 * Use a pipe to retrieve the exact errno because im.elf catches SIGCHLD and
 * may reap the child before waitpid() runs (which otherwise yields -ECHILD). */
static int ad_module_call(long nr, unsigned long a, unsigned long b,
                          unsigned long c)
{
    if (s_module_pid > 1) {
        pid_t got = waitpid(s_module_pid, NULL, WNOHANG);
        if (got == 0 || (got < 0 && errno != ECHILD)) return -EBUSY;
        s_module_pid = -1;
    }
    int pfd[2] = { -1, -1 };
    if (pipe(pfd) != 0) return -errno;
    pid_t pid = fork();
    if (pid < 0) {
        int err = errno;
        close(pfd[0]);
        close(pfd[1]);
        return -err;
    }
    if (pid == 0) {
        close(pfd[0]);
        errno = 0;
        long rc = syscall(nr, a, b, c);
        int err = (rc == 0) ? 0 : (errno > 0 && errno < 256 ? errno : EIO);
        unsigned char byte = (unsigned char)err;
        ssize_t wr;
        do {
            wr = write(pfd[1], &byte, 1);
        } while (wr < 0 && errno == EINTR);
        close(pfd[1]);
        _exit(err);
    }
    close(pfd[1]);
    s_module_pid = pid;
    unsigned char res = 0;
    bool have_res = false;
    bool child_gone = false;
    for (int i = 0; i < 150; ++i) {
        if (!have_res && !child_gone) {
            struct pollfd p = { pfd[0], POLLIN, 0 };
            int pr = poll(&p, 1, 100);
            if (pr > 0) {
                ssize_t r = read(pfd[0], &res, 1);
                if (r == 1) {
                    have_res = true;
                } else if (r == 0 || (r < 0 && errno != EINTR && errno != EAGAIN)) {
                    child_gone = true;
                }
            } else if (pr < 0 && errno != EINTR) {
                child_gone = true;
            }
        }
        int st = 0;
        pid_t got = waitpid(pid, &st, WNOHANG);
        if (got == pid) {
            s_module_pid = -1;
            close(pfd[0]);
            if (have_res) return -(int)res;
            return WIFEXITED(st) ? -WEXITSTATUS(st) : -EIO;
        }
        if (got < 0 && errno == ECHILD) {
            /* im.elf reaped the child before waitpid(); trust the pipe result. */
            if (have_res) {
                s_module_pid = -1;
                close(pfd[0]);
                return -(int)res;
            }
            if (child_gone) {
                s_module_pid = -1;
                close(pfd[0]);
                return -EIO;
            }
            continue;
        }
        if (got < 0 && errno != EINTR) {
            int err = errno;
            close(pfd[0]);
            return -err;
        }
        if (have_res || child_gone) {
            usleep(10000);
        }
    }
    close(pfd[0]);
    if (have_res) {
        s_module_pid = -1;
        return -(int)res;
    }
    kill(pid, SIGKILL);
    /* A task in uninterruptible kernel sleep may not exit yet. Retain its
     * PID and refuse subsequent module/power operations until it is reaped. */
    zvp_logf("[airdrop] module syscall %ld timed out (pid=%d)", nr, (int)pid);
    return -ETIMEDOUT;
}

static int ad_gpio_set(uint32_t port, uint32_t pin, uint32_t val)
{
    fn_ad_ioctl_t fn_io = (fn_ad_ioctl_t)dlsym(RTLD_DEFAULT, "ioctl");
    if (!fn_io) return -ENOSYS;
    int fd = open("/dev/gpio", O_RDWR);
    if (fd < 0) return -errno;
    struct { uint32_t port, pin, val, ret; } req = { port, pin, val, 0u };
    int rc = fn_io(fd, AD_GPIO_IOCTL, &req);
    close(fd);
    return rc;
}

static void ad_upm_acquire(void)
{
    if (s_ad.upm_apo_disabled) return;
    fn_ad_upm_gen_id_t fn_gen = (fn_ad_upm_gen_id_t)dlsym(RTLD_DEFAULT, "_ZN10UpmWrapper10GenerateIdEjPj");
    fn_ad_upm_set_dis_apo_t fn_set = (fn_ad_upm_set_dis_apo_t)dlsym(RTLD_DEFAULT, "_ZN10UpmWrapper22SetDisableAutoPowerOffEj");
    if (!fn_gen || !fn_set) return;
    if (s_ad.upm_apo_id == 0u) {
        uint32_t id = 0u;
        if (fn_gen(0x13fu, &id) != 0 || id == 0u) return;
        s_ad.upm_apo_id = id;
    }
    if (fn_set(s_ad.upm_apo_id) == 0) {
        s_ad.upm_apo_disabled = true;
    }
}

static void ad_upm_release(bool defer)
{
    if (defer || s_ad.upm_apo_id == 0u) return;
    uint32_t id = s_ad.upm_apo_id;
    bool was = s_ad.upm_apo_disabled;
    s_ad.upm_apo_id = 0u;
    s_ad.upm_apo_disabled = false;
    fn_ad_upm_clr_dis_apo_t fn_clr = (fn_ad_upm_clr_dis_apo_t)dlsym(RTLD_DEFAULT, "_ZN10UpmWrapper24ClearDisableAutoPowerOffEj");
    fn_ad_upm_rel_id_t fn_rel = (fn_ad_upm_rel_id_t)dlsym(RTLD_DEFAULT, "_ZN10UpmWrapper9ReleaseIdEj");
    if (was && fn_clr) (void)fn_clr(id);
    if (fn_rel) (void)fn_rel(id);
}

static int ad_insmod_ko(const char *ko_path, const char *opts)
{
#if defined(SYS_init_module)
    int fd = open(ko_path, O_RDONLY);
    if (fd < 0) return -errno;
    off_t sz = lseek(fd, 0, SEEK_END);
    if (sz <= 0 || sz > 4 * 1024 * 1024) {
        close(fd);
        return -EINVAL;
    }
    lseek(fd, 0, SEEK_SET);
    void *buf = malloc((size_t)sz);
    if (!buf) {
        close(fd);
        return -ENOMEM;
    }
    size_t off = 0u;
    while (off < (size_t)sz) {
        ssize_t n = read(fd, (uint8_t *)buf + off, (size_t)sz - off);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            free(buf);
            close(fd);
            return -EIO;
        }
        off += (size_t)n;
    }
    close(fd);
    zvp_logf("[airdrop] loading %s", ko_path);
    int err = ad_module_call(SYS_init_module, (unsigned long)buf,
                             (unsigned long)sz, (unsigned long)(opts ? opts : ""));
    free(buf);
    if (err == -EEXIST) err = 0;
    zvp_logf("[airdrop] insmod %s -> %d", ko_path, err);
    return err;
#else
    (void)ko_path; (void)opts;
    return -ENOSYS;
#endif
}

static int ad_rmmod_retry(const char *mod, const char *sys_path)
{
#if defined(SYS_delete_module)
    for (int i = 0; i < 8; ++i) {
        /* Check an outstanding syscall even if sysfs has already vanished. */
        if (s_module_pid > 1) {
            pid_t got = waitpid(s_module_pid, NULL, WNOHANG);
            if (got == 0 || (got < 0 && errno != ECHILD)) return -EBUSY;
            s_module_pid = -1;
        }
        if (access(sys_path, F_OK) != 0) return 0;
        zvp_logf("[airdrop] unloading %s", mod);
        int rc = ad_module_call(SYS_delete_module, (unsigned long)mod, O_NONBLOCK, 0);
        if (rc == 0 || rc == -ENOENT) return 0;
        if (rc != -EAGAIN && rc != -EBUSY) return rc;
        usleep(100000);
    }
    return -EBUSY;
#else
    (void)mod; (void)sys_path;
    return -ENOSYS;
#endif
}

static void ad_kill_pid(pid_t *ppid)
{
    if (!ppid || *ppid <= 1) return;
    pid_t p = *ppid;
    *ppid = -1;
    kill(p, SIGTERM);
    for (int i = 0; i < 10; ++i) {
        int st = 0;
        pid_t got = waitpid(p, &st, WNOHANG);
        if (got == p || (got < 0 && errno == ECHILD)) return;
        usleep(50000);
    }
    kill(p, SIGKILL);
    (void)waitpid(p, NULL, WNOHANG);
}

static char ad_find_sd_drive_char(void)
{
    uint32_t drv = zvp_hal_get_mount_drives();
    /* When SD card is inserted (drives=0x3), A: holds DCIM on ZV-E10; fallback B:..Z: */
    if (drv & 0x01u) return 'A';
    if (drv & 0x02u) return 'B';
    for (uint32_t d = 2u; d < 26u; ++d) {
        if (drv & (1u << d)) return (char)('A' + d);
    }
    return 0;
}

static int ad_copy_posix_to_sd(const char *src_posix, const char *sd_dir, const char *sd_path)
{
    int fd = open(src_posix, O_RDONLY);
    if (fd < 0) return -errno;
    off_t sz = lseek(fd, 0, SEEK_END);
    if (sz <= 0 || sz > 2 * 1024 * 1024) {
        close(fd);
        return -EINVAL;
    }
    lseek(fd, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    if (!buf) {
        close(fd);
        return -ENOMEM;
    }
    size_t off = 0u;
    while (off < (size_t)sz) {
        ssize_t n = read(fd, buf + off, (size_t)sz - off);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            free(buf);
            close(fd);
            return -EIO;
        }
        off += (size_t)n;
    }
    close(fd);
    int rc = zvp_hal_write_sd_file(sd_dir, sd_path, buf, (size_t)sz);
    free(buf);
    return rc;
}

static int ad_copy_sd_to_posix(const char *sd_path, const char *dst_posix, bool make_exec)
{
    uint8_t *buf = (uint8_t *)malloc(1024u * 1024u);
    if (!buf) return -ENOMEM;
    size_t len = 0u;
    int rc = zvp_hal_read_sd_file(sd_path, buf, 1024u * 1024u, &len);
    if (rc != 0 || len == 0u) {
        free(buf);
        return rc ? rc : -ENOENT;
    }
    int fd = open(dst_posix, O_WRONLY | O_CREAT | O_TRUNC, make_exec ? 0755 : 0644);
    if (fd < 0) {
        int e = -errno;
        free(buf);
        return e;
    }
    size_t off = 0u;
    while (off < len) {
        ssize_t w = write(fd, buf + off, len - off);
        if (w <= 0) {
            if (w < 0 && errno == EINTR) continue;
            close(fd);
            free(buf);
            return -EIO;
        }
        off += (size_t)w;
    }
    close(fd);
    if (make_exec) (void)chmod(dst_posix, 0755);
    free(buf);
    return 0;
}

/* One-time helper: if USB staged files in /tmp/zve10_ad_tosd/.ready, persist them to SD /ZVP/AIRDROP/ */
static volatile bool s_sync_busy = false;

static void *ad_sd_sync_worker(void *arg)
{
    (void)arg;
    char drv = ad_find_sd_drive_char();
    if (!drv) {
        zvp_logf("[airdrop] sd_sync: no SD drive mounted");
        s_sync_busy = false;
        return NULL;
    }
    char dir_zvp[32], dir_ad[48];
    snprintf(dir_zvp, sizeof(dir_zvp), "%c:/ZVP", drv);
    snprintf(dir_ad, sizeof(dir_ad), "%c:/ZVP/AIRDROP", drv);
    (void)zvp_hal_fsys_mkdir(dir_zvp);
    (void)zvp_hal_fsys_mkdir(dir_ad);

    int ok_cnt = 0;
    for (int i = 0; i < 4; ++i) {
        char src[96], dst[96];
        snprintf(src, sizeof(src), "%s/%s", AD_SYNC_DIR, k_ad_ram_files[i]);
        snprintf(dst, sizeof(dst), "%s/%s", dir_ad, k_ad_sd_files[i]);
        if (access(src, R_OK) != 0) continue;
        int rc = ad_copy_posix_to_sd(src, dir_ad, dst);
        zvp_logf("[airdrop] sd_sync %s -> %s rc=%d", src, dst, rc);
        if (rc == 0) {
            ok_cnt++;
            (void)unlink(src);
        }
    }
    (void)unlink(AD_SYNC_READY);
    int fd = open(AD_SYNC_DONE, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        char msg[64];
        int n = snprintf(msg, sizeof(msg), "SYNC_OK drv=%c count=%d\n", drv, ok_cnt);
        if (n > 0) (void)write(fd, msg, (size_t)n);
        close(fd);
    }
    s_sync_busy = false;
    return NULL;
}

void zvp_airdrop_poll_sd_sync(void)
{
    if (s_sync_busy) return;
    if (access(AD_SYNC_READY, F_OK) != 0) return;
    s_sync_busy = true;
    fn_ad_pt_create_t fn_cr = (fn_ad_pt_create_t)dlsym(RTLD_DEFAULT, "pthread_create");
    fn_ad_pt_detach_t fn_det = (fn_ad_pt_detach_t)dlsym(RTLD_DEFAULT, "pthread_detach");
    if (fn_cr) {
        pthread_t tid;
        if (fn_cr(&tid, NULL, ad_sd_sync_worker, NULL) == 0) {
            if (fn_det) (void)fn_det(tid);
            return;
        }
    }
    (void)ad_sd_sync_worker(NULL);
}

static int ad_ensure_assets_in_ram(void)
{
    (void)mkdir(AD_RUN_DIR, 0755);
    /* ALWAYS refresh from SD once per camera boot so stale /tmp binaries never persist! */
    if (s_ram_synced) {
        bool all_present = true;
        for (int i = 0; i < 4; ++i) {
            char p[96];
            snprintf(p, sizeof(p), "%s/%s", AD_RUN_DIR, k_ad_ram_files[i]);
            if (access(p, k_ad_exec[i] ? X_OK : R_OK) != 0) {
                all_present = false;
                break;
            }
        }
        if (all_present) return 0;
    }

    char drv = ad_find_sd_drive_char();
    if (!drv) {
        ad_set_status(ZVP_AD_ERR, 0, "No SD card mounted");
        return -ENODEV;
    }
    ad_set_status(ZVP_AD_STARTING, 0, "Loading AirDrop from SD...");
    for (int i = 0; i < 4; ++i) {
        char dst[96], src[96];
        snprintf(dst, sizeof(dst), "%s/%s", AD_RUN_DIR, k_ad_ram_files[i]);
        snprintf(src, sizeof(src), "%c:/ZVP/AIRDROP/%s", drv, k_ad_sd_files[i]);
        int rc = ad_copy_sd_to_posix(src, dst, k_ad_exec[i] != 0u);
        if (rc != 0) {
            snprintf(src, sizeof(src), "%c:/ZVP/AIRDROP/%s", (drv == 'A') ? 'B' : 'A', k_ad_sd_files[i]);
            rc = ad_copy_sd_to_posix(src, dst, k_ad_exec[i] != 0u);
        }
        if (rc != 0) {
            /* If SD copy failed but an existing RAM copy is valid, allow fallback */
            if (access(dst, k_ad_exec[i] ? X_OK : R_OK) == 0) continue;
            zvp_logf("[airdrop] missing %s (rc=%d)", src, rc);
            char emsg[80];
            snprintf(emsg, sizeof(emsg), "Missing SD /ZVP/AIRDROP/%s", k_ad_sd_files[i]);
            ad_set_status(ZVP_AD_ERR, 0, emsg);
            return rc;
        }
    }
    s_ram_synced = true;
    return 0;
}

static int ad_bringup_nexmon_and_owl(zvp_runtime_t *rt)
{
    if (ad_cancelled()) return -ECANCELED;
    /* Stop normal Wireless Share first so bcmdhd doesn't collide */
    if (rt && (rt->share.state != ZVP_SHARE_OFF || rt->share.desired_enabled)) {
        ad_set_status(ZVP_AD_STARTING, 0, "Stopping Wi-Fi Share...");
        (void)zvp_share_set_enabled(&rt->share, false);
        for (int i = 0; i < 40 && rt->share.state != ZVP_SHARE_OFF; ++i) {
            if (ad_cancelled()) return -ECANCELED;
            usleep(100000);
        }
        if (rt->share.state != ZVP_SHARE_OFF) {
            ad_set_status(ZVP_AD_ERR, 0, "Wi-Fi Share did not stop");
            return -EBUSY;
        }
    }

    /* If awdl0 is already up and owl_pid is alive, reuse directly! */
    if (access("/sys/class/net/awdl0", F_OK) == 0 && s_ad.owl_pid > 1 && kill(s_ad.owl_pid, 0) == 0) {
        s_ad.stack_up = true;
        return 0;
    }

    ad_kill_pid(&s_ad.owl_pid);
    ad_set_status(ZVP_AD_STARTING, 0, "Starting Nexmon Wi-Fi...");

    /* Clean unload + full Sony BCM4339 PMIC/SDIO power cycle */
    int urc = ad_rmmod_retry("bcmdhd", "/sys/module/bcmdhd");
    if (urc == 0) urc = ad_rmmod_retry("mmcioWrapper", "/sys/module/mmcioWrapper");
    if (urc == 0) urc = ad_rmmod_retry("mmc_core", "/sys/module/mmc_core");
    if (urc != 0) {
        zvp_logf("[airdrop] refusing Wi-Fi power cycle: unload rc=%d", urc);
        ad_set_status(ZVP_AD_ERR, 0, "Wi-Fi driver busy; restart camera");
        return urc;
    }
    if (ad_cancelled()) return -ECANCELED;

    fn_ad_port_stop_bcm_t  fn_pstop = (fn_ad_port_stop_bcm_t)dlsym(RTLD_DEFAULT, "_Z25setPortToStopWlan_bcm4339v");
    fn_ad_port_start_bcm_t fn_port  = (fn_ad_port_start_bcm_t)dlsym(RTLD_DEFAULT, "_Z26setPortToStartWlan_bcm4339v");
    fn_ad_init_wlan_t      fn_init  = (fn_ad_init_wlan_t)dlsym(RTLD_DEFAULT, "_Z14initializeWlanv");

    if (fn_pstop) {
        zvp_logf("[airdrop] Sony WLAN power off");
        (void)fn_pstop();
    } else {
        (void)ad_gpio_set(9u, 18u, 17u);
    }
    usleep(150000);

    int prc = -ENOSYS;
    if (fn_port) {
        zvp_logf("[airdrop] Sony WLAN power on");
        prc = fn_port();
        zvp_logf("[airdrop] setPortToStartWlan_bcm4339 rc=%d", prc);
        if (prc != 0 && fn_init) {
            int irc = fn_init();
            prc = fn_port();
            zvp_logf("[airdrop] retry after initializeWlan(%d) -> port rc=%d", irc, prc);
        }
    }
    if (prc != 0) {
        (void)ad_gpio_set(9u, 18u, 9u);
    }
    usleep(150000);

    int l1 = ad_insmod_ko("/usr/kmod/compat.ko", "");
    int l2 = l1 ? l1 : ad_insmod_ko("/usr/kmod/cfg80211.ko", "ieee80211_regdom=US");
    int l3 = l2 ? l2 : ad_insmod_ko("/usr/kmod/mmc_core.ko", "");
    int l4 = l3 ? l3 : ad_insmod_ko("/usr/kmod/mmcioWrapper.ko", "");

    const char *bcmdhd_opts =
        "firmware_path=" AD_RUN_DIR "/bcm4339_nexmon.bin "
        "nvram_path=" AD_NVRAM_PATH " disable_proptx=1";
    int rc = l4 ? l4 : ad_insmod_ko("/usr/kmod/bcmdhd.ko", bcmdhd_opts);
    zvp_logf("[airdrop] kmods rc=(%d,%d,%d,%d,%d)", l1, l2, l3, l4, rc);
    if (rc != 0) {
        char emsg[80];
        snprintf(emsg, sizeof(emsg), "Nexmon bcmdhd failed (rc=%d p=%d m=%d)", rc, prc, l4);
        ad_set_status(ZVP_AD_ERR, 0, emsg);
        return rc;
    }

    /* Wait up to 3s for wlan0 to register (poll fast at 30ms!) */
    bool wlan_ok = false;
    for (int i = 0; i < 100; ++i) {
        if (ad_cancelled()) return -ECANCELED;
        if (access("/sys/class/net/wlan0", F_OK) == 0) {
            wlan_ok = true;
            break;
        }
        usleep(30000);
    }
    if (!wlan_ok) {
        ad_set_status(ZVP_AD_ERR, 0, "wlan0 did not appear");
        return -ETIMEDOUT;
    }

    /* Launch owl.elf directly (WITHOUT -N): owl_netutils_zve10 configures country US,
     * mpc 0, up, PM 0, allmulti 1, monitor 2, chanspec 149 in <5ms via direct ioctls! */
    ad_set_status(ZVP_AD_STARTING, 0, "Starting AWDL...");
    (void)unlink(AD_RUN_DIR "/owl_peers");
    (void)unlink(AD_RUN_DIR "/owl_stat");
    (void)unlink(AD_RUN_DIR "/owl_live.log");

    pid_t pid = fork();
    if (pid < 0) {
        ad_set_status(ZVP_AD_ERR, 0, "OWL fork failed");
        return -errno;
    }
    if (pid == 0) {
        int fd = open(AD_RUN_DIR "/owl_ui.log", O_WRONLY | O_CREAT | O_TRUNC, 0644);
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) { dup2(dn, 0); if (dn > 2) close(dn); }
        if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); if (fd > 2) close(fd); }
        const char *const argv[] = {
            AD_RUN_DIR "/owl.elf", "-i", "wlan0", "-c", "149", "-f", NULL
        };
        execv(argv[0], (char *const *)argv);
        _exit(127);
    }
    s_ad.owl_pid = pid;

    /* Wait up to 3s for awdl0 (poll fast at 30ms!) */
    bool awdl_ok = false;
    for (int i = 0; i < 100; ++i) {
        if (ad_cancelled()) return -ECANCELED;
        if (access("/sys/class/net/awdl0", F_OK) == 0) {
            awdl_ok = true;
            break;
        }
        usleep(30000);
    }
    if (!awdl_ok) {
        ad_kill_pid(&s_ad.owl_pid);
        ad_set_status(ZVP_AD_ERR, 0, "awdl0 failed to start");
        return -ETIMEDOUT;
    }
    s_ad.stack_up = true;
    return 0;
}

static void ad_pulse_ble_async(void)
{
    /* Only reap children owned by AirDrop, never another im.elf subsystem. */
    pthread_mutex_lock(&s_ad.lock);
    if (s_ad.cancel_req || (s_ad.ble_pid > 1 &&
        waitpid(s_ad.ble_pid, NULL, WNOHANG) == 0)) {
        pthread_mutex_unlock(&s_ad.lock);
        return;
    }
    pid_t pid = fork();
    if (pid == 0) {
        int fd = open(AD_RUN_DIR "/ble_ui.log", O_WRONLY | O_CREAT | O_TRUNC, 0644);
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) { dup2(dn, 0); if (dn > 2) close(dn); }
        if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); if (fd > 2) close(fd); }
        const char *const argv[] = {
            AD_RUN_DIR "/zve10_ad_probe.elf", "ble-fast", "9", "17", "7", "16", "1", NULL
        };
        execv(argv[0], (char *const *)argv);
        _exit(127);
    }
    s_ad.ble_pid = pid;
    pthread_mutex_unlock(&s_ad.lock);
}

static void ad_add_or_update_peer(const char *ipv6, uint16_t port, const char *name)
{
    pthread_mutex_lock(&s_ad.lock);
    for (uint32_t i = 0u; i < s_ad.peer_count; ++i) {
        if (strcmp(s_ad.peers[i].ipv6, ipv6) == 0) {
            s_ad.peers[i].port = port;
            snprintf(s_ad.peers[i].name, sizeof(s_ad.peers[i].name), "%s", name);
            if (s_ad.scanning && !s_ad.sending) {
                snprintf(s_ad.status_text, sizeof(s_ad.status_text),
                         "Live: %u device(s) - Tap to send", (unsigned)s_ad.peer_count);
            }
            pthread_mutex_unlock(&s_ad.lock);
            return;
        }
    }
    if (s_ad.peer_count < ZVP_AD_MAX_PEERS) {
        zvp_ad_peer_t *p = &s_ad.peers[s_ad.peer_count++];
        snprintf(p->ipv6, sizeof(p->ipv6), "%s", ipv6);
        p->port = port;
        snprintf(p->name, sizeof(p->name), "%s", name);
        p->selected = true;
        if (s_ad.scanning && !s_ad.sending) {
            snprintf(s_ad.status_text, sizeof(s_ad.status_text),
                     "Live: %u device(s) - Tap to send", (unsigned)s_ad.peer_count);
        }
    }
    pthread_mutex_unlock(&s_ad.lock);
}

static void ad_parse_scan_line(const char *line)
{
    if (strncmp(line, "AD_PEER\t", 8) != 0) return;
    const char *p1 = line + 8;
    const char *t1 = strchr(p1, '\t');
    if (!t1) return;
    const char *p2 = t1 + 1;
    const char *t2 = strchr(p2, '\t');
    if (!t2) return;
    const char *p3 = t2 + 1;

    char ipv6[48];
    size_t l1 = (size_t)(t1 - p1);
    if (l1 == 0u || l1 >= sizeof(ipv6)) return;
    memcpy(ipv6, p1, l1);
    ipv6[l1] = '\0';

    uint16_t port = (uint16_t)atoi(p2);
    if (port == 0u) return;

    char name[64];
    snprintf(name, sizeof(name), "%s", p3);
    char *nl = strpbrk(name, "\r\n");
    if (nl) *nl = '\0';
    if (!name[0]) snprintf(name, sizeof(name), "%s", ipv6);

    ad_add_or_update_peer(ipv6, port, name);
    zvp_logf("[airdrop] peer found: '%s' [%s]:%u", name, ipv6, (unsigned)port);
}

static void *ad_scan_worker(void *arg)
{
    zvp_runtime_t *rt = (zvp_runtime_t *)arg;
    pthread_mutex_lock(&s_stack_lock);
    ad_upm_acquire();

    if (ad_cancelled() || ad_ensure_assets_in_ram() != 0) {
        pthread_mutex_unlock(&s_stack_lock);
        pthread_mutex_lock(&s_ad.lock);
        s_ad.starting = false;
        s_ad.scanning = false;
        pthread_mutex_unlock(&s_ad.lock);
        return NULL;
    }

    zvp_airdrop_refresh_photos(rt);

    if (ad_bringup_nexmon_and_owl(rt) != 0) {
        pthread_mutex_unlock(&s_stack_lock);
        pthread_mutex_lock(&s_ad.lock);
        s_ad.starting = false;
        s_ad.scanning = false;
        pthread_mutex_unlock(&s_ad.lock);
        return NULL;
    }
    pthread_mutex_unlock(&s_stack_lock);

    pthread_mutex_lock(&s_ad.lock);
    if (s_ad.cancel_req || s_ad.stop_scan_req) {
        s_ad.starting = false;
        s_ad.scanning = false;
        pthread_mutex_unlock(&s_ad.lock);
        return NULL;
    }
    s_ad.starting = false;
    s_ad.scanning = true;
    s_ad.state = ZVP_AD_SCANNING;
    if (s_ad.peer_count > 0u) {
        snprintf(s_ad.status_text, sizeof(s_ad.status_text),
                 "Live: %u device(s) - Tap to send", (unsigned)s_ad.peer_count);
    } else {
        snprintf(s_ad.status_text, sizeof(s_ad.status_text), "Live scanning Apple devices...");
    }
    pthread_mutex_unlock(&s_ad.lock);

    /* Fire BLE Continuity 0x05 immediately while starting continuous realtime scanner (scan 0) */
    ad_pulse_ble_async();

    int pfd[2];
    if (pipe2(pfd, O_CLOEXEC) == 0) {
        pid_t pid = fork();
        if (pid == 0) {
            close(pfd[0]);
            dup2(pfd[1], 1);
            dup2(pfd[1], 2);
            close(pfd[1]);
            const char *const argv[] = {
                AD_RUN_DIR "/zve10_airdrop.elf", "scan", "0", NULL
            };
            execv(argv[0], (char *const *)argv);
            _exit(127);
        } else if (pid > 0) {
            close(pfd[1]);
            pthread_mutex_lock(&s_ad.lock);
            s_ad.scan_pid = pid;
            pthread_mutex_unlock(&s_ad.lock);

            FILE *fp = fdopen(pfd[0], "r");
            if (fp) {
                char line[256];
                while (!s_ad.cancel_req && !s_ad.stop_scan_req && fgets(line, sizeof(line), fp)) {
                    ad_parse_scan_line(line);
                }
                fclose(fp);
            } else {
                close(pfd[0]);
            }
            pthread_mutex_lock(&s_ad.lock);
            pid_t sp = s_ad.scan_pid;
            s_ad.scan_pid = -1;
            pthread_mutex_unlock(&s_ad.lock);
            if (sp > 1) ad_kill_pid(&sp);
        } else {
            close(pfd[0]);
            close(pfd[1]);
        }
    }

    pthread_mutex_lock(&s_ad.lock);
    s_ad.scanning = false;
    if (!s_ad.cancel_req && !s_ad.sending) {
        s_ad.state = ZVP_AD_READY;
        if (s_ad.peer_count > 0u) {
            snprintf(s_ad.status_text, sizeof(s_ad.status_text),
                     "Ready: %u device(s) - Tap to send", (unsigned)s_ad.peer_count);
        } else {
            snprintf(s_ad.status_text, sizeof(s_ad.status_text),
                     "Enable AirDrop Everyone & tap Scan");
        }
    }
    pthread_mutex_unlock(&s_ad.lock);
    return NULL;
}

typedef struct ad_send_args {
    zvp_runtime_t *rt;
    zvp_ad_peer_t  targets[ZVP_AD_MAX_PEERS];
    uint32_t       target_count;
    zvp_ad_photo_t photo;
} ad_send_args_t;

typedef struct ad_feeder_args {
    zvp_runtime_t *rt;
    char           sd_path[96];
    uint64_t       fsize;
    int            pipe_wfd;
} ad_feeder_args_t;

static void *ad_sd_feeder_worker(void *arg)
{
    ad_feeder_args_t *fa = (ad_feeder_args_t *)arg;
    /* A declined/cancelled upload closes the child's stdin. Do not let a
     * pipe write terminate the camera's im.elf with SIGPIPE. This mask belongs
     * only to the short-lived feeder thread and disappears when it exits. */
    sigset_t blocked;
    sigemptyset(&blocked);
    sigaddset(&blocked, SIGPIPE);
    fn_ad_pt_sigmask_t fn_mask = (fn_ad_pt_sigmask_t)dlsym(RTLD_DEFAULT, "pthread_sigmask");
    if (!fn_mask || fn_mask(SIG_BLOCK, &blocked, NULL) != 0) {
        close(fa->pipe_wfd);
        free(fa);
        return NULL;
    }
    int fh = -1;
    if (fa->rt && fa->rt->share.ops.open_ro && fa->rt->share.ops.read_ro && fa->rt->share.ops.close_ro &&
        fa->rt->share.ops.open_ro(fa->sd_path, &fh) == 0 && fh >= 0) {
        uint8_t *buf = (uint8_t *)malloc(131072u);
        if (buf) {
            uint64_t sent = 0u;
            while (sent < fa->fsize && !ad_cancelled()) {
                uint32_t want = (fa->fsize - sent > 131072u) ? 131072u : (uint32_t)(fa->fsize - sent);
                int r = fa->rt->share.ops.read_ro(fh, buf, want);
                if (r <= 0) break;
                int off = 0;
                while (off < r) {
                    ssize_t w = write(fa->pipe_wfd, buf + off, (size_t)(r - off));
                    if (w < 0 && errno == EINTR) continue;
                    if (w <= 0) { sent = fa->fsize; break; }
                    off += (int)w;
                }
                sent += (uint64_t)r;
            }
            free(buf);
        }
        (void)fa->rt->share.ops.close_ro(fh);
    }
    close(fa->pipe_wfd);
    free(fa);
    return NULL;
}

static int ad_send_one_target(zvp_runtime_t *rt, const zvp_ad_peer_t *peer,
                              const zvp_ad_photo_t *photo,
                              uint32_t idx, uint32_t total,
                              unsigned long *out_avg_kbps, bool *out_declined)
{
    char pfx[16] = { 0 };
    if (total > 1u) {
        snprintf(pfx, sizeof(pfx), "[%u/%u] ", (unsigned)(idx + 1u), (unsigned)total);
    }
    char msg[ZVP_AD_STATUS_LEN];
    snprintf(msg, sizeof(msg), "%sConnecting to %s...", pfx, peer->name);
    ad_set_status(ZVP_AD_SENDING, 0, msg);

    int in_pipe[2] = { -1, -1 };
    int out_pipe[2] = { -1, -1 };
    if (pipe2(in_pipe, O_CLOEXEC) != 0 || pipe2(out_pipe, O_CLOEXEC) != 0) {
        if (in_pipe[0] >= 0) { close(in_pipe[0]); close(in_pipe[1]); }
        if (out_pipe[0] >= 0) { close(out_pipe[0]); close(out_pipe[1]); }
        return -EIO;
    }

    char port_s[16], size_s[32];
    snprintf(port_s, sizeof(port_s), "%u", (unsigned)peer->port);
    snprintf(size_s, sizeof(size_s), "%llu", (unsigned long long)photo->size_bytes);

    pid_t pid = fork();
    if (pid == 0) {
        close(in_pipe[1]);
        close(out_pipe[0]);
        dup2(in_pipe[0], 0);
        dup2(out_pipe[1], 1);
        dup2(out_pipe[1], 2);
        close(in_pipe[0]);
        close(out_pipe[1]);
        const char *const argv[] = {
            AD_RUN_DIR "/zve10_airdrop.elf",
            "direct-pipe",
            peer->ipv6,
            port_s,
            photo->name,
            size_s,
            NULL
        };
        execv(argv[0], (char *const *)argv);
        _exit(127);
    }

    if (pid < 0) {
        close(in_pipe[0]); close(in_pipe[1]);
        close(out_pipe[0]); close(out_pipe[1]);
        return -errno;
    }

    close(in_pipe[0]);
    close(out_pipe[1]);
    pthread_mutex_lock(&s_ad.lock);
    s_ad.send_pid = pid;
    pthread_mutex_unlock(&s_ad.lock);

    /* Spawn feeder thread to stream SD card JPEG -> child stdin (zero /tmp RAM!) */
    ad_feeder_args_t *fa = (ad_feeder_args_t *)calloc(1u, sizeof(*fa));
    if (fa) {
        fa->rt = rt;
        snprintf(fa->sd_path, sizeof(fa->sd_path), "%s", photo->path);
        fa->fsize = photo->size_bytes;
        fa->pipe_wfd = in_pipe[1];
        fn_ad_pt_create_t fn_cr = (fn_ad_pt_create_t)dlsym(RTLD_DEFAULT, "pthread_create");
        fn_ad_pt_detach_t fn_det = (fn_ad_pt_detach_t)dlsym(RTLD_DEFAULT, "pthread_detach");
        pthread_t ftid;
        if (fn_cr && fn_cr(&ftid, NULL, ad_sd_feeder_worker, fa) == 0) {
            if (fn_det) (void)fn_det(ftid);
        } else {
            close(in_pipe[1]);
            free(fa);
        }
    } else {
        close(in_pipe[1]);
    }

    bool ok = false;
    bool declined = false;
    unsigned long avg_kbps = 0UL;
    FILE *fp = fdopen(out_pipe[0], "r");
    if (fp) {
        char line[256];
        while (!s_ad.cancel_req && fgets(line, sizeof(line), fp)) {
            if (strncmp(line, "AD_STATE:ASKING", 15) == 0) {
                snprintf(msg, sizeof(msg), "%sTap Accept on %s!", pfx, peer->name);
                ad_set_status(ZVP_AD_SENDING, 0, msg);
            } else if (strncmp(line, "AD_STATE:UPLOADING", 18) == 0) {
                snprintf(msg, sizeof(msg), "%sSending %s (0%%)...", pfx, photo->name);
                ad_set_status(ZVP_AD_SENDING, 0, msg);
            } else if (strncmp(line, "AD_PROGRESS:", 12) == 0) {
                int pct = atoi(line + 12);
                const char *colon = strchr(line + 12, ':');
                int kbps_i = colon ? atoi(colon + 1) : 0;
                unsigned long kbps = (kbps_i > 0) ? (unsigned long)kbps_i : 0UL;
                if (kbps >= 1024UL) {
                    snprintf(msg, sizeof(msg), "%sSending %d%% (%lu.%lu MB/s)",
                             pfx, pct, kbps / 1024UL, ((kbps % 1024UL) * 10UL) / 1024UL);
                } else if (kbps > 0UL) {
                    snprintf(msg, sizeof(msg), "%sSending %d%% (%lu KB/s)", pfx, pct, kbps);
                } else {
                    snprintf(msg, sizeof(msg), "%sSending %d%%...", pfx, pct);
                }
                ad_set_status(ZVP_AD_SENDING, pct, msg);
            } else if (strncmp(line, "AD_STATE:OK", 11) == 0) {
                ok = true;
                if (line[11] == ':') {
                    int v = atoi(line + 12);
                    if (v > 0) avg_kbps = (unsigned long)v;
                }
            } else if (strncmp(line, "AD_STATE:DECLINED", 17) == 0) {
                declined = true;
            }
        }
        fclose(fp);
    } else {
        close(out_pipe[0]);
    }

    if (s_ad.cancel_req) {
        ad_kill_pid(&s_ad.send_pid);
        return -ECANCELED;
    }
    int st = 0;
    (void)waitpid(pid, &st, 0);
    pthread_mutex_lock(&s_ad.lock);
    s_ad.send_pid = -1;
    pthread_mutex_unlock(&s_ad.lock);
    if (out_avg_kbps) *out_avg_kbps = avg_kbps;
    if (out_declined) *out_declined = declined;
    return (ok || (WIFEXITED(st) && WEXITSTATUS(st) == 0)) ? 0 : -EIO;
}

static void *ad_send_worker(void *arg)
{
    ad_send_args_t *sa = (ad_send_args_t *)arg;
    char msg[ZVP_AD_STATUS_LEN];
    uint32_t ok_cnt = 0u;
    bool last_declined = false;
    unsigned long last_kbps = 0UL;

    for (uint32_t i = 0u; i < sa->target_count && !s_ad.cancel_req; ++i) {
        unsigned long kbps = 0UL;
        bool dec = false;
        int rc = ad_send_one_target(sa->rt, &sa->targets[i], &sa->photo,
                                    i, sa->target_count, &kbps, &dec);
        if (rc == 0) {
            ok_cnt++;
            last_kbps = kbps;
        } else {
            last_declined = dec;
        }
    }

    if (!s_ad.cancel_req) {
        if (sa->target_count == 1u) {
            if (ok_cnt == 1u) {
                if (last_kbps >= 1024UL) {
                    snprintf(msg, sizeof(msg), "Sent %s (%lu.%lu MB/s)!",
                             sa->photo.name, last_kbps / 1024UL, ((last_kbps % 1024UL) * 10UL) / 1024UL);
                } else if (last_kbps > 0UL) {
                    snprintf(msg, sizeof(msg), "Sent %s (%lu KB/s)!", sa->photo.name, last_kbps);
                } else {
                    snprintf(msg, sizeof(msg), "Sent %s to %s!", sa->photo.name, sa->targets[0].name);
                }
                ad_set_status(ZVP_AD_OK, 100, msg);
            } else if (last_declined) {
                snprintf(msg, sizeof(msg), "Declined by %s", sa->targets[0].name);
                ad_set_status(ZVP_AD_ERR, 0, msg);
            } else {
                snprintf(msg, sizeof(msg), "Send failed - tap Scan and retry");
                ad_set_status(ZVP_AD_ERR, 0, msg);
            }
        } else {
            if (ok_cnt == sa->target_count) {
                snprintf(msg, sizeof(msg), "Sent to ALL %u/%u devices!",
                         (unsigned)ok_cnt, (unsigned)sa->target_count);
                ad_set_status(ZVP_AD_OK, 100, msg);
            } else if (ok_cnt > 0u) {
                snprintf(msg, sizeof(msg), "Sent to %u/%u devices",
                         (unsigned)ok_cnt, (unsigned)sa->target_count);
                ad_set_status(ZVP_AD_OK, 100, msg);
            } else {
                snprintf(msg, sizeof(msg), "Multi-send failed (0/%u)", (unsigned)sa->target_count);
                ad_set_status(ZVP_AD_ERR, 0, msg);
            }
        }
    }

    pthread_mutex_lock(&s_ad.lock);
    s_ad.sending = false;
    pthread_mutex_unlock(&s_ad.lock);
    free(sa);
    return NULL;
}

static int ad_spawn_detached(void *(*fn)(void *), void *arg)
{
    fn_ad_pt_create_t fn_cr = (fn_ad_pt_create_t)dlsym(RTLD_DEFAULT, "pthread_create");
    fn_ad_pt_detach_t fn_det = (fn_ad_pt_detach_t)dlsym(RTLD_DEFAULT, "pthread_detach");
    fn_ad_pt_attr_init_t fn_ai = (fn_ad_pt_attr_init_t)dlsym(RTLD_DEFAULT, "pthread_attr_init");
    fn_ad_pt_attr_setstack_t fn_as = (fn_ad_pt_attr_setstack_t)dlsym(RTLD_DEFAULT, "pthread_attr_setstacksize");
    fn_ad_pt_attr_destroy_t fn_ad = (fn_ad_pt_attr_destroy_t)dlsym(RTLD_DEFAULT, "pthread_attr_destroy");
    if (!fn_cr) return -ENOSYS;
    pthread_t tid;
    pthread_attr_t attr;
    bool ua = (fn_ai && fn_as && fn_ai(&attr) == 0);
    if (ua) (void)fn_as(&attr, 192u * 1024u);
    int rc = fn_cr(&tid, ua ? &attr : NULL, fn, arg);
    if (ua && fn_ad) (void)fn_ad(&attr);
    if (rc != 0) return -rc;
    if (fn_det) (void)fn_det(tid);
    return 0;
}

#else /* ZVP_HOST_TEST */
void zvp_airdrop_poll_sd_sync(void) {}
#endif

static int photo_cmp_newest(const void *a, const void *b)
{
    const zvp_ad_photo_t *pa = (const zvp_ad_photo_t *)a;
    const zvp_ad_photo_t *pb = (const zvp_ad_photo_t *)b;
    /* Descending path order puts newest DCIM folder & highest DSC number first */
    return strcmp(pb->path, pa->path);
}

void zvp_airdrop_refresh_photos(struct zvp_runtime *rt)
{
    if (!rt || !rt->share.ops.scan_dcim) return;
    zvp_share_media_vec_t vec;
    memset(&vec, 0, sizeof(vec));
    if (rt->share.ops.scan_dcim(&vec, 2048u) != 0) {
        zvp_share_media_vec_free(&vec);
        return;
    }

    zvp_ad_photo_t *arr = (zvp_ad_photo_t *)calloc(ZVP_AD_MAX_PHOTOS, sizeof(*arr));
    uint32_t cnt = 0u;
    if (arr) {
        for (uint32_t i = 0u; i < vec.count && cnt < ZVP_AD_MAX_PHOTOS; ++i) {
            if (vec.items[i].kind != ZVP_MEDIA_JPG || vec.items[i].size_bytes == 0u) continue;
            snprintf(arr[cnt].path, sizeof(arr[cnt].path), "%s", vec.items[i].path);
            snprintf(arr[cnt].name, sizeof(arr[cnt].name), "%s", vec.items[i].name);
            arr[cnt].size_bytes = vec.items[i].size_bytes;
            cnt++;
        }
        if (cnt > 1u) {
            qsort(arr, cnt, sizeof(*arr), photo_cmp_newest);
        }
    }
    zvp_share_media_vec_free(&vec);

    pthread_mutex_lock(&s_ad.lock);
    free(s_ad.photos);
    s_ad.photos = arr;
    s_ad.photo_count = cnt;
    if (s_ad.photo_index >= cnt) s_ad.photo_index = 0u;
    pthread_mutex_unlock(&s_ad.lock);
}

void zvp_airdrop_step_photo(int delta)
{
    pthread_mutex_lock(&s_ad.lock);
    if (s_ad.photo_count > 1u) {
        int32_t idx = (int32_t)s_ad.photo_index + delta;
        if (idx < 0) idx = (int32_t)s_ad.photo_count - 1;
        if (idx >= (int32_t)s_ad.photo_count) idx = 0;
        s_ad.photo_index = (uint32_t)idx;
    }
    pthread_mutex_unlock(&s_ad.lock);
}

int zvp_airdrop_start_scan(struct zvp_runtime *rt)
{
#if defined(ZVP_HOST_TEST)
    (void)rt;
    return 0;
#else
    pthread_mutex_lock(&s_ad.lock);
    if (s_ad.stopping || s_ad.starting || s_ad.sending) {
        pthread_mutex_unlock(&s_ad.lock);
        return -EBUSY;
    }
    if (s_ad.scanning) {
        /* Already live-scanning in realtime: fire an instant <10ms BLE wake-up pulse! */
        pthread_mutex_unlock(&s_ad.lock);
        ad_pulse_ble_async();
        return 0;
    }
    s_ad.starting = true;
    s_ad.cancel_req = false;
    s_ad.stop_scan_req = false;
    s_ad.state = ZVP_AD_STARTING;
    snprintf(s_ad.status_text, sizeof(s_ad.status_text), "Starting AirDrop...");
    pthread_mutex_unlock(&s_ad.lock);

    int rc = ad_spawn_detached(ad_scan_worker, rt);
    if (rc != 0) {
        pthread_mutex_lock(&s_ad.lock);
        s_ad.starting = false;
        s_ad.state = ZVP_AD_ERR;
        snprintf(s_ad.status_text, sizeof(s_ad.status_text), "Worker thread failed");
        pthread_mutex_unlock(&s_ad.lock);
    }
    return rc;
#endif
}

int zvp_airdrop_rescan(struct zvp_runtime *rt)
{
    return zvp_airdrop_start_scan(rt);
}

void zvp_airdrop_toggle_peer_select(uint32_t peer_idx)
{
    pthread_mutex_lock(&s_ad.lock);
    if (peer_idx < s_ad.peer_count) {
        s_ad.peers[peer_idx].selected = !s_ad.peers[peer_idx].selected;
    }
    pthread_mutex_unlock(&s_ad.lock);
}

#if !defined(ZVP_HOST_TEST)
static int ad_launch_send_args(ad_send_args_t *sa, pid_t scan_to_stop)
{
    if (scan_to_stop > 1) {
        kill(scan_to_stop, SIGTERM);
    }
    int rc = ad_spawn_detached(ad_send_worker, sa);
    if (rc != 0) {
        free(sa);
        pthread_mutex_lock(&s_ad.lock);
        s_ad.sending = false;
        s_ad.state = ZVP_AD_ERR;
        pthread_mutex_unlock(&s_ad.lock);
    }
    return rc;
}
#endif

int zvp_airdrop_send_to_peer(struct zvp_runtime *rt, uint32_t peer_idx)
{
#if defined(ZVP_HOST_TEST)
    (void)rt; (void)peer_idx;
    return 0;
#else
    pthread_mutex_lock(&s_ad.lock);
    if (s_ad.stopping || s_ad.starting || s_ad.sending) {
        pthread_mutex_unlock(&s_ad.lock);
        return -EBUSY;
    }
    if (peer_idx >= s_ad.peer_count) {
        pthread_mutex_unlock(&s_ad.lock);
        return -EINVAL;
    }
    if (!s_ad.photos || s_ad.photo_count == 0u) {
        snprintf(s_ad.status_text, sizeof(s_ad.status_text), "No JPG photo on SD card");
        s_ad.state = ZVP_AD_ERR;
        pthread_mutex_unlock(&s_ad.lock);
        return -ENOENT;
    }
    ad_send_args_t *sa = (ad_send_args_t *)calloc(1u, sizeof(*sa));
    if (!sa) {
        pthread_mutex_unlock(&s_ad.lock);
        return -ENOMEM;
    }
    sa->rt = rt;
    sa->targets[0] = s_ad.peers[peer_idx];
    sa->target_count = 1u;
    sa->photo = s_ad.photos[s_ad.photo_index];
    s_ad.stop_scan_req = true;
    pid_t sp = s_ad.scan_pid;
    s_ad.scan_pid = -1;
    s_ad.sending = true;
    s_ad.cancel_req = false;
    s_ad.state = ZVP_AD_SENDING;
    s_ad.progress_pct = 0;
    pthread_mutex_unlock(&s_ad.lock);
    return ad_launch_send_args(sa, sp);
#endif
}

int zvp_airdrop_send_to_selected(struct zvp_runtime *rt)
{
#if defined(ZVP_HOST_TEST)
    (void)rt;
    return 0;
#else
    pthread_mutex_lock(&s_ad.lock);
    if (s_ad.stopping || s_ad.starting || s_ad.sending) {
        pthread_mutex_unlock(&s_ad.lock);
        return -EBUSY;
    }
    if (!s_ad.photos || s_ad.photo_count == 0u) {
        snprintf(s_ad.status_text, sizeof(s_ad.status_text), "No JPG photo on SD card");
        s_ad.state = ZVP_AD_ERR;
        pthread_mutex_unlock(&s_ad.lock);
        return -ENOENT;
    }
    ad_send_args_t *sa = (ad_send_args_t *)calloc(1u, sizeof(*sa));
    if (!sa) {
        pthread_mutex_unlock(&s_ad.lock);
        return -ENOMEM;
    }
    sa->rt = rt;
    sa->photo = s_ad.photos[s_ad.photo_index];
    for (uint32_t i = 0u; i < s_ad.peer_count && sa->target_count < ZVP_AD_MAX_PEERS; ++i) {
        if (s_ad.peers[i].selected) {
            sa->targets[sa->target_count++] = s_ad.peers[i];
        }
    }
    if (sa->target_count == 0u) {
        free(sa);
        snprintf(s_ad.status_text, sizeof(s_ad.status_text), "Select at least 1 device");
        pthread_mutex_unlock(&s_ad.lock);
        return -EINVAL;
    }
    s_ad.stop_scan_req = true;
    pid_t sp = s_ad.scan_pid;
    s_ad.scan_pid = -1;
    s_ad.sending = true;
    s_ad.cancel_req = false;
    s_ad.state = ZVP_AD_SENDING;
    s_ad.progress_pct = 0;
    pthread_mutex_unlock(&s_ad.lock);
    return ad_launch_send_args(sa, sp);
#endif
}

#if !defined(ZVP_HOST_TEST)
static void *ad_stop_worker(void *arg)
{
    /* Start owns the stack until it has finished touching driver/power state.
     * Waiting here never blocks the LVGL/UI thread. */
    for (;;) {
        pthread_mutex_lock(&s_ad.lock);
        pid_t sp = s_ad.scan_pid, tp = s_ad.send_pid, bp = s_ad.ble_pid;
        s_ad.scan_pid = s_ad.send_pid = s_ad.ble_pid = -1;
        bool busy = s_ad.starting || s_ad.scanning || s_ad.sending;
        pthread_mutex_unlock(&s_ad.lock);
        ad_kill_pid(&sp);
        ad_kill_pid(&tp);
        ad_kill_pid(&bp);
        if (!busy) break;
        usleep(50000);
    }
    pthread_mutex_lock(&s_stack_lock);
    ad_kill_pid(&s_ad.owl_pid);
    if ((uintptr_t)arg != 0u) {
        /* Shutdown paths explicitly forbid fork. Leave driver/power teardown
         * to the system instead of starting module helpers during shutdown. */
        goto stopped;
    }
    (void)ad_gpio_set(9u, 17u, 17u);
    (void)ad_gpio_set(7u, 16u, 17u);
    int rc = ad_rmmod_retry("bcmdhd", "/sys/module/bcmdhd");
    if (rc == 0) rc = ad_rmmod_retry("mmcioWrapper", "/sys/module/mmcioWrapper");
    if (rc == 0) rc = ad_rmmod_retry("mmc_core", "/sys/module/mmc_core");
    if (rc == 0) {
        fn_ad_port_stop_bcm_t fn_pstop = (fn_ad_port_stop_bcm_t)dlsym(RTLD_DEFAULT, "_Z25setPortToStopWlan_bcm4339v");
        if (fn_pstop) (void)fn_pstop();
        else (void)ad_gpio_set(9u, 18u, 17u);
    } else {
        zvp_logf("[airdrop] stop: preserving Wi-Fi power after unload rc=%d", rc);
    }
    ad_upm_release((uintptr_t)arg != 0u);
stopped:
    pthread_mutex_unlock(&s_stack_lock);
    pthread_mutex_lock(&s_ad.lock);
    s_ad.stack_up = false;
    s_ad.stopping = false;
    pthread_mutex_unlock(&s_ad.lock);
    return NULL;
}
#endif

void zvp_airdrop_stop(bool allow_fork)
{
#if defined(ZVP_HOST_TEST)
    (void)allow_fork;
#else
    pthread_mutex_lock(&s_ad.lock);
    if (s_ad.stopping) {
        pthread_mutex_unlock(&s_ad.lock);
        return;
    }
    bool was_up = s_ad.stack_up || s_ad.owl_pid > 1 || s_ad.scan_pid > 1 || s_ad.send_pid > 1 || s_ad.state != ZVP_AD_OFF;
    s_ad.cancel_req = true;
    s_ad.stop_scan_req = true;
    s_ad.stack_up = false;
    s_ad.stopping = was_up;
    s_ad.state = ZVP_AD_OFF;
    s_ad.peer_count = 0u;
    s_ad.status_text[0] = '\0';
    pthread_mutex_unlock(&s_ad.lock);

    if (!was_up) return;

    int rc = ad_spawn_detached(ad_stop_worker, (void *)(uintptr_t)!allow_fork);
    if (rc != 0) {
        /* Keep Start blocked; running driver operations on the UI thread is
         * not a safe fallback when thread creation fails. */
        zvp_logf("[airdrop] cleanup worker failed rc=%d; restart camera", rc);
    }
#endif
}

void zvp_airdrop_get_snapshot(zvp_ad_snapshot_t *out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    pthread_mutex_lock(&s_ad.lock);
    out->state = s_ad.state;
    out->busy = s_ad.stopping || s_ad.starting || s_ad.sending;
    out->progress_pct = s_ad.progress_pct;
    snprintf(out->status_text, sizeof(out->status_text), "%s", s_ad.status_text);
    out->peer_count = s_ad.peer_count;
    if (out->peer_count > ZVP_AD_MAX_PEERS) out->peer_count = ZVP_AD_MAX_PEERS;
    for (uint32_t i = 0u; i < out->peer_count; ++i) {
        out->peers[i] = s_ad.peers[i];
    }
    out->photo_count = s_ad.photo_count;
    out->photo_index = s_ad.photo_index;
    if (s_ad.photos && s_ad.photo_count > 0u && s_ad.photo_index < s_ad.photo_count) {
        out->cur_photo = s_ad.photos[s_ad.photo_index];
    }
    pthread_mutex_unlock(&s_ad.lock);
}

typedef struct ad_jd_ctx {
    const uint8_t *jpg;
    size_t         len;
    size_t         pos;
    uint8_t       *rgb;
    int            w;
    int            h;
} ad_jd_ctx_t;

static size_t ad_jd_in(JDEC *jd, uint8_t *buff, size_t ndata)
{
    ad_jd_ctx_t *c = (ad_jd_ctx_t *)jd->device;
    if (!c) return 0u;
    size_t rem = c->len - c->pos;
    if (ndata > rem) ndata = rem;
    if (buff && ndata > 0u) memcpy(buff, c->jpg + c->pos, ndata);
    c->pos += ndata;
    return ndata;
}

static int ad_jd_out(JDEC *jd, void *bitmap, JRECT *rect)
{
    ad_jd_ctx_t *c = (ad_jd_ctx_t *)jd->device;
    if (!c || !c->rgb || !bitmap || !rect) return 0;
    const uint8_t *src = (const uint8_t *)bitmap;
    int rw = (int)rect->right - (int)rect->left + 1;
    int rh = (int)rect->bottom - (int)rect->top + 1;
    for (int y = 0; y < rh; ++y) {
        int dy = (int)rect->top + y;
        if (dy < 0 || dy >= c->h) continue;
        for (int x = 0; x < rw; ++x) {
            int dx = (int)rect->left + x;
            if (dx < 0 || dx >= c->w) continue;
            const uint8_t *sp = src + ((size_t)y * (size_t)rw + (size_t)x) * 3u;
            uint8_t *dp = c->rgb + ((size_t)dy * (size_t)c->w + (size_t)dx) * 3u;
            dp[0] = sp[2]; /* R */
            dp[1] = sp[1]; /* G */
            dp[2] = sp[0]; /* B */
        }
    }
    return 1;
}

int zvp_airdrop_load_thumb(struct zvp_runtime *rt, const char *sd_path,
                           uint32_t *out_argb, int dst_w, int dst_h)
{
    if (!rt || !sd_path || !sd_path[0] || !out_argb || dst_w <= 0 || dst_h <= 0)
        return -EINVAL;
    if (!rt->share.ops.open_ro || !rt->share.ops.read_ro || !rt->share.ops.close_ro)
        return -ENOSYS;

    uint8_t *hdr = (uint8_t *)malloc(65536u);
    if (!hdr) return -ENOMEM;

    int fh = -1;
    size_t got = 0u;
    if (rt->share.ops.open_ro(sd_path, &fh) == 0 && fh >= 0) {
        while (got < 65536u) {
            int r = rt->share.ops.read_ro(fh, hdr + got, (uint32_t)(65536u - got));
            if (r <= 0) break;
            got += (size_t)r;
        }
        (void)rt->share.ops.close_ro(fh);
    }
    if (got < 64u) {
        free(hdr);
        return -ENOENT;
    }

    uint32_t off = 0u, len = 0u;
    if (!zvp_share_extract_thumb_range(hdr, got, ZVP_MEDIA_JPG, &off, &len) ||
        len < 256u || (size_t)off + (size_t)len > got) {
        free(hdr);
        return -ENOENT;
    }

    void *work = malloc(4096u);
    if (!work) {
        free(hdr);
        return -ENOMEM;
    }

    ad_jd_ctx_t jc;
    memset(&jc, 0, sizeof(jc));
    jc.jpg = hdr + off;
    jc.len = len;

    JDEC jd;
    if (jd_prepare(&jd, ad_jd_in, work, 4096u, &jc) != JDR_OK ||
        jd.width == 0u || jd.height == 0u || jd.width > 1024u || jd.height > 1024u) {
        free(work);
        free(hdr);
        return -EINVAL;
    }

    uint8_t scale = 0u;
    while (scale < 3u && ((int)jd.width >> (scale + 1u)) >= dst_w &&
           ((int)jd.height >> (scale + 1u)) >= dst_h) {
        scale++;
    }
    int sw = (int)jd.width >> scale;
    int sh = (int)jd.height >> scale;
    if (sw <= 0 || sh <= 0) {
        free(work);
        free(hdr);
        return -EINVAL;
    }

    jc.rgb = (uint8_t *)malloc((size_t)sw * (size_t)sh * 3u);
    jc.w = sw;
    jc.h = sh;
    if (!jc.rgb) {
        free(work);
        free(hdr);
        return -ENOMEM;
    }

    JRESULT jr = jd_decomp(&jd, ad_jd_out, scale);
    free(work);
    free(hdr);
    if (jr != JDR_OK) {
        free(jc.rgb);
        return -EINVAL;
    }

    /* Aspect-preserving center-fit into dst_w x dst_h ARGB8888 (dark card bg 0xFF181C24) */
    for (int i = 0; i < dst_w * dst_h; ++i) out_argb[i] = 0xFF181C24u;
    int fit_w = dst_w;
    int fit_h = (sh * dst_w) / sw;
    if (fit_h > dst_h) {
        fit_h = dst_h;
        fit_w = (sw * dst_h) / sh;
    }
    if (fit_w < 1) fit_w = 1;
    if (fit_h < 1) fit_h = 1;
    int ox = (dst_w - fit_w) / 2;
    int oy = (dst_h - fit_h) / 2;

    for (int y = 0; y < fit_h; ++y) {
        int sy = (y * sh) / fit_h;
        if (sy >= sh) sy = sh - 1;
        for (int x = 0; x < fit_w; ++x) {
            int sx = (x * sw) / fit_w;
            if (sx >= sw) sx = sw - 1;
            const uint8_t *sp = jc.rgb + ((size_t)sy * (size_t)sw + (size_t)sx) * 3u;
            out_argb[(oy + y) * dst_w + (ox + x)] =
                0xFF000000u | ((uint32_t)sp[0] << 16) | ((uint32_t)sp[1] << 8) | (uint32_t)sp[2];
        }
    }

    free(jc.rgb);
    return 0;
}

bool zvp_airdrop_is_active(void)
{
    pthread_mutex_lock(&s_ad.lock);
    bool act = s_ad.stack_up || s_ad.stopping || s_ad.starting || s_ad.scanning || s_ad.sending || s_ad.state != ZVP_AD_OFF;
    pthread_mutex_unlock(&s_ad.lock);
    return act;
}

#endif /* ZVP_FEAT_FILE_SHARE */
