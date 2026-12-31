#ifndef ZVP_AIRDROP_H
#define ZVP_AIRDROP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ZVP_AD_MAX_PEERS      8u
#define ZVP_AD_MAX_PHOTOS     512u
#define ZVP_AD_STATUS_LEN     96u
#define ZVP_AD_THUMB_W        120
#define ZVP_AD_THUMB_H        80

typedef enum {
    ZVP_AD_OFF = 0,
    ZVP_AD_STARTING = 1,
    ZVP_AD_SCANNING = 2,
    ZVP_AD_READY = 3,
    ZVP_AD_SENDING = 4,
    ZVP_AD_OK = 5,
    ZVP_AD_ERR = 6
} zvp_ad_state_t;

typedef struct zvp_ad_peer {
    char     ipv6[48];
    uint16_t port;
    char     name[64];
    bool     selected;
} zvp_ad_peer_t;

typedef struct zvp_ad_photo {
    char     path[96];
    char     name[32];
    uint64_t size_bytes;
} zvp_ad_photo_t;

typedef struct zvp_ad_snapshot {
    zvp_ad_state_t state;
    bool           busy;
    int            progress_pct;
    char           status_text[ZVP_AD_STATUS_LEN];
    uint32_t       peer_count;
    zvp_ad_peer_t  peers[ZVP_AD_MAX_PEERS];
    uint32_t       photo_count;
    uint32_t       photo_index;
    zvp_ad_photo_t cur_photo;
} zvp_ad_snapshot_t;

struct zvp_runtime;

/* Poll once on UI tick: handles optional one-time USB-to-SD asset sync (/tmp/zve10_ad_tosd/.ready) */
void zvp_airdrop_poll_sd_sync(void);

/* Start BCM4339 Nexmon + OWL + BLE 0x05 + mDNS scan (async worker thread) */
int  zvp_airdrop_start_scan(struct zvp_runtime *rt);

/* Re-scan AirDrop peers (re-pulses BLE 0x05 + mDNS scan) */
int  zvp_airdrop_rescan(struct zvp_runtime *rt);

/* Refresh SD card JPEG photo list (newest first) */
void zvp_airdrop_refresh_photos(struct zvp_runtime *rt);

/* Step selected SD photo (-1 = newer, +1 = older) */
void zvp_airdrop_step_photo(int delta);

/* Send currently selected SD JPEG to discovered peer index (async worker thread) */
int  zvp_airdrop_send_to_peer(struct zvp_runtime *rt, uint32_t peer_idx);

/* Toggle multi-send checkbox for a discovered peer */
void zvp_airdrop_toggle_peer_select(uint32_t peer_idx);

/* Send currently selected SD JPEG to ALL checked peers sequentially (async worker thread) */
int  zvp_airdrop_send_to_selected(struct zvp_runtime *rt);

/* Stop AirDrop cleanly (kills owl/client, disables BLE + Wi-Fi) */
void zvp_airdrop_stop(bool allow_fork);

/* Thread-safe snapshot for LVGL UI rendering */
void zvp_airdrop_get_snapshot(zvp_ad_snapshot_t *out);

/* Decode embedded EXIF JPEG thumbnail from SD card JPEG into ARGB8888 buffer (dst_w x dst_h) */
int  zvp_airdrop_load_thumb(struct zvp_runtime *rt, const char *sd_path,
                            uint32_t *out_argb, int dst_w, int dst_h);

bool zvp_airdrop_is_active(void);

#endif /* ZVP_AIRDROP_H */
