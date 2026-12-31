#include "ad_proto.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

/* ============================================================================
 * 1. Binary Plist (bplist00) Writer & Reader
 * ========================================================================== */

static void put_be16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v & 0xffu);
}
static void put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v & 0xffu);
}
static void put_be64(uint8_t *p, uint64_t v) {
    put_be32(p, (uint32_t)(v >> 32));
    put_be32(p + 4, (uint32_t)(v & 0xffffffffu));
}
static uint16_t get_be16(const uint8_t *p) {
    return ((uint16_t)p[0] << 8) | p[1];
}
static uint64_t get_be_n(const uint8_t *p, size_t n) {
    uint64_t v = 0;
    for (size_t i = 0; i < n; i++)
        v = (v << 8) | p[i];
    return v;
}

struct bp_writer {
    uint8_t *buf;
    size_t cap;
    size_t pos;
    uint32_t offsets[64];
    uint32_t count;
    int err;
};

static void bp_init(struct bp_writer *w, uint8_t *buf, size_t cap) {
    w->buf = buf;
    w->cap = cap;
    w->pos = 0;
    w->count = 0;
    w->err = 0;
    if (cap < 8) {
        w->err = 1;
        return;
    }
    memcpy(buf, "bplist00", 8);
    w->pos = 8;
}

static void bp_byte(struct bp_writer *w, uint8_t b) {
    if (w->err || w->pos >= w->cap) {
        w->err = 1;
        return;
    }
    w->buf[w->pos++] = b;
}

static void bp_bytes(struct bp_writer *w, const void *src, size_t n) {
    if (w->err || w->pos + n > w->cap) {
        w->err = 1;
        return;
    }
    memcpy(w->buf + w->pos, src, n);
    w->pos += n;
}

static uint32_t bp_begin_obj(struct bp_writer *w) {
    if (w->err || w->count >= 64) {
        w->err = 1;
        return 0;
    }
    uint32_t idx = w->count++;
    w->offsets[idx] = (uint32_t)w->pos;
    return idx;
}

static void bp_tag_len(struct bp_writer *w, uint8_t hi_nibble, size_t len) {
    if (len < 15) {
        bp_byte(w, (uint8_t)(hi_nibble | (uint8_t)len));
    } else if (len <= 0xffu) {
        bp_byte(w, (uint8_t)(hi_nibble | 0x0fu));
        bp_byte(w, 0x10u); /* 1-byte int */
        bp_byte(w, (uint8_t)len);
    } else if (len <= 0xffffu) {
        bp_byte(w, (uint8_t)(hi_nibble | 0x0fu));
        bp_byte(w, 0x11u); /* 2-byte int */
        bp_byte(w, (uint8_t)(len >> 8));
        bp_byte(w, (uint8_t)(len & 0xffu));
    } else {
        bp_byte(w, (uint8_t)(hi_nibble | 0x0fu));
        bp_byte(w, 0x12u); /* 4-byte int */
        bp_byte(w, (uint8_t)(len >> 24));
        bp_byte(w, (uint8_t)((len >> 16) & 0xffu));
        bp_byte(w, (uint8_t)((len >> 8) & 0xffu));
        bp_byte(w, (uint8_t)(len & 0xffu));
    }
}

static uint32_t bp_data(struct bp_writer *w, const uint8_t *data, size_t len) {
    uint32_t idx = bp_begin_obj(w);
    bp_tag_len(w, 0x40u, len);
    bp_bytes(w, data, len);
    return idx;
}

static uint32_t bp_str(struct bp_writer *w, const char *s) {
    uint32_t idx = bp_begin_obj(w);
    size_t n = strlen(s);
    bp_tag_len(w, 0x50u, n);
    bp_bytes(w, s, n);
    return idx;
}

static uint32_t bp_bool(struct bp_writer *w, int val) {
    uint32_t idx = bp_begin_obj(w);
    bp_byte(w, val ? 0x09u : 0x08u);
    return idx;
}

static uint32_t bp_int0(struct bp_writer *w) {
    uint32_t idx = bp_begin_obj(w);
    bp_byte(w, 0x10u);
    bp_byte(w, 0x00u);
    return idx;
}

static uint32_t bp_dict(struct bp_writer *w, const uint32_t *keys, const uint32_t *vals, size_t n) {
    uint32_t idx = bp_begin_obj(w);
    bp_tag_len(w, 0xd0u, n);
    for (size_t i = 0; i < n; i++)
        bp_byte(w, (uint8_t)keys[i]);
    for (size_t i = 0; i < n; i++)
        bp_byte(w, (uint8_t)vals[i]);
    return idx;
}

static uint32_t bp_array(struct bp_writer *w, const uint32_t *items, size_t n) {
    uint32_t idx = bp_begin_obj(w);
    bp_tag_len(w, 0xa0u, n);
    for (size_t i = 0; i < n; i++)
        bp_byte(w, (uint8_t)items[i]);
    return idx;
}

static size_t bp_finish(struct bp_writer *w, uint32_t root_idx) {
    if (w->err)
        return 0;
    uint64_t off_table = w->pos;
    uint8_t off_size = (off_table > 0xffffu) ? 4u : ((off_table > 0xffu) ? 2u : 1u);
    for (uint32_t i = 0; i < w->count; i++) {
        if (off_size == 1u) {
            bp_byte(w, (uint8_t)w->offsets[i]);
        } else if (off_size == 2u) {
            bp_byte(w, (uint8_t)(w->offsets[i] >> 8));
            bp_byte(w, (uint8_t)(w->offsets[i] & 0xffu));
        } else {
            bp_byte(w, (uint8_t)(w->offsets[i] >> 24));
            bp_byte(w, (uint8_t)((w->offsets[i] >> 16) & 0xffu));
            bp_byte(w, (uint8_t)((w->offsets[i] >> 8) & 0xffu));
            bp_byte(w, (uint8_t)(w->offsets[i] & 0xffu));
        }
    }
    uint8_t trailer[32];
    memset(trailer, 0, sizeof(trailer));
    trailer[6] = off_size;
    trailer[7] = 1u; /* objectRefSize = 1 byte (< 256 objects) */
    put_be64(trailer + 8, w->count);
    put_be64(trailer + 16, root_idx);
    put_be64(trailer + 24, off_table);
    bp_bytes(w, trailer, 32);
    return w->err ? 0 : w->pos;
}

size_t ad_bplist_build_discover(uint8_t *out, size_t cap) {
    struct bp_writer w;
    bp_init(&w, out, cap);
    uint32_t root = bp_dict(&w, NULL, NULL, 0);
    return bp_finish(&w, root);
}

size_t ad_bplist_build_discover_padded(uint8_t *out, size_t cap, size_t pad_bytes) {
    if (pad_bytes == 0)
        return ad_bplist_build_discover(out, cap);
    uint8_t *zeros = (uint8_t *)calloc(1, pad_bytes);
    if (!zeros)
        return 0;
    for (size_t i = 0; i < pad_bytes; i++)
        zeros[i] = (uint8_t)((i * 131u + 17u) & 0xffu);
    struct bp_writer w;
    bp_init(&w, out, cap);
    uint32_t k_pad = bp_str(&w, "_Pad");
    uint32_t v_pad = bp_data(&w, zeros, pad_bytes);
    free(zeros);
    uint32_t root = bp_dict(&w, &k_pad, &v_pad, 1);
    return bp_finish(&w, root);
}

size_t ad_bplist_build_ask_icon(uint8_t *out, size_t cap,
                                const char *sender_name,
                                const char *sender_model,
                                const char *sender_id,
                                const char *transfer_uuid,
                                const char *file_name,
                                const uint8_t *icon_jpg,
                                size_t icon_len) {
    char bom_path[64];
    snprintf(bom_path, sizeof(bom_path), "./%s", file_name);

    struct bp_writer w;
    bp_init(&w, out, cap);

    /* TransferID: {"id": transfer_uuid} */
    uint32_t k_id = bp_str(&w, "id");
    uint32_t v_id = bp_str(&w, transfer_uuid);
    uint32_t d_tid = bp_dict(&w, &k_id, &v_id, 1);

    /* TransferType: {"files": {}} */
    uint32_t k_files_tt = bp_str(&w, "files");
    uint32_t d_empty = bp_dict(&w, NULL, NULL, 0);
    uint32_t d_tt = bp_dict(&w, &k_files_tt, &d_empty, 1);

    /* File entry dict */
    uint32_t fk[5], fv[5];
    fk[0] = bp_str(&w, "FileName");            fv[0] = bp_str(&w, file_name);
    fk[1] = bp_str(&w, "FileType");            fv[1] = bp_str(&w, "public.jpeg");
    fk[2] = bp_str(&w, "FileBomPath");         fv[2] = bp_str(&w, bom_path);
    fk[3] = bp_str(&w, "FileIsDirectory");     fv[3] = bp_bool(&w, 0);
    fk[4] = bp_str(&w, "ConvertMediaFormats"); fv[4] = bp_int0(&w);
    uint32_t d_file = bp_dict(&w, fk, fv, 5);
    uint32_t a_files = bp_array(&w, &d_file, 1);

    /* Root Ask dict (with optional real JPEG FileIcon thumbnail for iOS/macOS preview!) */
    uint32_t rk[9], rv[9];
    size_t rn = 8;
    rk[0] = bp_str(&w, "SenderComputerName");  rv[0] = bp_str(&w, sender_name);
    rk[1] = bp_str(&w, "BundleID");            rv[1] = bp_str(&w, "com.apple.finder");
    rk[2] = bp_str(&w, "SenderModelName");     rv[2] = bp_str(&w, sender_model);
    rk[3] = bp_str(&w, "SenderID");            rv[3] = bp_str(&w, sender_id);
    rk[4] = bp_str(&w, "ConvertMediaFormats"); rv[4] = bp_bool(&w, 0);
    rk[5] = bp_str(&w, "TransferID");          rv[5] = d_tid;
    rk[6] = bp_str(&w, "TransferType");        rv[6] = d_tt;
    rk[7] = bp_str(&w, "Files");               rv[7] = a_files;
    if (icon_jpg && icon_len > 0) {
        rk[8] = bp_str(&w, "FileIcon");        rv[8] = bp_data(&w, icon_jpg, icon_len);
        rn = 9;
    }

    uint32_t root = bp_dict(&w, rk, rv, rn);
    return bp_finish(&w, root);
}

size_t ad_bplist_build_ask(uint8_t *out, size_t cap,
                           const char *sender_name,
                           const char *sender_model,
                           const char *sender_id,
                           const char *transfer_uuid,
                           const char *file_name) {
    return ad_bplist_build_ask_icon(out, cap, sender_name, sender_model,
                                    sender_id, transfer_uuid, file_name, NULL, 0);
}

static int bp_read_len(const uint8_t *buf, size_t len, size_t *pos, uint8_t lo, size_t *out_n) {
    if (lo < 15) {
        *out_n = lo;
        return 1;
    }
    if (*pos >= len)
        return 0;
    uint8_t m = buf[(*pos)++];
    if ((m & 0xf0u) != 0x10u)
        return 0;
    size_t sz = (size_t)1u << (m & 0x0fu);
    if (sz > 8 || *pos + sz > len)
        return 0;
    *out_n = (size_t)get_be_n(buf + *pos, sz);
    *pos += sz;
    return 1;
}

static int bp_read_string_obj(const uint8_t *buf, size_t len, size_t off, char *out, size_t cap) {
    if (off >= len || cap == 0)
        return 0;
    uint8_t marker = buf[off];
    uint8_t hi = marker & 0xf0u;
    size_t pos = off + 1;
    size_t count = 0;
    if (hi == 0x50u) {
        if (!bp_read_len(buf, len, &pos, marker & 0x0fu, &count))
            return 0;
        if (pos + count > len)
            return 0;
        size_t n = (count < cap - 1) ? count : (cap - 1);
        memcpy(out, buf + pos, n);
        out[n] = '\0';
        return 1;
    }
    if (hi == 0x60u) { /* UTF-16BE */
        if (!bp_read_len(buf, len, &pos, marker & 0x0fu, &count))
            return 0;
        if (pos + count * 2 > len)
            return 0;
        size_t o = 0;
        for (size_t i = 0; i < count && o + 1 < cap; i++) {
            uint16_t ch = get_be16(buf + pos + i * 2);
            if (ch == 0x2019u || ch == 0x2018u) {
                /* smart apostrophe -> skip or '\'' */
                continue;
            }
            if (ch < 0x80u)
                out[o++] = (char)ch;
            else
                out[o++] = ' ';
        }
        out[o] = '\0';
        return 1;
    }
    return 0;
}

int ad_bplist_find_string(const uint8_t *buf, size_t len, const char *key,
                          char *out, size_t out_cap) {
    if (!buf || len < 40 || memcmp(buf, "bplist00", 8) != 0 || !key || !out || !out_cap)
        return 0;
    const uint8_t *tr = buf + len - 32;
    uint8_t off_sz = tr[6];
    uint8_t ref_sz = tr[7];
    uint64_t num_obj = get_be_n(tr + 8, 8);
    uint64_t top_obj = get_be_n(tr + 16, 8);
    uint64_t off_tab = get_be_n(tr + 24, 8);

    if (off_sz == 0 || off_sz > 8 || ref_sz == 0 || ref_sz > 8)
        return 0;
    if (num_obj == 0 || top_obj >= num_obj || off_tab >= len - 32)
        return 0;
    if (num_obj > (len - 32 - off_tab) / off_sz)
        return 0;

    uint64_t root_off = get_be_n(buf + off_tab + top_obj * off_sz, off_sz);
    if (root_off >= off_tab)
        return 0;
    uint8_t marker = buf[root_off];
    if ((marker & 0xf0u) != 0xd0u)
        return 0;
    size_t pos = (size_t)root_off + 1;
    size_t n_pairs = 0;
    if (!bp_read_len(buf, (size_t)off_tab, &pos, marker & 0x0fu, &n_pairs))
        return 0;
    if (n_pairs > ((size_t)off_tab - pos) / (2u * ref_sz))
        return 0;

    for (size_t i = 0; i < n_pairs; i++) {
        uint64_t kref = get_be_n(buf + pos + i * ref_sz, ref_sz);
        uint64_t vref = get_be_n(buf + pos + (n_pairs + i) * ref_sz, ref_sz);
        if (kref >= num_obj || vref >= num_obj)
            continue;
        uint64_t koff = get_be_n(buf + off_tab + kref * off_sz, off_sz);
        char kbuf[64];
        if (bp_read_string_obj(buf, (size_t)off_tab, (size_t)koff, kbuf, sizeof(kbuf)) &&
            strcmp(kbuf, key) == 0) {
            uint64_t voff = get_be_n(buf + off_tab + vref * off_sz, off_sz);
            return bp_read_string_obj(buf, (size_t)off_tab, (size_t)voff, out, out_cap);
        }
    }
    return 0;
}

void ad_normalize_display_name(const char *src, char out[17]) {
    size_t o = 0;
    int prev_sp = 1;
    for (size_t i = 0; src && src[i] && o < 16; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c == '\'' || (c == 0xe2 && (unsigned char)src[i + 1] == 0x80 &&
                          ((unsigned char)src[i + 2] == 0x99 || (unsigned char)src[i + 2] == 0x98))) {
            if (c == 0xe2)
                i += 2;
            continue;
        }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_') {
            out[o++] = (char)((c >= 'a' && c <= 'z') ? (c - 32) : c);
            prev_sp = 0;
        } else if (c == ' ' || c == '.') {
            if (!prev_sp) {
                if (o < 15) {
                    out[o++] = ' ';
                    prev_sp = 1;
                } else {
                    break;
                }
            }
        }
    }
    while (o > 0 && out[o - 1] == ' ')
        o--;
    if (o == 0) {
        memcpy(out, "AIRDROP PEER", 13);
        return;
    }
    out[o] = '\0';
}

/* ============================================================================
 * 2. Portable ASCII odc cpio (070707), as read by macOS BOM
 * ========================================================================== */

static size_t cpio_write_entry(uint8_t *out, size_t cap, uint32_t ino, uint32_t mode,
                               uint32_t nlink, uint64_t fsize, const char *name) {
    size_t name_len = strlen(name) + 1; /* includes NUL */
    /* odc uses octal fields and no per-entry alignment. */
    if (fsize > 077777777777ULL || name_len > 0777777u || cap < 76 + name_len)
        return 0;
    int n = snprintf((char *)out, cap,
        "070707%06o%06o%06o%06o%06o%06o%06o%011o%06o%011llo",
        0u, ino, mode, 0u, 0u, nlink, 0u, 0u, (unsigned)name_len,
        (unsigned long long)fsize);
    if (n != 76) return 0;
    memcpy(out + 76, name, name_len);
    return 76 + name_len;
}

size_t ad_cpio_write_dir_dot(uint8_t *out, size_t cap) {
    return cpio_write_entry(out, cap, 1u, 0040755u, 2u, 0u, ".");
}

size_t ad_cpio_write_file_hdr(uint8_t *out, size_t cap, const char *file_name, uint64_t file_size) {
    char path[64];
    snprintf(path, sizeof(path), "./%s", file_name);
    return cpio_write_entry(out, cap, 2u, 0100644u, 1u, file_size, path);
}

size_t ad_cpio_write_trailer(uint8_t *out, size_t cap, uint64_t offset) {
    size_t n = cpio_write_entry(out, cap, 3u, 0u, 1u, 0u, "TRAILER!!!");
    size_t pad = (size_t)(-(offset + n) & 511u);
    if (!n || n + pad > cap) return 0;
    memset(out + n, 0, pad);
    return n + pad;
}

/* ============================================================================
 * 3. Apple dvzip & Raw /Upload Headers
 * ========================================================================== */

size_t ad_dvzip_encode_block(uint8_t *out, size_t out_cap,
                             const uint8_t *in, size_t in_len, int stored) {
    if (!out || !in || in_len == 0 || in_len > AD_DVZIP_BLOCK_SIZE)
        return 0;
    if (stored) {
        if (out_cap < 4 + in_len)
            return 0;
        put_be32(out, 0x80000000u | (uint32_t)in_len);
        memcpy(out + 4, in, in_len);
        return 4 + in_len;
    }
    if (out_cap < 4 + compressBound((uLong)in_len))
        return 0;
    uLongf zlen = (uLongf)(out_cap - 4);
    if (compress2(out + 4, &zlen, in, (uLong)in_len, Z_DEFAULT_COMPRESSION) != Z_OK)
        return 0;
    put_be32(out, (uint32_t)zlen);
    return 4 + (size_t)zlen;
}

size_t ad_format_upload_headers(char *out, size_t cap,
                                uint64_t total_bytes,
                                const char *pseudonym,
                                const char *push_token,
                                const char *transfer_id) {
    int n = snprintf(out, cap,
                     "POST /Upload HTTP/1.1\r\n"
                     "User-Agent: AirDrop/1.0\r\n"
                     "TotalBytes: %lu\r\n"
                     "Content-Type: application/x-dvzip\r\n"
                     "SenderPseudonym: %s\r\n"
                     "SenderPushToken: %s\r\n"
                     "TransferID: %s\r\n"
                     "Connection: keep-alive\r\n"
                     "Transfer-Encoding: chunked\r\n"
                     "\r\n",
                     (unsigned long)total_bytes, pseudonym, push_token, transfer_id);
    return (n > 0 && (size_t)n < cap) ? (size_t)n : 0;
}

/* ============================================================================
 * 4. mDNS _airdrop._tcp.local. Query & Response Parser
 * ========================================================================== */

size_t ad_mdns_build_ptr_query(uint8_t *out, size_t cap, uint16_t txid) {
    static const uint8_t qname[] = {
        8, '_','a','i','r','d','r','o','p',
        4, '_','t','c','p',
        5, 'l','o','c','a','l',
        0
    };
    size_t need = 12 + sizeof(qname) + 4;
    if (cap < need)
        return 0;
    memset(out, 0, 12);
    put_be16(out + 0, txid);
    put_be16(out + 4, 1); /* QDCOUNT = 1 */
    memcpy(out + 12, qname, sizeof(qname));
    put_be16(out + 12 + sizeof(qname), 12);     /* QTYPE = PTR */
    put_be16(out + 12 + sizeof(qname) + 2, 1);  /* QCLASS = IN */
    return need;
}

static size_t ad_mdns_build_name_query(uint8_t *out, size_t cap, const char *fqdn,
                                       uint16_t qtype, uint16_t txid) {
    if (!out || !fqdn || !fqdn[0] || cap < 20)
        return 0;
    memset(out, 0, 12);
    put_be16(out + 0, txid);
    put_be16(out + 4, 1); /* QDCOUNT = 1 */
    size_t pos = 12;
    const char *p = fqdn;
    while (*p) {
        while (*p == '.')
            p++;
        if (!*p)
            break;
        const char *dot = strchr(p, '.');
        size_t llen = dot ? (size_t)(dot - p) : strlen(p);
        if (llen == 0 || llen > 63 || pos + 1 + llen + 5 > cap)
            return 0;
        out[pos++] = (uint8_t)llen;
        memcpy(out + pos, p, llen);
        pos += llen;
        if (!dot)
            break;
        p = dot + 1;
    }
    if (pos == 12 || pos + 5 > cap)
        return 0;
    out[pos++] = 0;
    put_be16(out + pos, qtype);
    put_be16(out + pos + 2, 1);  /* QCLASS = IN */
    return pos + 4;
}

size_t ad_mdns_build_srv_query(uint8_t *out, size_t cap, const char *service_fqdn, uint16_t txid) {
    return ad_mdns_build_name_query(out, cap, service_fqdn, 33u, txid);
}

size_t ad_mdns_build_aaaa_query(uint8_t *out, size_t cap, const char *host_fqdn) {
    return ad_mdns_build_name_query(out, cap, host_fqdn, 28u, 0u);
}

static int dns_read_name(const uint8_t *pkt, size_t len, size_t *pos,
                         char *out, size_t out_cap) {
    size_t cur = *pos;
    size_t o = 0;
    int jumped = 0;
    int hops = 0;
    while (cur < len && hops < 32) {
        uint8_t b = pkt[cur];
        if (b == 0) {
            if (!jumped)
                *pos = cur + 1;
            if (o > 0 && out[o - 1] == '.')
                o--;
            if (out_cap)
                out[o] = '\0';
            return 1;
        }
        if ((b & 0xc0u) == 0xc0u) {
            if (cur + 1 >= len)
                return 0;
            uint16_t ptr = (uint16_t)(((b & 0x3fu) << 8) | pkt[cur + 1]);
            if (ptr >= len)
                return 0;
            if (!jumped)
                *pos = cur + 2;
            cur = ptr;
            jumped = 1;
            hops++;
            continue;
        }
        if (b & 0xc0u)
            return 0;
        cur++;
        if (cur + b > len)
            return 0;
        if (o + b + 2 < out_cap) {
            memcpy(out + o, pkt + cur, b);
            o += b;
            out[o++] = '.';
        }
        cur += b;
    }
    return 0;
}

static struct ad_mdns_peer *find_or_add_peer(struct ad_mdns_peer *peers, int *cnt, int max_p,
                                             const char *instance) {
    for (int i = 0; i < *cnt; i++) {
        if (strcasecmp(peers[i].instance, instance) == 0)
            return &peers[i];
    }
    if (*cnt >= max_p)
        return NULL;
    struct ad_mdns_peer *p = &peers[(*cnt)++];
    memset(p, 0, sizeof(*p));
    snprintf(p->instance, sizeof(p->instance), "%s", instance);
    return p;
}

int ad_mdns_parse_response(const uint8_t *pkt, size_t len,
                           struct ad_mdns_peer *peers, int *peer_count, int max_peers) {
    if (!pkt || len < 12 || !peers || !peer_count)
        return -1;
    uint16_t flags = get_be16(pkt + 2);
    if (!(flags & 0x8000u))
        return 0; /* not a response */
    uint16_t qd = get_be16(pkt + 4);
    uint16_t an = get_be16(pkt + 6);
    uint16_t ns = get_be16(pkt + 8);
    uint16_t ar = get_be16(pkt + 10);

    size_t pos = 12;
    char name[128];
    for (uint16_t i = 0; i < qd; i++) {
        if (!dns_read_name(pkt, len, &pos, name, sizeof(name)) || pos + 4 > len)
            return -1;
        pos += 4;
    }

    uint32_t total_rr = (uint32_t)an + ns + ar;
    /* Two passes: first PTR/SRV/TXT, then AAAA (so target hostnames are known regardless of RR order) */
    size_t rr_start = pos;
    for (int pass = 0; pass < 2; pass++) {
        pos = rr_start;
        for (uint32_t i = 0; i < total_rr; i++) {
            if (!dns_read_name(pkt, len, &pos, name, sizeof(name)) || pos + 10 > len)
                return -1;
            uint16_t rtype = get_be16(pkt + pos);
            uint16_t rdlen = get_be16(pkt + pos + 8);
            pos += 10;
            if (pos + rdlen > len)
                return -1;
            size_t rdata = pos;
            size_t next_pos = pos + rdlen;

            if (pass == 0) {
                if (rtype == 12 && strcasecmp(name, "_airdrop._tcp.local") == 0) {
                    size_t rp = rdata;
                    char inst[128];
                    if (dns_read_name(pkt, len, &rp, inst, sizeof(inst)))
                        (void)find_or_add_peer(peers, peer_count, max_peers, inst);
                } else if (rtype == 33 && rdlen >= 7 && strstr(name, "_airdrop._tcp.local")) {
                    uint16_t port = get_be16(pkt + rdata + 4);
                    size_t rp = rdata + 6;
                    char target[128];
                    if (dns_read_name(pkt, len, &rp, target, sizeof(target))) {
                        struct ad_mdns_peer *p = find_or_add_peer(peers, peer_count, max_peers, name);
                        if (p) {
                            p->port = port;
                            p->has_srv = 1;
                            snprintf(p->target, sizeof(p->target), "%s", target);
                        }
                    }
                } else if (rtype == 16 && strstr(name, "_airdrop._tcp.local")) {
                    struct ad_mdns_peer *p = find_or_add_peer(peers, peer_count, max_peers, name);
                    if (p) {
                        size_t tp = rdata;
                        while (tp < next_pos) {
                            uint8_t tl = pkt[tp++];
                            if (tp + tl > next_pos)
                                break;
                            if (tl > 6 && memcmp(pkt + tp, "flags=", 6) == 0) {
                                char fbuf[24];
                                size_t fl = ((size_t)(tl - 6u) < sizeof(fbuf) - 1) ? (size_t)(tl - 6u) : (sizeof(fbuf) - 1);
                                memcpy(fbuf, pkt + tp + 6, fl);
                                fbuf[fl] = '\0';
                                p->flags = (uint32_t)strtoul(fbuf, NULL, 10);
                            }
                            tp += tl;
                        }
                    }
                }
            } else {
                if (rtype == 28 && rdlen == 16) { /* AAAA */
                    for (int k = 0; k < *peer_count; k++) {
                        if (peers[k].has_srv && strcasecmp(peers[k].target, name) == 0) {
                            /* Prefer link-local fe80:: */
                            if (!peers[k].has_aaaa || (pkt[rdata] == 0xfe && (pkt[rdata + 1] & 0xc0u) == 0x80u)) {
                                memcpy(peers[k].ipv6, pkt + rdata, 16);
                                peers[k].has_aaaa = 1;
                            }
                        }
                    }
                }
            }
            pos = next_pos;
        }
    }
    return *peer_count;
}
