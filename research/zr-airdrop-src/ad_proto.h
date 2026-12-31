#ifndef AD_PROTO_H
#define AD_PROTO_H

#include <stddef.h>
#include <stdint.h>

/* ---- Binary Plist (bplist00) ---- */
size_t ad_bplist_build_discover(uint8_t *out, size_t cap);
size_t ad_bplist_build_discover_padded(uint8_t *out, size_t cap, size_t pad_bytes);
size_t ad_bplist_build_ask(uint8_t *out, size_t cap,
                           const char *sender_name,
                           const char *sender_model,
                           const char *sender_id,
                           const char *transfer_uuid,
                           const char *file_name);
size_t ad_bplist_build_ask_icon(uint8_t *out, size_t cap,
                                const char *sender_name,
                                const char *sender_model,
                                const char *sender_id,
                                const char *transfer_uuid,
                                const char *file_name,
                                const uint8_t *icon_jpg,
                                size_t icon_len);

/* Extracts UTF-8 string value for a given ASCII key in a bplist00 root dict.
 * Converts UTF-16BE values to ASCII/UTF-8 best-effort. Returns 1 if found, 0 otherwise. */
int ad_bplist_find_string(const uint8_t *buf, size_t len, const char *key,
                          char *out, size_t out_cap);

/* Normalizes a receiver display name into uppercase ASCII <= 16 chars for SHARE55 LCD. */
void ad_normalize_display_name(const char *src, char out[17]);

/* ---- Portable ASCII odc cpio (070707) ---- */
/* Writes header for directory "." (mode 0040755) or regular file "./<name>" (mode 0100644). */
size_t ad_cpio_write_dir_dot(uint8_t *out, size_t cap);
size_t ad_cpio_write_file_hdr(uint8_t *out, size_t cap, const char *file_name, uint64_t file_size);
size_t ad_cpio_write_trailer(uint8_t *out, size_t cap, uint64_t offset);

/* ---- Apple dvzip (128 KiB blocks, 4-byte BE header) ---- */
#define AD_DVZIP_BLOCK_SIZE (128u * 1024u)
/* Encodes one block (<= 128 KiB). If stored != 0, writes uncompressed STORED block (bit 31 set).
 * Otherwise writes zlib-compressed block (bit 31 clear). Returns bytes written, or 0 on error. */
size_t ad_dvzip_encode_block(uint8_t *out, size_t out_cap,
                             const uint8_t *in, size_t in_len, int stored);

/* ---- Apple /Upload raw HTTP/1.1 headers (exact order, no Host/Accept-Encoding) ---- */
size_t ad_format_upload_headers(char *out, size_t cap,
                                uint64_t total_bytes,
                                const char *pseudonym,
                                const char *push_token,
                                const char *transfer_id);

/* ---- mDNS _airdrop._tcp.local. ---- */
size_t ad_mdns_build_ptr_query(uint8_t *out, size_t cap, uint16_t txid);
size_t ad_mdns_build_srv_query(uint8_t *out, size_t cap, const char *service_fqdn, uint16_t txid);
size_t ad_mdns_build_aaaa_query(uint8_t *out, size_t cap, const char *host_fqdn);

struct ad_mdns_peer {
    char instance[64];
    char target[128];
    uint16_t port;
    uint32_t flags;
    uint8_t has_srv;
    uint8_t has_aaaa;
    uint8_t ipv6[16];
};

/* Parses an mDNS response packet and updates up to max_peers entries.
 * Returns number of peers updated/present, or -1 on malformed header. */
int ad_mdns_parse_response(const uint8_t *pkt, size_t len,
                           struct ad_mdns_peer *peers, int *peer_count, int max_peers);

#endif /* AD_PROTO_H */
