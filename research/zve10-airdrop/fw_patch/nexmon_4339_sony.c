/*
 * Minimal Nexmon Monitor Mode (Radiotap RX) + Raw 802.11 Frame Injection (Radiotap TX)
 * for Sony ZV-E10 BCM4339A0 firmware 6.37.39.113 (r722271 CY).
 *
 * Linked at 0x209c00 (above _reclaim_0_end=0x209a84 & trailer=0x209a84..0x209bc7,
 * below bumped heap start 0x20b000).
 */
#include <stdint.h>

/* ---- Minimal ABI-verified BCM4339A0 structs (verified against Sony 6.37.39.113 & Nexmon 6.37.34.43) ---- */

struct sk_buff {
    struct sk_buff *next;       /* 0x00 */
    struct sk_buff *prev;       /* 0x04 */
    uint8_t        *head;       /* 0x08 */
    uint8_t        *end;        /* 0x0c */
    uint8_t        *data;       /* 0x10 */
    int16_t         len;        /* 0x14 */
    int16_t         prio;       /* 0x16 */
    uint8_t         pad18[8];   /* 0x18..0x1f */
    uint32_t        flags;      /* 0x20 */
    uint8_t         pad24[12];  /* 0x24..0x2f */
    void           *scb;        /* 0x30 */
    uint32_t        rspec;      /* 0x34 */
} __attribute__((packed));

struct hndrte_dev;
struct hndrte_devfuncs {
    void *pad0;
    void *pad1;
    void *pad2;
    int (*xmit)(struct hndrte_dev *src, struct hndrte_dev *dev, void *lb);
};

struct hndrte_dev {
    char                    name[16];   /* 0x00 */
    struct hndrte_devfuncs *funcs;      /* 0x10 */
    uint32_t                devid;      /* 0x14 */
    void                   *softc;      /* 0x18 */
    uint32_t                flags;      /* 0x1c */
    struct hndrte_dev      *next;       /* 0x20 */
    struct hndrte_dev      *chained;    /* 0x24 */
    void                   *pdev;       /* 0x28 */
};

struct wl_rxsts {
    uint32_t pkterror;      /* 0x00 */
    uint32_t phytype;       /* 0x04 */
    uint16_t chanspec;      /* 0x08 */
    uint16_t datarate;      /* 0x0a */
    uint8_t  mcs;           /* 0x0c */
    uint8_t  htflags;       /* 0x0d */
    uint16_t pad0e;         /* 0x0e */
    uint32_t antenna;       /* 0x10 */
    uint32_t pktlength;     /* 0x14 */
    uint32_t mactime;       /* 0x18 */
    uint32_t sq;            /* 0x1c */
    int32_t  signal;        /* 0x20 */
    int32_t  noise;         /* 0x24 */
    uint32_t preamble;      /* 0x28 */
    uint32_t encoding;      /* 0x2c */
} __attribute__((packed));

struct wlc_hw_info {
    uint8_t pad00[0xa8];
    uint8_t up;             /* 0xa8 */
} __attribute__((packed));

struct wlcband {
    int32_t  bandtype;      /* 0x00 (1=5G, 2=2G) */
    int32_t  bandunit;      /* 0x04 */
    int16_t  phytype;       /* 0x08 */
    int16_t  phyrev;        /* 0x0a */
    int16_t  radioid;       /* 0x0c */
    int16_t  radiorev;      /* 0x0e */
    void    *pi;            /* 0x10 */
    uint8_t  pad14[4];      /* 0x14 */
    void    *hwrs_scb;      /* 0x18 */
} __attribute__((packed));

struct wlc_info {
    void               *pub;            /* 0x000 */
    void               *osh;            /* 0x004 */
    void               *wl;             /* 0x008 */
    void               *regs;           /* 0x00c */
    struct wlc_hw_info *hw;             /* 0x010 */
    uint8_t             pad14[12];      /* 0x014..0x01f */
    struct wlcband     *band;           /* 0x020 */
    uint8_t             pad24[0x1d4];   /* 0x024..0x1f7 */
    uint32_t            monitor;        /* 0x1f8 */
    uint8_t             pad1fc[0x3ec];  /* 0x1fc..0x5e7 */
    uint8_t            *active_queue;   /* 0x5e8 */
} __attribute__((packed));

struct wl_info {
    int32_t            unit;    /* 0x00 */
    void              *pub;     /* 0x04 */
    struct wlc_info   *wlc;     /* 0x08 */
    struct wlc_hw_info *wlc_hw; /* 0x0c */
    struct hndrte_dev *dev;     /* 0x10 */
};

/* Standard 24-byte IEEE 802.11 Radiotap header (pure standard, no vendor skip needed) */
struct sony_radiotap_hdr {
    uint8_t  it_version;    /* 0x00: 0 */
    uint8_t  it_pad;        /* 0x01: 0 */
    uint16_t it_len;        /* 0x02: 24 */
    uint32_t it_present;    /* 0x04: TSFT|FLAGS|RATE|CHANNEL|DBM_ANTSIGNAL|DBM_ANTNOISE = 0x6f */
    uint32_t tsf_l;         /* 0x08 */
    uint32_t tsf_h;         /* 0x0c */
    uint8_t  flags;         /* 0x10: 0x10 = IEEE80211_RADIOTAP_F_FCS */
    uint8_t  rate;          /* 0x11: in 500 kbps units */
    uint16_t chan_freq;     /* 0x12: MHz */
    uint16_t chan_flags;    /* 0x14 */
    int8_t   dbm_signal;    /* 0x16 */
    int8_t   dbm_noise;     /* 0x17 */
} __attribute__((packed));

/* ---- Verified Sony 6.37.39.113 ROM & RAM function pointers (all Thumb: bit 0 = 1) ---- */
typedef void (*fn_wl_monitor_t)(struct wl_info *, struct wl_rxsts *, struct sk_buff *);
typedef struct sk_buff *(*fn_pkt_buf_get_skb_t)(void *osh, uint32_t len);
typedef void (*fn_pkt_buf_free_skb_t)(void *osh, struct sk_buff *p, int send);
typedef void *(*fn_memcpy_t)(void *dst, const void *src, uint32_t n);
typedef void *(*fn_memset_t)(void *dst, int val, uint32_t n);
typedef void (*fn_wlc_phy_chan2freq_acphy_t)(void *pi, uint32_t chan, int *freq, void **ci);
typedef void *(*fn_handle_sdio_xmit_t)(void *sdio_hw, struct sk_buff *p);
typedef void *(*fn_wlc_d11hdrs_ext_t)(void *wlc, struct sk_buff *p, void *scb,
                                      int short_preamble, uint32_t frag, uint32_t nfrags,
                                      uint32_t queue, int next_frag_len, void *key,
                                      uint32_t rspec_override, int extra_hdr);
typedef int (*fn_wlc_prec_enq_t)(void *wlc, void *q, struct sk_buff *p, int prec);
typedef void (*fn_wlc_send_q_t)(void *wlc, void *qi);
typedef int (*fn_wlc_sendctl_t)(void *wlc, struct sk_buff *p, void *qi, void *scb,
                                uint32_t fifo, uint32_t rate_override, int enq_only);

#define FN_WL_MONITOR           ((fn_wl_monitor_t)0x000270f1u)
#define FN_PKT_BUF_GET_SKB      ((fn_pkt_buf_get_skb_t)0x00185345u)
#define FN_PKT_BUF_FREE_SKB     ((fn_pkt_buf_free_skb_t)0x00185395u)
#define FN_MEMCPY               ((fn_memcpy_t)0x00181429u)
#define FN_MEMSET               ((fn_memset_t)0x0001269du)
#define FN_CHAN2FREQ_ACPHY      ((fn_wlc_phy_chan2freq_acphy_t)0x001b54adu)
#define FN_HANDLE_SDIO_XMIT_RAM ((fn_handle_sdio_xmit_t)0x00183789u)
#define FN_WLC_D11HDRS_EXT      ((fn_wlc_d11hdrs_ext_t)0x0018c241u)
#define FN_WLC_PREC_ENQ         ((fn_wlc_prec_enq_t)0x0018a2b1u)
#define FN_WLC_SEND_Q           ((fn_wlc_send_q_t)0x001915c5u)
#define FN_WLC_SENDCTL          ((fn_wlc_sendctl_t)0x00038bb1u)

#define MONITOR_IEEE80211       0x01u
#define MONITOR_RADIOTAP        0x02u
#define PLCP_LEN                6u
#define WLC_BAND_5G             1
#define WLF_TXHDR               0x80u

#define RT_PRESENT_STD          ((1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 5) | (1u << 6))
#define RT_F_FCS                0x10u
#define RT_CHAN_CCK             0x0020u
#define RT_CHAN_OFDM            0x0040u
#define RT_CHAN_2GHZ            0x0080u
#define RT_CHAN_5GHZ            0x0100u

static inline void skb_pull_local(struct sk_buff *p, uint32_t n) {
    p->data += n;
    p->len  -= (int16_t)n;
}

static uint16_t chan_to_freq_mhz(struct wl_info *wl, uint16_t chanspec) {
    uint32_t ch = (uint32_t)(chanspec & 0x00ffu);
    int freq = 0;
    void *ci = 0;
    if (wl && wl->wlc && wl->wlc->band && wl->wlc->band->pi) {
        FN_CHAN2FREQ_ACPHY(wl->wlc->band->pi, ch, &freq, &ci);
    }
    if (freq > 0)
        return (uint16_t)freq;
    if (ch >= 1u && ch <= 13u)
        return (uint16_t)(2407u + ch * 5u);
    if (ch == 14u)
        return 2484u;
    if (ch >= 36u && ch <= 177u)
        return (uint16_t)(5000u + ch * 5u);
    return 0u;
}

static void wl_monitor_radiotap(struct wl_info *wl, struct wl_rxsts *sts, struct sk_buff *p) {
    if (!wl || !wl->wlc || !wl->dev || !wl->dev->chained || !sts || !p || !p->data)
        return;
    uint32_t orig_len = (uint32_t)(uint16_t)p->len;
    if (orig_len <= PLCP_LEN)
        return;

    uint32_t payload_len = orig_len - PLCP_LEN;
    uint32_t p_len_new = payload_len + (uint32_t)sizeof(struct sony_radiotap_hdr);
    if (p_len_new > 2000u)
        return;

    struct sk_buff *p_new = FN_PKT_BUF_GET_SKB(wl->wlc->osh, p_len_new);
    if (!p_new)
        return;

    struct sony_radiotap_hdr *rt = (struct sony_radiotap_hdr *)p_new->data;
    FN_MEMSET(rt, 0, sizeof(*rt));
    rt->it_version = 0u;
    rt->it_pad     = 0u;
    rt->it_len     = (uint16_t)sizeof(*rt);
    rt->it_present = RT_PRESENT_STD;
    rt->tsf_l      = sts->mactime;
    rt->tsf_h      = 0u;
    rt->flags      = RT_F_FCS;
    rt->rate       = (uint8_t)sts->datarate;

    uint16_t freq = chan_to_freq_mhz(wl, sts->chanspec);
    rt->chan_freq  = freq;
    uint16_t cflags = (freq > 3000u) ? RT_CHAN_5GHZ : RT_CHAN_2GHZ;
    if (sts->encoding == 2u) /* WL_RXS_ENCODING_OFDM */
        cflags |= RT_CHAN_OFDM;
    else if (sts->encoding == 1u) /* WL_RXS_ENCODING_DSSS_CCK */
        cflags |= RT_CHAN_CCK;
    rt->chan_flags = cflags;

    rt->dbm_signal = (int8_t)sts->signal;
    rt->dbm_noise  = (int8_t)sts->noise;

    FN_MEMCPY(p_new->data + sizeof(*rt), p->data + PLCP_LEN, payload_len);

    wl->dev->chained->funcs->xmit(wl->dev, wl->dev->chained, p_new);
}

/* Hooked from wlc_monitor @ 0x18cca4 (replaces bl 0x270f0) */
void wl_monitor_hook(struct wl_info *wl, struct wl_rxsts *sts, struct sk_buff *p) {
    uint32_t mon = (wl && wl->wlc) ? (wl->wlc->monitor & 0xffu) : 0u;

    if (mon & MONITOR_RADIOTAP) {
        wl_monitor_radiotap(wl, sts, p);
    }
    if (mon & MONITOR_IEEE80211) {
        FN_WL_MONITOR(wl, sts, p);
    }
}

/* Parse IEEE80211_RADIOTAP_RATE (bit 2) from a standard Radiotap header */
static uint32_t parse_radiotap_rate(const uint8_t *rt, uint16_t rt_len) {
    if (rt_len < 8u)
        return 0u;
    uint32_t present = (uint32_t)rt[4] | ((uint32_t)rt[5] << 8) |
                       ((uint32_t)rt[6] << 16) | ((uint32_t)rt[7] << 24);
    uint32_t off = 8u;
    /* Skip any extended it_present bitmasks (bit 31) */
    uint32_t cur = present;
    while ((cur & 0x80000000u) != 0u) {
        if (off + 4u > rt_len)
            return 0u;
        cur = (uint32_t)rt[off] | ((uint32_t)rt[off + 1u] << 8) |
              ((uint32_t)rt[off + 2u] << 16) | ((uint32_t)rt[off + 3u] << 24);
        off += 4u;
    }
    /* Bit 0: TSFT (8B, align 8) */
    if (present & (1u << 0)) {
        off = (off + 7u) & ~7u;
        off += 8u;
    }
    /* Bit 1: FLAGS (1B, align 1) */
    if (present & (1u << 1)) {
        off += 1u;
    }
    /* Bit 2: RATE (1B, align 1)
     * Legacy 500 kbps rates: 12..108 (6..54 Mbps).
     * Extended BCM4339A0 D11AC rspec escape codes (>= 0xe0):
     *   0xe0..0xe7 -> HT 20MHz LGI MCS0..7    (0x01010000 | mcs)
     *   0xe8..0xef -> HT 20MHz SGI MCS0..7    (0x01810000 | mcs, 0xef = 72.2 Mbps)
     *   0xf0..0xf8 -> VHT 20MHz 1SS SGI 0..8  (0x02810010 | mcs, 0xf8 = 86.7 Mbps)
     *   0xf9       -> VHT 80MHz 1SS LGI MCS7  (0x02030017 = 292.5 Mbps)
     *   0xfa       -> VHT 80MHz 1SS LGI MCS8  (0x02030018 = 351.0 Mbps)
     *   0xfb       -> VHT 80MHz 1SS SGI MCS9  (0x02830019 = 433.3 Mbps)
     *   0xfc       -> HT 40MHz SGI MCS7       (0x01820007 = 150.0 Mbps)
     */
    if ((present & (1u << 2)) && off < rt_len) {
        uint8_t r = rt[off];
        if (r >= 0xe0u && r <= 0xe7u)
            return 0x01010000u | (uint32_t)(r & 0x7u);
        if (r >= 0xe8u && r <= 0xefu)
            return 0x01810000u | (uint32_t)(r & 0x7u);
        if (r >= 0xf0u && r <= 0xf8u)
            return 0x02810010u | (uint32_t)(r & 0xfu);
        if (r == 0xf9u)
            return 0x02030017u;
        if (r == 0xfau)
            return 0x02030018u;
        if (r == 0xfbu)
            return 0x02830019u;
        if (r == 0xfcu)
            return 0x01820007u;
        return (uint32_t)r;
    }
    return 0u;
}

static void *inject_radiotap_frame(struct wlc_info *wlc, struct sk_buff *p, uint16_t rt_len) {
    uint32_t rate = parse_radiotap_rate(p->data + 4, rt_len);
    if (rate == 0u)
        rate = 12u; /* Default 6 Mbps OFDM (safe on both 2.4G & 5G) */

    /* Pull 4-byte BDC header + Radiotap header so p->data points to 802.11 MAC header */
    skb_pull_local(p, 4u + (uint32_t)rt_len);

    if (!wlc->hw || !wlc->hw->up || !wlc->band || !wlc->band->hwrs_scb) {
        FN_PKT_BUF_FREE_SKB(wlc->osh, p, 0);
        return 0;
    }

    if (wlc->band->bandtype == WLC_BAND_5G && rate < 12u) {
        rate = 12u; /* 6 Mbps minimum on 5 GHz */
    }

    /* Guarantee sufficient headroom (>=160B) before wlc_d11hdrs_ext prepends 128B d11txh */
    uint32_t headroom = (p->head && p->data >= p->head) ? (uint32_t)(p->data - p->head) : 0u;
    if (headroom < 160u) {
        uint32_t frame_len = (uint32_t)(uint16_t)p->len;
        struct sk_buff *p_copy = FN_PKT_BUF_GET_SKB(wlc->osh, frame_len + 202u);
        if (!p_copy) {
            FN_PKT_BUF_FREE_SKB(wlc->osh, p, 0);
            return 0;
        }
        skb_pull_local(p_copy, 202u);
        FN_MEMCPY(p_copy->data, p->data, frame_len);
        FN_PKT_BUF_FREE_SKB(wlc->osh, p, 0);
        p = p_copy;
    }

    void *scb = wlc->band->hwrs_scb;
    FN_WLC_D11HDRS_EXT(wlc, p, scb, 0, 0u, 1u, 1u, 0, 0, rate, 0);
    p->scb = scb;

    if (p->flags & WLF_TXHDR) {
        if (FN_WLC_PREC_ENQ(wlc, wlc->active_queue + 4, p, 5)) {
            FN_WLC_SEND_Q(wlc, wlc->active_queue);
        } else {
            FN_PKT_BUF_FREE_SKB(wlc->osh, p, 0);
        }
    } else {
        FN_WLC_SENDCTL(wlc, p, wlc->active_queue, scb, 1u, rate, 0);
    }
    return 0;
}

/* Hooked from sdio_header_parsing_from_sk_buff @ 0x182a9a and function table @ 0x180bcc */
void *handle_sdio_xmit_request_hook(void *sdio_hw, struct sk_buff *p) {
    struct wl_info **dev_ptrs = *((struct wl_info ***)sdio_hw + 15);
    struct wl_info *wl = dev_ptrs ? *(dev_ptrs + 6) : 0;
    struct wlc_info *wlc = wl ? wl->wlc : 0;

    if (wlc && wlc->monitor && p && p->data && p->len >= 16) {
        const uint8_t *rt = p->data + 4;
        if (rt[0] == 0u && rt[1] == 0u) {
            uint16_t rt_len = (uint16_t)rt[2] | ((uint16_t)rt[3] << 8);
            if (rt_len >= 8u && (uint32_t)(4u + rt_len + 10u) <= (uint32_t)(uint16_t)p->len) {
                return inject_radiotap_frame(wlc, p, rt_len);
            }
        }
    }
    return FN_HANDLE_SDIO_XMIT_RAM(sdio_hw, p);
}
