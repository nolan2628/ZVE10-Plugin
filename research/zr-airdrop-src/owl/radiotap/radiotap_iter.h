#pragma once
#include <stdint.h>
#include "radiotap.h"

struct ieee80211_radiotap_iterator {
    const uint8_t *_rtheader;
    int _max_length;
    int _arg_index;
    const uint8_t *_arg;
    uint32_t _bitmap;
    int this_arg_index;
    const uint8_t *this_arg;
    int this_arg_size;
    int is_radiotap_ns;
};

int ieee80211_radiotap_iterator_init(
    struct ieee80211_radiotap_iterator *iter,
    struct ieee80211_radiotap_header *radiotap_header,
    int max_length,
    const void *vns);

int ieee80211_radiotap_iterator_next(struct ieee80211_radiotap_iterator *iter);
