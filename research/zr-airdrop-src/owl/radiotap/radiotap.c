#include "radiotap_iter.h"
#include <errno.h>
#include <stddef.h>
#include <string.h>

static const struct { uint8_t align, size; } rt_sizes[] = {
    [0]  = {8, 8},  /* TSFT */
    [1]  = {1, 1},  /* FLAGS */
    [2]  = {1, 1},  /* RATE */
    [3]  = {2, 4},  /* CHANNEL */
    [4]  = {2, 2},  /* FHSS */
    [5]  = {1, 1},  /* DBM_ANTSIGNAL */
    [6]  = {1, 1},  /* DBM_ANTNOISE */
    [7]  = {2, 2},  /* LOCK_QUALITY */
    [8]  = {2, 2},  /* TX_ATTENUATION */
    [9]  = {2, 2},  /* DB_TX_ATTENUATION */
    [10] = {1, 1},  /* DBM_TX_POWER */
    [11] = {1, 1},  /* ANTENNA */
    [12] = {1, 1},  /* DB_ANTSIGNAL */
    [13] = {1, 1},  /* DB_ANTNOISE */
    [14] = {2, 2},  /* RX_FLAGS */
    [15] = {2, 2},  /* TX_FLAGS */
    [16] = {1, 1},  /* RTS_RETRIES */
    [17] = {1, 1},  /* DATA_RETRIES */
    [18] = {1, 0},  /* unused */
    [19] = {1, 3},  /* MCS */
    [20] = {4, 8},  /* AMPDU_STATUS */
    [21] = {2, 12}, /* VHT */
};

int ieee80211_radiotap_iterator_init(
    struct ieee80211_radiotap_iterator *iter,
    struct ieee80211_radiotap_header *hdr,
    int max_length,
    const void *vns) {
    (void)vns;
    if (!iter || !hdr || max_length < (int)sizeof(*hdr))
        return -EINVAL;
    if (hdr->it_version != 0)
        return -EINVAL;
    int len = (int)hdr->it_len;
    if (len < (int)sizeof(*hdr) || len > max_length)
        return -EINVAL;

    memset(iter, 0, sizeof(*iter));
    iter->_rtheader = (const uint8_t *)hdr;
    iter->_max_length = len;
    iter->is_radiotap_ns = 1;

    /* Skip extended present bitmasks (bit 31) */
    const uint8_t *p = (const uint8_t *)hdr + 4;
    uint32_t first_bmp = 0;
    memcpy(&first_bmp, p, 4);
    iter->_bitmap = first_bmp;
    uint32_t cur = first_bmp;
    p += 4;
    while (cur & (1u << 31)) {
        if ((p - iter->_rtheader) + 4 > len)
            return -EINVAL;
        memcpy(&cur, p, 4);
        p += 4;
    }
    iter->_arg = p;
    iter->_arg_index = 0;
    return 0;
}

int ieee80211_radiotap_iterator_next(struct ieee80211_radiotap_iterator *iter) {
    while (iter->_arg_index < (int)(sizeof(rt_sizes) / sizeof(rt_sizes[0]))) {
        int idx = iter->_arg_index++;
        if (!(iter->_bitmap & (1u << idx)))
            continue;
        uint8_t align = rt_sizes[idx].align;
        uint8_t size = rt_sizes[idx].size;
        if (size == 0)
            return -ENOENT;
        uintptr_t off = (uintptr_t)(iter->_arg - iter->_rtheader);
        if (align > 1) {
            uintptr_t rem = off % align;
            if (rem)
                off += (align - rem);
        }
        if ((int)(off + size) > iter->_max_length)
            return -EINVAL;
        iter->this_arg_index = idx;
        iter->this_arg = iter->_rtheader + off;
        iter->this_arg_size = size;
        iter->_arg = iter->_rtheader + off + size;
        return 0;
    }
    return -ENOENT;
}
