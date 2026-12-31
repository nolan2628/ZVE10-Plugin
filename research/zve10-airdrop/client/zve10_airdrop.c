/*
 * zve10_airdrop.c - Standalone static ARMv7 Apple AirDrop client for Sony ZV-E10.
 *
 * Uses BearSSL (TLS 1.2 + self-signed P-256 client cert) + zr-airdrop's ad_proto.c
 * (mDNS _airdrop._tcp.local., bplist00 /Discover & /Ask, cpio 070707 + STORED dvzip /Upload)
 * over the awdl0 IPv6 link-local interface created by owl.elf.
 *
 * Usage:
 *   zve10_airdrop.elf scan [seconds]
 *   zve10_airdrop.elf send <file.jpg> [peer_name_substr]
 */
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <net/if.h>
#include <linux/if_packet.h>
#include <netinet/in.h>
#include <netinet/icmp6.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "bearssl.h"
#include "ad_proto.h"
#include "client_cert.h"
#include "tjpgd.h"
#include "openjpeg.h"

/* ---- Pin OWL sync & channel sequence strictly to the active AirDrop target peer ---- */
static void pin_owl_target_ipv6(const uint8_t ipv6[16]) {
    if (!ipv6 || ipv6[0] != 0xfeu || (ipv6[1] & 0xc0u) != 0x80u ||
        ipv6[11] != 0xffu || ipv6[12] != 0xfeu) {
        return;
    }
    uint8_t mac[6];
    mac[0] = (uint8_t)(ipv6[8] ^ 0x02u);
    mac[1] = ipv6[9];
    mac[2] = ipv6[10];
    mac[3] = ipv6[13];
    mac[4] = ipv6[14];
    mac[5] = ipv6[15];
    if ((mac[0] | mac[1] | mac[2] | mac[3] | mac[4] | mac[5]) == 0u)
        return;

    uint8_t cur[6];
    int cfd = open("/tmp/zve10_ad/owl_target", O_RDONLY | O_CLOEXEC);
    ssize_t cr = (cfd >= 0) ? read(cfd, cur, 6) : -1;
    if (cfd >= 0) close(cfd);
    if (cr == 6 && memcmp(cur, mac, 6) == 0)
        return;

    int fd = open("/tmp/zve10_ad/.owl_target.tmp", O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd >= 0) {
        if (write(fd, mac, 6) == 6) {
            close(fd);
            if (rename("/tmp/zve10_ad/.owl_target.tmp", "/tmp/zve10_ad/owl_target") == 0) {
                /* Give owl.elf one AW tick (~35ms) to lock clock & channel sequence before SYN */
                usleep(35000);
                return;
            }
        } else {
            close(fd);
        }
        (void)unlink("/tmp/zve10_ad/.owl_target.tmp");
    }
}

static void unpin_owl_target(void) {
    (void)unlink("/tmp/zve10_ad/owl_target");
    (void)unlink("/tmp/zve10_ad/.owl_target.tmp");
}

/* ---- Tune Linux 3.0.27 kernel TCP buffers (runs as root on ZV-E10) ---- */
static void write_sysctl_str(const char *path, const char *val) {
    int fd = open(path, O_WRONLY);
    if (fd >= 0) {
        (void)write(fd, val, strlen(val));
        close(fd);
    }
}

static void tune_tcp_sysctls(void) {
    static int done = 0;
    if (done) return;
    done = 1;
    write_sysctl_str("/proc/sys/net/core/wmem_max", "2097152\n");
    write_sysctl_str("/proc/sys/net/core/rmem_max", "2097152\n");
    write_sysctl_str("/proc/sys/net/core/wmem_default", "262144\n");
    write_sysctl_str("/proc/sys/net/core/rmem_default", "262144\n");
    write_sysctl_str("/proc/sys/net/ipv4/tcp_wmem", "4096 262144 2097152\n");
    write_sysctl_str("/proc/sys/net/ipv4/tcp_rmem", "4096 262144 2097152\n");
    write_sysctl_str("/proc/sys/net/ipv4/tcp_window_scaling", "1\n");
    write_sysctl_str("/proc/sys/net/ipv4/tcp_sack", "1\n");
    write_sysctl_str("/proc/sys/net/ipv4/tcp_timestamps", "1\n");
    write_sysctl_str("/proc/sys/net/ipv4/tcp_slow_start_after_idle", "0\n");
}

/* Pulse BLE Continuity 0x05 with fresh rotated RPA in background (<10ms) */
static void pulse_ble_wake_async(void) {
    while (waitpid(-1, NULL, WNOHANG) > 0) {}
    if (access("/tmp/zve10_ad/zve10_ad_probe.elf", X_OK) != 0) return;
    pid_t pid = fork();
    if (pid == 0) {
        int dn = open("/dev/null", O_RDWR);
        if (dn >= 0) {
            dup2(dn, 0); dup2(dn, 1); dup2(dn, 2);
            if (dn > 2) close(dn);
        }
        const char *const argv[] = {
            "/tmp/zve10_ad/zve10_ad_probe.elf", "ble-fast", "9", "17", "7", "16", "1", NULL
        };
        execv(argv[0], (char *const *)argv);
        _exit(127);
    }
}

/* ---- Random bytes via /dev/urandom ---- */
static void get_rand_bytes(uint8_t *out, size_t n) {
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd >= 0) {
        size_t off = 0;
        while (off < n) {
            ssize_t r = read(fd, out + off, n - off);
            if (r <= 0) break;
            off += (size_t)r;
        }
        close(fd);
        if (off == n) return;
    }
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    uint32_t s = (uint32_t)(ts.tv_nsec ^ ts.tv_sec ^ getpid());
    for (size_t i = 0; i < n; i++) {
        s = s * 1664525u + 1013904223u;
        out[i] = (uint8_t)(s >> 24);
    }
}

/* ---- BearSSL No-Verify X.509 engine (extracts EE public key, accepts self-signed Apple certs) ---- */
typedef struct {
    const br_x509_class *vtable;
    br_x509_decoder_context dc;
    int cert_idx;
    int has_pkey;
} noverify_x509_ctx;

static void nv_start_chain(const br_x509_class **ctx, const char *server_name) {
    (void)server_name;
    noverify_x509_ctx *x = (noverify_x509_ctx *)ctx;
    x->cert_idx = 0;
    x->has_pkey = 0;
}

static void nv_start_cert(const br_x509_class **ctx, uint32_t length) {
    (void)length;
    noverify_x509_ctx *x = (noverify_x509_ctx *)ctx;
    if (x->cert_idx == 0) {
        br_x509_decoder_init(&x->dc, NULL, NULL);
    }
}

static void nv_append(const br_x509_class **ctx, const unsigned char *buf, size_t len) {
    noverify_x509_ctx *x = (noverify_x509_ctx *)ctx;
    if (x->cert_idx == 0) {
        br_x509_decoder_push(&x->dc, buf, len);
    }
}

static void nv_end_cert(const br_x509_class **ctx) {
    noverify_x509_ctx *x = (noverify_x509_ctx *)ctx;
    if (x->cert_idx == 0) {
        if (br_x509_decoder_last_error(&x->dc) == 0 &&
            br_x509_decoder_get_pkey(&x->dc) != NULL) {
            x->has_pkey = 1;
        }
    }
    x->cert_idx++;
}

static unsigned nv_end_chain(const br_x509_class **ctx) {
    noverify_x509_ctx *x = (noverify_x509_ctx *)ctx;
    return x->has_pkey ? 0 : BR_ERR_X509_NOT_TRUSTED;
}

static const br_x509_pkey *nv_get_pkey(const br_x509_class *const *ctx, unsigned *usages) {
    const noverify_x509_ctx *x = (const noverify_x509_ctx *)ctx;
    if (!x->has_pkey) return NULL;
    if (usages) *usages = BR_KEYTYPE_KEYX | BR_KEYTYPE_SIGN;
    return br_x509_decoder_get_pkey((br_x509_decoder_context *)&x->dc);
}

static const br_x509_class nv_x509_vtable = {
    sizeof(noverify_x509_ctx),
    nv_start_chain,
    nv_start_cert,
    nv_append,
    nv_end_cert,
    nv_end_chain,
    nv_get_pkey,
};

/* ---- BearSSL socket I/O wrapper ---- */
struct tls_conn {
    int fd;
    br_ssl_client_context sc;
    noverify_x509_ctx xc;
    unsigned char iobuf[BR_SSL_BUFSIZE_BIDI];
    br_sslio_context ioc;
    br_x509_certificate client_cert;
    br_ec_private_key client_sk;
};

static int sock_read_cb(void *ctx, unsigned char *buf, size_t len) {
    int fd = *(int *)ctx;
    for (;;) {
        ssize_t r = read(fd, buf, len);
        if (r > 0) return (int)r;
        if (r < 0 && errno == EINTR) continue;
        return -1;
    }
}

static int sock_write_cb(void *ctx, const unsigned char *buf, size_t len) {
    int fd = *(int *)ctx;
    for (;;) {
        ssize_t w = write(fd, buf, len);
        if (w > 0) return (int)w;
        if (w < 0 && errno == EINTR) continue;
        return -1;
    }
}

/* Fast ARMv7 Cortex-A5 ChaCha20: keeps all 16 words in registers, 32-bit word XOR, zero memcpy */
static inline uint32_t rotl32(uint32_t v, int c) {
    return (v << c) | (v >> (32 - c));
}
static inline uint32_t rd32le(const uint8_t *p) {
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}
static inline void wr32le(uint8_t *p, uint32_t v) {
    memcpy(p, &v, 4);
}
static uint32_t zve10_chacha20_fast_run(const void *key, const void *iv,
                                        uint32_t cc, void *data, size_t len) {
    const uint8_t *kb = (const uint8_t *)key;
    const uint8_t *ib = (const uint8_t *)iv;
    uint8_t *buf = (uint8_t *)data;
    const uint32_t k0 = rd32le(kb +  0), k1 = rd32le(kb +  4);
    const uint32_t k2 = rd32le(kb +  8), k3 = rd32le(kb + 12);
    const uint32_t k4 = rd32le(kb + 16), k5 = rd32le(kb + 20);
    const uint32_t k6 = rd32le(kb + 24), k7 = rd32le(kb + 28);
    const uint32_t n0 = rd32le(ib +  0), n1 = rd32le(ib +  4), n2 = rd32le(ib + 8);

    while (len > 0) {
        uint32_t x0  = 0x61707865u, x1  = 0x3320646eu, x2  = 0x79622d32u, x3  = 0x6b206574u;
        uint32_t x4  = k0, x5  = k1, x6  = k2, x7  = k3;
        uint32_t x8  = k4, x9  = k5, x10 = k6, x11 = k7;
        uint32_t x12 = cc, x13 = n0, x14 = n1, x15 = n2;
        for (int i = 0; i < 10; i++) {
            #define QR(a,b,c,d) \
                a += b; d ^= a; d = rotl32(d, 16); \
                c += d; b ^= c; b = rotl32(b, 12); \
                a += b; d ^= a; d = rotl32(d,  8); \
                c += d; b ^= c; b = rotl32(b,  7)
            QR(x0, x4,  x8, x12);
            QR(x1, x5,  x9, x13);
            QR(x2, x6, x10, x14);
            QR(x3, x7, x11, x15);
            QR(x0, x5, x10, x15);
            QR(x1, x6, x11, x12);
            QR(x2, x7,  x8, x13);
            QR(x3, x4,  x9, x14);
            #undef QR
        }
        x0  += 0x61707865u; x1  += 0x3320646eu; x2  += 0x79622d32u; x3  += 0x6b206574u;
        x4  += k0; x5  += k1; x6  += k2; x7  += k3;
        x8  += k4; x9  += k5; x10 += k6; x11 += k7;
        x12 += cc; x13 += n0; x14 += n1; x15 += n2;
        cc++;
        if (len >= 64) {
            wr32le(buf +  0, rd32le(buf +  0) ^ x0);  wr32le(buf +  4, rd32le(buf +  4) ^ x1);
            wr32le(buf +  8, rd32le(buf +  8) ^ x2);  wr32le(buf + 12, rd32le(buf + 12) ^ x3);
            wr32le(buf + 16, rd32le(buf + 16) ^ x4);  wr32le(buf + 20, rd32le(buf + 20) ^ x5);
            wr32le(buf + 24, rd32le(buf + 24) ^ x6);  wr32le(buf + 28, rd32le(buf + 28) ^ x7);
            wr32le(buf + 32, rd32le(buf + 32) ^ x8);  wr32le(buf + 36, rd32le(buf + 36) ^ x9);
            wr32le(buf + 40, rd32le(buf + 40) ^ x10); wr32le(buf + 44, rd32le(buf + 44) ^ x11);
            wr32le(buf + 48, rd32le(buf + 48) ^ x12); wr32le(buf + 52, rd32le(buf + 52) ^ x13);
            wr32le(buf + 56, rd32le(buf + 56) ^ x14); wr32le(buf + 60, rd32le(buf + 60) ^ x15);
            buf += 64;
            len -= 64;
        } else {
            uint32_t outw[16] = { x0,x1,x2,x3,x4,x5,x6,x7,x8,x9,x10,x11,x12,x13,x14,x15 };
            const uint8_t *ob = (const uint8_t *)outw;
            for (size_t u = 0; u < len; u++) buf[u] ^= ob[u];
            break;
        }
    }
    return cc;
}

static int tls_connect_peer_mode(const uint8_t ipv6[16], uint16_t port, int timeout_sec,
                                 int chacha_only, struct tls_conn **out_conn) {
    unsigned int ifidx = if_nametoindex("awdl0");
    if (!ifidx) {
        fprintf(stderr, "awdl0 interface not found\n");
        return -1;
    }
    int fd = socket(AF_INET6, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return -1;

    tune_tcp_sysctls();
    struct timeval tv = { timeout_sec, 0 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    int sndbuf = 262144;
    int rcvbuf = 131072;
    setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof(sndbuf));
    setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof(rcvbuf));
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));

    struct sockaddr_in6 sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin6_family = AF_INET6;
    sa.sin6_port = htons(port);
    memcpy(sa.sin6_addr.s6_addr, ipv6, 16);
    sa.sin6_scope_id = ifidx;

    int fl = fcntl(fd, F_GETFL, 0);
    if (fl >= 0) fcntl(fd, F_SETFL, fl | O_NONBLOCK);
    int crc = connect(fd, (struct sockaddr *)&sa, sizeof(sa));
    if (crc < 0) {
        if (errno != EINPROGRESS) {
            close(fd);
            return -1;
        }
        struct pollfd pfd = { fd, POLLOUT, 0 };
        int pr = poll(&pfd, 1, timeout_sec * 1000);
        int soerr = -1;
        socklen_t sl = sizeof(soerr);
        if (pr <= 0 || getsockopt(fd, SOL_SOCKET, SO_ERROR, &soerr, &sl) != 0 || soerr != 0) {
            if (pr == 0) errno = ETIMEDOUT;
            else if (soerr > 0) errno = soerr;
            fprintf(stderr, "  TCP connect failed: %s (pr=%d soerr=%d)\n", strerror(errno), pr, soerr);
            close(fd);
            return -1;
        }
    }
    if (fl >= 0) fcntl(fd, F_SETFL, fl);

    struct tls_conn *c = (struct tls_conn *)calloc(1, sizeof(*c));
    if (!c) { close(fd); return -1; }
    c->fd = fd;

    br_x509_minimal_context dummy_xc;
    br_ssl_client_init_full(&c->sc, &dummy_xc, NULL, 0);
    /* Force ChaCha20-Poly1305 first so Apple Silicon macOS (which prefers AES-GCM via server
     * order!) cannot downgrade our Cortex-A5 to slow software AES-GCM! */
    static const uint16_t k_chacha_suites[] = {
        BR_TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256,
        BR_TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256,
    };
    static const uint16_t k_full_suites[] = {
        BR_TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256,
        BR_TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256,
        BR_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256,
        BR_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,
        BR_TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384,
        BR_TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384,
        BR_TLS_ECDHE_ECDSA_WITH_AES_128_CBC_SHA256,
        BR_TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA256,
        BR_TLS_ECDHE_ECDSA_WITH_AES_128_CBC_SHA,
        BR_TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA,
    };
    if (chacha_only) {
        br_ssl_engine_set_suites(&c->sc.eng, k_chacha_suites,
                                 sizeof(k_chacha_suites) / sizeof(k_chacha_suites[0]));
    } else {
        br_ssl_engine_set_suites(&c->sc.eng, k_full_suites,
                                 sizeof(k_full_suites) / sizeof(k_full_suites[0]));
    }
    /* Wire ARMv7-accelerated ChaCha20 + hardware-umull Poly1305 + fast table AES fallback! */
    br_ssl_engine_set_chacha20(&c->sc.eng, &zve10_chacha20_fast_run);
    br_ssl_engine_set_poly1305(&c->sc.eng, &br_poly1305_ctmul_run);
    br_ssl_engine_set_aes_ctr(&c->sc.eng, &br_aes_big_ctr_vtable);
    br_ssl_engine_set_ghash(&c->sc.eng, &br_ghash_ctmul);

    c->xc.vtable = &nv_x509_vtable;
    br_ssl_engine_set_x509(&c->sc.eng, &c->xc.vtable);

    /* Inject entropy */
    uint8_t seed[32];
    get_rand_bytes(seed, sizeof(seed));
    br_ssl_engine_inject_entropy(&c->sc.eng, seed, sizeof(seed));

    /* Set self-signed P-256 client certificate (AirDrop mutual TLS) */
    c->client_cert.data = (unsigned char *)ZVE10_CERT_DER;
    c->client_cert.data_len = sizeof(ZVE10_CERT_DER);
    c->client_sk.curve = BR_EC_secp256r1;
    c->client_sk.x = (unsigned char *)ZVE10_EC_PRIV_KEY;
    c->client_sk.xlen = sizeof(ZVE10_EC_PRIV_KEY);
    br_ssl_client_set_single_ec(&c->sc, &c->client_cert, 1, &c->client_sk,
                                BR_KEYTYPE_SIGN, BR_KEYTYPE_EC,
                                br_ec_get_default(), br_ecdsa_sign_asn1_get_default());

    br_ssl_engine_set_buffer(&c->sc.eng, c->iobuf, sizeof(c->iobuf), 1);
    br_ssl_client_reset(&c->sc, NULL, 0);
    br_sslio_init(&c->ioc, &c->sc.eng, sock_read_cb, &c->fd, sock_write_cb, &c->fd);

    if (br_sslio_flush(&c->ioc) != 0) {
        int err = br_ssl_engine_last_error(&c->sc.eng);
        fprintf(stderr, "TLS handshake failed (chacha_only=%d br_err=%d)\n", chacha_only, err);
        close(fd);
        free(c);
        return -1;
    }
    *out_conn = c;
    return 0;
}

static int tls_connect_peer(const uint8_t ipv6[16], uint16_t port, int timeout_sec,
                            struct tls_conn **out_conn) {
    if (tls_connect_peer_mode(ipv6, port, timeout_sec, 1, out_conn) == 0)
        return 0;
    return tls_connect_peer_mode(ipv6, port, timeout_sec, 0, out_conn);
}

static void tls_close_peer(struct tls_conn *c) {
    if (!c) return;
    br_sslio_close(&c->ioc);
    close(c->fd);
    free(c);
}

static int tls_write_all(struct tls_conn *c, const void *buf, size_t len) {
    if (br_sslio_write_all(&c->ioc, buf, len) != 0) return -1;
    return br_sslio_flush(&c->ioc);
}

/* ---- HTTP/1.1 response reader (handles chunked & Content-Length) ---- */
struct ad_input {
    struct tls_conn *c;
    unsigned char data[4096];
    size_t pos, end;
};

static int ad_take(struct ad_input *in, unsigned char *dst, size_t n) {
    while (n) {
        if (in->pos == in->end) {
            int r = br_sslio_read(&in->c->ioc, in->data, sizeof(in->data));
            if (r <= 0) return -1;
            in->pos = 0;
            in->end = (size_t)r;
        }
        size_t k = in->end - in->pos;
        if (k > n) k = n;
        if (dst) { memcpy(dst, in->data + in->pos, k); dst += k; }
        in->pos += k;
        n -= k;
    }
    return 0;
}

static int ad_line(struct ad_input *in, char *line, size_t cap) {
    for (size_t i = 0; i < cap; i++) {
        unsigned char ch;
        if (ad_take(in, &ch, 1) || !ch || ch == '\n') return -1;
        if (ch == '\r') {
            line[i] = 0;
            return (ad_take(in, &ch, 1) || ch != '\n') ? -1 : 0;
        }
        line[i] = (char)ch;
    }
    return -1;
}

static int ad_length(const char *p, unsigned base, size_t *out) {
    while (*p == ' ' || *p == '\t') p++;
    const char *start = p;
    size_t n = 0;
    for (;;) {
        unsigned d;
        if (*p >= '0' && *p <= '9') d = (unsigned)(*p - '0');
        else if (*p >= 'a' && *p <= 'f') d = (unsigned)(*p - 'a' + 10);
        else if (*p >= 'A' && *p <= 'F') d = (unsigned)(*p - 'A' + 10);
        else break;
        if (d >= base || n > (16777216u - d) / base) return -1;
        n = n * base + d;
        p++;
    }
    if (p == start) return -1;
    *out = n;
    return 0;
}

static int http_read_response(struct tls_conn *c, int *http_status,
                              uint8_t *body, size_t body_cap, size_t *body_len) {
    struct ad_input in;
    memset(&in, 0, sizeof(in));
    in.c = c;
    char line[4096];
    size_t n = 0, total = 0, kept = 0;
    int chunked = 0, have_len = 0;
    if (body_len) *body_len = 0;
    if (!body) body_cap = 0;

    for (unsigned count = 0; ; count++) {
        if (count >= 5 || ad_line(&in, line, sizeof(line)) ||
            strncmp(line, "HTTP/1.", 7) || strlen(line) < 12 || line[8] != ' ')
            return -1;
        *http_status = atoi(line + 9);
        chunked = have_len = 0;
        n = 0;
        for (unsigned h = 0; ; h++) {
            if (h >= 128 || ad_line(&in, line, sizeof(line))) return -1;
            if (!line[0]) break;
            if (!strncasecmp(line, "Content-Length:", 15)) {
                if (ad_length(line + 15, 10, &n)) return -1;
                have_len = 1;
            } else if (!strncasecmp(line, "Transfer-Encoding:", 18)) {
                char *p = line + 18;
                while (*p == ' ' || *p == '\t') p++;
                if (!strncasecmp(p, "chunked", 7)) chunked = 1;
            }
        }
        if (*http_status >= 200) break;
    }
    if (*http_status == 204 || *http_status == 304) return 0;
    do {
        if (chunked) {
            if (ad_line(&in, line, sizeof(line)) || ad_length(line, 16, &n)) return -1;
            if (!n) {
                for (unsigned t = 0; ; t++) {
                    if (t >= 128 || ad_line(&in, line, sizeof(line))) return -1;
                    if (!line[0]) break;
                }
                break;
            }
        }
        if (n > 16777216u - total) return -1;
        size_t copy = n < body_cap - kept ? n : body_cap - kept;
        if ((copy && ad_take(&in, body + kept, copy)) || ad_take(&in, NULL, n - copy)) return -1;
        total += n;
        kept += copy;
        if (chunked && (ad_line(&in, line, sizeof(line)) || line[0])) return -1;
    } while (chunked);
    if (body_len) *body_len = kept;
    return 0;
}

static int send_post_plist(struct tls_conn *c, const char *path, const uint8_t *plist, size_t plen,
                           int *http_status, uint8_t *resp, size_t resp_cap, size_t *resp_len) {
    char hdr[512];
    int n = snprintf(hdr, sizeof(hdr),
                     "POST %s HTTP/1.1\r\n"
                     "Content-Type: application/octet-stream\r\n"
                     "Connection: keep-alive\r\n"
                     "Accept: */*\r\n"
                     "User-Agent: AirDrop/1.0\r\n"
                     "Accept-Language: en-us\r\n"
                     "Content-Length: %lu\r\n"
                     "\r\n",
                     path, (unsigned long)plen);
    if (n <= 0 || tls_write_all(c, hdr, (size_t)n) != 0) return -1;
    if (plen && tls_write_all(c, plist, plen) != 0) return -1;
    return http_read_response(c, http_status, resp, resp_cap, resp_len);
}

static int tls_write_http_chunk(struct tls_conn *c, const uint8_t *data, size_t len) {
    if (!len) return 0;
    char pre[32];
    int n = snprintf(pre, sizeof(pre), "%lx\r\n", (unsigned long)len);
    if (n <= 0 || br_sslio_write_all(&c->ioc, pre, (size_t)n) != 0) return -1;
    if (br_sslio_write_all(&c->ioc, data, len) != 0) return -1;
    if (br_sslio_write_all(&c->ioc, "\r\n", 2) != 0) return -1;
    /* Do NOT force br_sslio_flush() per chunk: BearSSL naturally flushes full 16 KiB TLS records! */
    return 0;
}

/* ---- mDNS discovery on awdl0 ---- */
static int open_mdns_sock(void) {
    unsigned int ifidx = if_nametoindex("awdl0");
    if (!ifidx) return -1;
    int fd = socket(AF_INET6, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_UDP);
    if (fd < 0) return -1;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &one, sizeof(one));

    struct sockaddr_in6 bind_sa;
    memset(&bind_sa, 0, sizeof(bind_sa));
    bind_sa.sin6_family = AF_INET6;
    bind_sa.sin6_port = htons(5353);
    (void)bind(fd, (struct sockaddr *)&bind_sa, sizeof(bind_sa));

    int hops = 255;
    setsockopt(fd, IPPROTO_IPV6, IPV6_MULTICAST_HOPS, &hops, sizeof(hops));
    setsockopt(fd, IPPROTO_IPV6, IPV6_UNICAST_HOPS, &hops, sizeof(hops));
    int loop = 0;
    setsockopt(fd, IPPROTO_IPV6, IPV6_MULTICAST_LOOP, &loop, sizeof(loop));
    setsockopt(fd, IPPROTO_IPV6, IPV6_MULTICAST_IF, &ifidx, sizeof(ifidx));
    struct ipv6_mreq mreq;
    memset(&mreq, 0, sizeof(mreq));
    inet_pton(AF_INET6, "ff02::fb", &mreq.ipv6mr_multiaddr);
    mreq.ipv6mr_interface = ifidx;
    if (setsockopt(fd, IPPROTO_IPV6, IPV6_ADD_MEMBERSHIP, &mreq, sizeof(mreq)) < 0)
        fprintf(stderr, "IPV6_ADD_MEMBERSHIP err=%s\n", strerror(errno));
    return fd;
}

static void send_mdns_ptr_to(int fd, const struct in6_addr *addr, int qu_bit, uint16_t txid) {
    uint8_t q[64];
    size_t qlen = ad_mdns_build_ptr_query(q, sizeof(q), txid);
    if (!qlen) return;
    if (qu_bit && qlen >= 2) {
        q[qlen - 2] |= 0x80u; /* RFC 6762 QU (Unicast-Response) bit */
    }
    struct sockaddr_in6 dst;
    memset(&dst, 0, sizeof(dst));
    dst.sin6_family = AF_INET6;
    dst.sin6_port = htons(5353);
    dst.sin6_addr = *addr;
    dst.sin6_scope_id = if_nametoindex("awdl0");
    ssize_t wr = sendto(fd, q, qlen, 0, (struct sockaddr *)&dst, sizeof(dst));
    if (wr < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
        fprintf(stderr, "send_mdns_ptr_to err=%s\n", strerror(errno));
}

static void send_mdns_ptr(int fd) {
    struct in6_addr mcast;
    inet_pton(AF_INET6, "ff02::fb", &mcast);
    send_mdns_ptr_to(fd, &mcast, 0, 0);
    send_mdns_ptr_to(fd, &mcast, 1, 0);
}

static int load_owl_peer_ips(struct in6_addr *out, int max_n) {
    int cnt = 0;
    /* 1. Try /tmp/zve10_ad/owl_peers (one IPv6 per line) */
    FILE *fp = fopen("/tmp/zve10_ad/owl_peers", "r");
    if (fp) {
        char line[128];
        while (cnt < max_n && fgets(line, sizeof(line), fp)) {
            char *nl = strpbrk(line, "\r\n \t");
            if (nl) *nl = '\0';
            if (line[0] && inet_pton(AF_INET6, line, &out[cnt]) == 1)
                cnt++;
        }
        fclose(fp);
    }
    if (cnt > 0) return cnt;

    /* 2. Fallback: parse "add peer XX:XX:XX:XX:XX:XX" / "remove peer ..." from owl_live.log */
    fp = fopen("/tmp/zve10_ad/owl_live.log", "r");
    if (!fp) return 0;
    char line[512];
    while (fgets(line, sizeof(line), fp)) {
        const char *p = strstr(line, "add peer ");
        int is_add = 1;
        if (p) {
            p += 9;
        } else {
            p = strstr(line, "remove peer ");
            if (!p) continue;
            p += 12;
            is_add = 0;
        }
        unsigned int m[6];
        if (sscanf(p, "%x:%x:%x:%x:%x:%x", &m[0], &m[1], &m[2], &m[3], &m[4], &m[5]) != 6)
            continue;
        struct in6_addr ip;
        memset(&ip, 0, sizeof(ip));
        ip.s6_addr[0] = 0xfe; ip.s6_addr[1] = 0x80;
        ip.s6_addr[8]  = (uint8_t)(m[0] ^ 0x02u);
        ip.s6_addr[9]  = (uint8_t)m[1];
        ip.s6_addr[10] = (uint8_t)m[2];
        ip.s6_addr[11] = 0xff;
        ip.s6_addr[12] = 0xfe;
        ip.s6_addr[13] = (uint8_t)m[3];
        ip.s6_addr[14] = (uint8_t)m[4];
        ip.s6_addr[15] = (uint8_t)m[5];

        int found = -1;
        for (int i = 0; i < cnt; i++) {
            if (memcmp(&out[i], &ip, 16) == 0) { found = i; break; }
        }
        if (is_add) {
            if (found < 0 && cnt < max_n) out[cnt++] = ip;
        } else if (found >= 0) {
            out[found] = out[--cnt];
        }
    }
    fclose(fp);
    return cnt;
}

static void send_mdns_srv_to(int fd, const struct in6_addr *addr, const char *inst, int qu_bit, uint16_t txid) {
    uint8_t q[256];
    size_t qlen = ad_mdns_build_srv_query(q, sizeof(q), inst, txid);
    if (!qlen) return;
    if (qu_bit && qlen >= 2) q[qlen - 2] |= 0x80u;
    struct sockaddr_in6 dst;
    memset(&dst, 0, sizeof(dst));
    dst.sin6_family = AF_INET6;
    dst.sin6_port = htons(5353);
    dst.sin6_addr = *addr;
    dst.sin6_scope_id = if_nametoindex("awdl0");
    (void)sendto(fd, q, qlen, 0, (struct sockaddr *)&dst, sizeof(dst));
}

static void send_mdns_aaaa(int fd, const char *host) {
    uint8_t q[256];
    size_t qlen = ad_mdns_build_aaaa_query(q, sizeof(q), host);
    if (!qlen) return;
    struct sockaddr_in6 dst;
    memset(&dst, 0, sizeof(dst));
    dst.sin6_family = AF_INET6;
    dst.sin6_port = htons(5353);
    inet_pton(AF_INET6, "ff02::fb", &dst.sin6_addr);
    dst.sin6_scope_id = if_nametoindex("awdl0");
    (void)sendto(fd, q, qlen, 0, (struct sockaddr *)&dst, sizeof(dst));
}

static void gen_upload_ident(char uuid_out[37], char pseud_out[32], char token_out[65]) {
    uint8_t r[16], p[16], t[32];
    get_rand_bytes(r, 16);
    r[6] = (uint8_t)((r[6] & 0x0fu) | 0x40u);
    r[8] = (uint8_t)((r[8] & 0x3fu) | 0x80u);
    snprintf(uuid_out, 37,
             "%02X%02X%02X%02X-%02X%02X-%02X%02X-%02X%02X-%02X%02X%02X%02X%02X%02X",
             r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7],
             r[8], r[9], r[10], r[11], r[12], r[13], r[14], r[15]);

    static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    get_rand_bytes(p, 16);
    memcpy(pseud_out, "pseud:", 6);
    int o = 6;
    for (int i = 0; i < 16; i += 3) {
        uint32_t v = ((uint32_t)p[i] << 16) |
                     ((i + 1 < 16 ? (uint32_t)p[i + 1] : 0u) << 8) |
                     (i + 2 < 16 ? (uint32_t)p[i + 2] : 0u);
        pseud_out[o++] = b64[(v >> 18) & 63u];
        pseud_out[o++] = b64[(v >> 12) & 63u];
        if (i + 1 < 16) pseud_out[o++] = b64[(v >> 6) & 63u];
        if (i + 2 < 16) pseud_out[o++] = b64[v & 63u];
    }
    pseud_out[o] = '\0';

    get_rand_bytes(t, 32);
    for (int i = 0; i < 32; i++)
        snprintf(token_out + i * 2, 3, "%02X", t[i]);
}

struct discovered_peer {
    struct ad_mdns_peer mdns;
    char name[64];
    char model[64];
    int probed;
};

static int probe_discover_ex(struct discovered_peer *dp, int attempts, int timeout_sec) {
    struct tls_conn *c = NULL;
    for (int attempt = 1; attempt <= attempts; attempt++) {
        if (tls_connect_peer(dp->mdns.ipv6, dp->mdns.port, timeout_sec, &c) == 0)
            break;
        if (attempt < attempts) usleep(150000);
    }
    if (!c)
        return -1;
    uint8_t pl[256], resp[4096];
    size_t plen = ad_bplist_build_discover(pl, sizeof(pl));
    size_t rlen = 0;
    int status = 0;
    br_ssl_session_parameters sp;
    br_ssl_engine_get_session_parameters(&c->sc.eng, &sp);
    unsigned cipher = (unsigned)sp.cipher_suite;
    int rc = send_post_plist(c, "/Discover", pl, plen, &status, resp, sizeof(resp), &rlen);
    tls_close_peer(c);
    if (rc != 0 || status != 200) {
        fprintf(stderr, "  /Discover rc=%d http=%d cipher=0x%04x\n", rc, status, cipher);
        return -1;
    }

    dp->name[0] = '\0';
    dp->model[0] = '\0';
    if (!ad_bplist_find_string(resp, rlen, "ReceiverComputerName", dp->name, sizeof(dp->name)))
        ad_bplist_find_string(resp, rlen, "ReceiverModelName", dp->name, sizeof(dp->name));
    ad_bplist_find_string(resp, rlen, "ReceiverModelName", dp->model, sizeof(dp->model));
    dp->probed = 1;
    printf("  [/Discover cipher=0x%04x]\n", cipher);
    return 0;
}

static int probe_discover(struct discovered_peer *dp) {
    return probe_discover_ex(dp, 2, 2);
}

static void emit_ad_peer_line(const struct discovered_peer *dp) {
    char ipstr[INET6_ADDRSTRLEN];
    inet_ntop(AF_INET6, dp->mdns.ipv6, ipstr, sizeof(ipstr));
    const char *dname = dp->name[0] ? dp->name : (dp->model[0] ? dp->model : dp->mdns.instance);
    char clean_name[64];
    size_t cn = 0;
    for (size_t k = 0; dname[k] && cn + 1 < sizeof(clean_name); k++) {
        unsigned char ch = (unsigned char)dname[k];
        if (ch < 0x20u || ch > 0x7eu || ch == '\t') ch = ' ';
        if (ch == ' ' && (cn == 0 || clean_name[cn - 1] == ' ')) continue;
        clean_name[cn++] = (char)ch;
    }
    while (cn > 0 && clean_name[cn - 1] == ' ') cn--;
    clean_name[cn] = '\0';
    if (!clean_name[0]) snprintf(clean_name, sizeof(clean_name), "%s", ipstr);
    printf("AD_PEER\t%s\t%u\t%s\n", ipstr, (unsigned)dp->mdns.port, clean_name);
    fflush(stdout);
}

static int discover_peers(struct discovered_peer *out_peers, int max_peers, int secs, const char *stop_substr) {
    int mfd = open_mdns_sock();
    if (mfd < 0) {
        fprintf(stderr, "open_mdns_sock failed (is awdl0 up?)\n");
        return 0;
    }

    int ufd = socket(AF_INET6, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_UDP);
    if (ufd >= 0) {
        unsigned int ifidx = if_nametoindex("awdl0");
        int hops = 255;
        setsockopt(ufd, IPPROTO_IPV6, IPV6_UNICAST_HOPS, &hops, sizeof(hops));
        setsockopt(ufd, IPPROTO_IPV6, IPV6_MULTICAST_HOPS, &hops, sizeof(hops));
        setsockopt(ufd, IPPROTO_IPV6, IPV6_MULTICAST_IF, &ifidx, sizeof(ifidx));
    }

    int tap_fd = socket(AF_PACKET, SOCK_RAW, htons(0x0003));
    if (tap_fd >= 0) {
        struct sockaddr_ll sll;
        memset(&sll, 0, sizeof(sll));
        sll.sll_family = AF_PACKET;
        sll.sll_protocol = htons(0x0003);
        sll.sll_ifindex = (int)if_nametoindex("awdl0");
        if (bind(tap_fd, (struct sockaddr *)&sll, sizeof(sll)) < 0) {
            close(tap_fd);
            tap_fd = -1;
        }
    }

    struct ad_mdns_peer raw[16];
    memset(raw, 0, sizeof(raw));
    int raw_cnt = 0;
    int out_cnt = 0;

    uint64_t t0_ms = 0, last_q_ms = 0, last_reprobe_ms = 0, last_ble_ms = 0, last_direct_ms = 0;
    struct {
        struct in6_addr ip;
        uint64_t last_try_ms;
    } direct_hist[16];
    int direct_hist_n = 0;
    struct in6_addr seen_ips[16];
    int seen_ips_n = 0;
    memset(direct_hist, 0, sizeof(direct_hist));
    memset(seen_ips, 0, sizeof(seen_ips));
    {
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        t0_ms = (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000L);
        last_ble_ms = t0_ms;
    }
    uint8_t buf[4096];
    int printed_ucast = 0;

    /* secs == 0 means continuous realtime scan until terminated by SIGTERM */
    for (;;) {
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        uint64_t now_ms = (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000L);
        if (secs > 0 && (now_ms - t0_ms >= (uint64_t)secs * 1000ULL)) break;

        /* Continuously rotate BLE Continuity 0x05 RPA every 3s so iPhone wakes up IMMEDIATELY
         * even if user unlocks iPhone or opens AirDrop after camera scan started! */
        if (now_ms - last_ble_ms >= 3000ULL) {
            last_ble_ms = now_ms;
            pulse_ble_wake_async();
        }

        if (last_q_ms == 0 || now_ms - last_q_ms >= 350ULL) {
            send_mdns_ptr(mfd);
            struct in6_addr peer_ips[16];
            int npips = load_owl_peer_ips(peer_ips, 16);
            struct in6_addr mcast;
            inet_pton(AF_INET6, "ff02::fb", &mcast);
            for (int i = 0; i < npips; i++) {
                if (!printed_ucast) {
                    char ipstr[INET6_ADDRSTRLEN];
                    inet_ntop(AF_INET6, &peer_ips[i], ipstr, sizeof(ipstr));
                    printf("  [mDNS unicast target] %s\n", ipstr);
                    fflush(stdout);
                }
                send_mdns_ptr_to(mfd, &peer_ips[i], 1, 0);
                if (ufd >= 0)
                    send_mdns_ptr_to(ufd, &peer_ips[i], 0, (uint16_t)(0x1234u + i));
            }
            if (npips > 0) printed_ucast = 1;
            /* Resolve PTR-only macOS responses that omit SRV from the Additional section */
            for (int i = 0; i < raw_cnt; i++) {
                if (raw[i].instance[0] && !raw[i].has_srv) {
                    send_mdns_srv_to(mfd, &mcast, raw[i].instance, 1, 0);
                    for (int j = 0; j < npips; j++) {
                        send_mdns_srv_to(mfd, &peer_ips[j], raw[i].instance, 1, 0);
                        if (ufd >= 0)
                            send_mdns_srv_to(ufd, &peer_ips[j], raw[i].instance, 0, (uint16_t)(0x2200u + i * 16 + j));
                    }
                }
                if (raw[i].has_srv && !raw[i].has_aaaa && raw[i].target[0])
                    send_mdns_aaaa(mfd, raw[i].target);
            }
            last_q_ms = now_ms;
        }
        struct pollfd pfds[3];
        pfds[0].fd = mfd; pfds[0].events = POLLIN; pfds[0].revents = 0;
        pfds[1].fd = tap_fd; pfds[1].events = POLLIN; pfds[1].revents = 0;
        pfds[2].fd = ufd; pfds[2].events = POLLIN; pfds[2].revents = 0;
        int np = 3;
        if (poll(pfds, np, 120) > 0) {
            if (ufd >= 0 && (pfds[2].revents & POLLIN)) {
                for (;;) {
                    struct sockaddr_in6 src;
                    socklen_t slen = sizeof(src);
                    ssize_t n = recvfrom(ufd, buf, sizeof(buf), MSG_DONTWAIT,
                                         (struct sockaddr *)&src, &slen);
                    if (n <= 0) break;
                    char sip[INET6_ADDRSTRLEN];
                    inet_ntop(AF_INET6, &src.sin6_addr, sip, sizeof(sip));
                    /* Record ANY link-local IPv6 peer seen on awdl0 for direct-8770 fallback */
                    if (src.sin6_addr.s6_addr[0] == 0xfe && src.sin6_addr.s6_addr[1] == 0x80) {
                        int f = 0;
                        for (int s = 0; s < seen_ips_n; s++)
                            if (memcmp(&seen_ips[s], &src.sin6_addr, 16) == 0) { f = 1; break; }
                        if (!f && seen_ips_n < 16) seen_ips[seen_ips_n++] = src.sin6_addr;
                    }
                    int rc = ad_mdns_parse_response(buf, (size_t)n, raw, &raw_cnt, 16);
                    for (int k = 0; k < raw_cnt; k++) {
                        if (raw[k].has_srv && !raw[k].has_aaaa) {
                            memcpy(raw[k].ipv6, &src.sin6_addr, 16);
                            raw[k].has_aaaa = 1;
                        }
                    }
                    printf("  [mDNS-legacy rx %zd B from %s -> rc=%d raw=%d]\n", n, sip, rc, raw_cnt);
                    fflush(stdout);
                }
            }
            if (tap_fd >= 0 && (pfds[1].revents & POLLIN)) {
                for (;;) {
                    struct sockaddr_ll sll;
                    socklen_t slen = sizeof(sll);
                    ssize_t tn = recvfrom(tap_fd, buf, sizeof(buf), MSG_DONTWAIT,
                                          (struct sockaddr *)&sll, &slen);
                    if (tn <= 0) break;
                    if (sll.sll_pkttype == PACKET_OUTGOING) continue;
                    uint16_t eth = (tn >= 14) ? ((uint16_t)buf[12] << 8 | buf[13]) : 0;
                    uint8_t nh = (tn >= 21) ? buf[20] : 0;
                    uint16_t sp = (tn >= 58) ? ((uint16_t)buf[54] << 8 | buf[55]) : 0;
                    uint16_t dp = (tn >= 58) ? ((uint16_t)buf[56] << 8 | buf[57]) : 0;
                    printf("  [awdl0 RX] len=%zd eth=0x%04x nh=%u sport=%u dport=%u\n",
                           tn, eth, nh, sp, dp);
                    /* If IPv6 UDP port 5353, also feed directly into ad_mdns_parse_response! */
                    if (eth == 0x86dd && nh == 17 && (sp == 5353 || dp == 5353) && tn > 62) {
                        int rc = ad_mdns_parse_response(buf + 62, (size_t)(tn - 62), raw, &raw_cnt, 16);
                        for (int k = 0; k < raw_cnt; k++) {
                            if (raw[k].has_srv && !raw[k].has_aaaa) {
                                memcpy(raw[k].ipv6, buf + 22, 16); /* IPv6 src addr */
                                raw[k].has_aaaa = 1;
                            }
                        }
                        char asc[96]; size_t al = 0;
                        for (ssize_t k = 74; k < tn && al + 1 < sizeof(asc); k++) {
                            unsigned char ch = buf[k];
                            asc[al++] = (ch >= 0x20 && ch <= 0x7e) ? (char)ch : '.';
                        }
                        asc[al] = '\0';
                        printf("    [tap->mdns] pay=%zd rc=%d raw=%d %s\n", tn - 62, rc, raw_cnt, asc);
                    }
                    fflush(stdout);
                }
            }
            if (pfds[0].revents & POLLIN) {
                for (;;) {
                    struct sockaddr_in6 src;
                    socklen_t slen = sizeof(src);
                    ssize_t n = recvfrom(mfd, buf, sizeof(buf), MSG_DONTWAIT,
                                         (struct sockaddr *)&src, &slen);
                    if (n <= 0) break;
                    char sip[INET6_ADDRSTRLEN];
                    inet_ntop(AF_INET6, &src.sin6_addr, sip, sizeof(sip));
                    /* Record ANY link-local IPv6 peer seen on awdl0 for direct-8770 fallback */
                    if (src.sin6_addr.s6_addr[0] == 0xfe && src.sin6_addr.s6_addr[1] == 0x80) {
                        int f = 0;
                        for (int s = 0; s < seen_ips_n; s++)
                            if (memcmp(&seen_ips[s], &src.sin6_addr, 16) == 0) { f = 1; break; }
                        if (!f && seen_ips_n < 16) seen_ips[seen_ips_n++] = src.sin6_addr;
                    }
                    int rc = ad_mdns_parse_response(buf, (size_t)n, raw, &raw_cnt, 16);
                    for (int k = 0; k < raw_cnt; k++) {
                        if (raw[k].has_srv && !raw[k].has_aaaa) {
                            memcpy(raw[k].ipv6, &src.sin6_addr, 16);
                            raw[k].has_aaaa = 1;
                        }
                    }
                    char ascii[128];
                    size_t al = 0;
                    for (ssize_t k = 12; k < n && al + 1 < sizeof(ascii); k++) {
                        unsigned char ch = buf[k];
                        ascii[al++] = (ch >= 0x20 && ch <= 0x7e) ? (char)ch : '.';
                    }
                    ascii[al] = '\0';
                    printf("  [mDNS rx %zd B flags=0x%02x%02x from %s -> rc=%d raw=%d] %s\n",
                           n, n > 2 ? buf[2] : 0, n > 3 ? buf[3] : 0, sip, rc, raw_cnt, ascii);
                    fflush(stdout);
                }
            }
        }
        for (int i = 0; i < raw_cnt && out_cnt < max_peers; i++) {
            if (!raw[i].has_srv || !raw[i].has_aaaa || !raw[i].port) continue;
            int exists = 0;
            for (int j = 0; j < out_cnt; j++) {
                if (memcmp(out_peers[j].mdns.ipv6, raw[i].ipv6, 16) == 0 &&
                    out_peers[j].mdns.port == raw[i].port) {
                    exists = 1;
                    break;
                }
            }
            if (exists) continue;
            struct discovered_peer *dp = &out_peers[out_cnt];
            memset(dp, 0, sizeof(*dp));
            dp->mdns = raw[i];
            char ipstr[INET6_ADDRSTRLEN];
            inet_ntop(AF_INET6, dp->mdns.ipv6, ipstr, sizeof(ipstr));
            printf("mDNS peer: %s [%s]:%u (flags=0x%x)\n",
                   dp->mdns.instance, ipstr, dp->mdns.port, dp->mdns.flags);
            fflush(stdout);
            if (probe_discover(dp) == 0) {
                printf("  /Discover OK -> name='%s' model='%s'\n", dp->name, dp->model);
                fflush(stdout);
            } else {
                printf("  /Discover failed (still recording peer)\n");
                fflush(stdout);
            }
            {
                const char *dname = dp->name[0] ? dp->name : (dp->model[0] ? dp->model : dp->mdns.instance);
                char clean_name[64];
                size_t cn = 0;
                for (size_t k = 0; dname[k] && cn + 1 < sizeof(clean_name); k++) {
                    unsigned char ch = (unsigned char)dname[k];
                    if (ch < 0x20u || ch > 0x7eu || ch == '\t') ch = ' ';
                    if (ch == ' ' && (cn == 0 || clean_name[cn - 1] == ' ')) continue;
                    clean_name[cn++] = (char)ch;
                }
                while (cn > 0 && clean_name[cn - 1] == ' ') cn--;
                clean_name[cn] = '\0';
                if (!clean_name[0]) snprintf(clean_name, sizeof(clean_name), "%s", ipstr);
                printf("AD_PEER\t%s\t%u\t%s\n", ipstr, (unsigned)dp->mdns.port, clean_name);
                fflush(stdout);
            }
            out_cnt++;
            if (stop_substr && (!stop_substr[0] ||
                (dp->name[0] && strcasestr(dp->name, stop_substr)) ||
                (dp->mdns.instance[0] && strcasestr(dp->mdns.instance, stop_substr)))) {
                if (tap_fd >= 0) close(tap_fd);
                if (ufd >= 0) close(ufd);
                close(mfd);
                return out_cnt;
            }
        }
        /* Direct port-8770 /Discover fallback for any owl_peers IPv6 that didn't answer mDNS!
         * Guarantees both iPhone and MacBook appear even if iOS drops mDNS queries. */
        if (out_cnt < max_peers && now_ms - last_direct_ms >= 1500ULL) {
            last_direct_ms = now_ms;
            struct in6_addr pips[32];
            int np = load_owl_peer_ips(pips, 16);
            for (int s = 0; s < seen_ips_n && np < 32; s++) {
                int dup = 0;
                for (int k = 0; k < np; k++)
                    if (memcmp(&pips[k], &seen_ips[s], 16) == 0) { dup = 1; break; }
                if (!dup) pips[np++] = seen_ips[s];
            }
            for (int i = 0; i < np && out_cnt < max_peers; i++) {
                int already = 0;
                for (int j = 0; j < out_cnt; j++) {
                    if (memcmp(out_peers[j].mdns.ipv6, &pips[i], 16) == 0) {
                        already = 1;
                        break;
                    }
                }
                if (already) continue;
                int hidx = -1;
                for (int h = 0; h < direct_hist_n; h++) {
                    if (memcmp(&direct_hist[h].ip, &pips[i], 16) == 0) {
                        hidx = h;
                        break;
                    }
                }
                if (hidx >= 0 && (now_ms - direct_hist[hidx].last_try_ms) < 4000ULL)
                    continue;
                if (hidx < 0 && direct_hist_n < 16) {
                    hidx = direct_hist_n++;
                    direct_hist[hidx].ip = pips[i];
                }
                if (hidx >= 0) direct_hist[hidx].last_try_ms = now_ms;

                struct discovered_peer cand;
                memset(&cand, 0, sizeof(cand));
                memcpy(cand.mdns.ipv6, &pips[i], 16);
                cand.mdns.port = 8770;
                cand.mdns.has_srv = 1;
                cand.mdns.has_aaaa = 1;
                inet_ntop(AF_INET6, &pips[i], cand.mdns.instance, sizeof(cand.mdns.instance));
                if (probe_discover_ex(&cand, 1, 1) == 0) {
                    out_peers[out_cnt] = cand;
                    printf("Direct-8770 peer: [%s]:8770 -> name='%s' model='%s'\n",
                           cand.mdns.instance, cand.name, cand.model);
                    fflush(stdout);
                    emit_ad_peer_line(&out_peers[out_cnt]);
                    out_cnt++;
                    if (stop_substr && (!stop_substr[0] ||
                        (cand.name[0] && strcasestr(cand.name, stop_substr)))) {
                        if (tap_fd >= 0) close(tap_fd);
                        if (ufd >= 0) close(ufd);
                        close(mfd);
                        return out_cnt;
                    }
                }
            }
        }
        /* Realtime retry /Discover every 3s for any peer whose initial /Discover timed out */
        if (out_cnt > 0 && now_ms - last_reprobe_ms >= 3000ULL) {
            last_reprobe_ms = now_ms;
            for (int j = 0; j < out_cnt; j++) {
                if (!out_peers[j].probed && probe_discover(&out_peers[j]) == 0) {
                    char ipstr[INET6_ADDRSTRLEN];
                    inet_ntop(AF_INET6, out_peers[j].mdns.ipv6, ipstr, sizeof(ipstr));
                    const char *dname = out_peers[j].name[0] ? out_peers[j].name : out_peers[j].model;
                    char clean_name[64];
                    size_t cn = 0;
                    for (size_t k = 0; dname[k] && cn + 1 < sizeof(clean_name); k++) {
                        unsigned char ch = (unsigned char)dname[k];
                        if (ch < 0x20u || ch > 0x7eu || ch == '\t') ch = ' ';
                        if (ch == ' ' && (cn == 0 || clean_name[cn - 1] == ' ')) continue;
                        clean_name[cn++] = (char)ch;
                    }
                    while (cn > 0 && clean_name[cn - 1] == ' ') cn--;
                    clean_name[cn] = '\0';
                    if (clean_name[0]) {
                        printf("AD_PEER\t%s\t%u\t%s\n", ipstr, (unsigned)out_peers[j].mdns.port, clean_name);
                        fflush(stdout);
                    }
                }
            }
        }
    }
    if (tap_fd >= 0) close(tap_fd);
    if (ufd >= 0) close(ufd);
    close(mfd);
    return out_cnt;
}

/* Extract embedded Sony EXIF APP1 IFD1 JPEG thumbnail + IFD0 Orientation for Apple FileIcon */
static uint16_t ad_rd16(const uint8_t *p, int le) {
    return le ? (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8))
              : (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}
static uint32_t ad_rd32(const uint8_t *p, int le) {
    return le ? ((uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24))
              : (((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3]);
}
static int extract_exif_jpeg_thumb(const uint8_t *hdr, size_t hdr_len,
                                   const uint8_t **out_ptr, size_t *out_len,
                                   int *out_orient) {
    if (out_orient) *out_orient = 1;
    if (!hdr || hdr_len < 64 || hdr[0] != 0xFFu || hdr[1] != 0xD8u) return 0;
    size_t pos = 2;
    while (pos + 4 <= hdr_len) {
        if (hdr[pos] != 0xFFu) break;
        uint8_t mk = hdr[pos + 1];
        if (mk == 0xDAu || mk == 0xD9u) break;
        if (mk == 0x00u || (mk >= 0xD0u && mk <= 0xD8u)) { pos += 2; continue; }
        uint16_t slen = (uint16_t)(((uint16_t)hdr[pos + 2] << 8) | hdr[pos + 3]);
        if (slen < 2 || pos + 2 + slen > hdr_len) break;
        if (mk == 0xE1u && slen >= 16 && memcmp(hdr + pos + 4, "Exif\0\0", 6) == 0) {
            const uint8_t *tiff = hdr + pos + 10;
            size_t tlen = (size_t)slen - 8;
            if (tlen >= 16 && ((tiff[0] == 'I' && tiff[1] == 'I') || (tiff[0] == 'M' && tiff[1] == 'M'))) {
                int le = (tiff[0] == 'I');
                uint32_t ifd0 = ad_rd32(tiff + 4, le);
                if (ifd0 + 2 <= tlen) {
                    uint16_t cnt0 = ad_rd16(tiff + ifd0, le);
                    for (uint16_t i = 0; i < cnt0; i++) {
                        size_t e0 = (size_t)ifd0 + 2 + (size_t)i * 12;
                        if (e0 + 12 > tlen) break;
                        if (ad_rd16(tiff + e0, le) == 0x0112u && out_orient) {
                            uint16_t ov = ad_rd16(tiff + e0 + 8, le);
                            if (ov >= 1u && ov <= 8u) *out_orient = (int)ov;
                        }
                    }
                    size_t next_off_pos = (size_t)ifd0 + 2 + (size_t)cnt0 * 12;
                    if (next_off_pos + 4 <= tlen) {
                        uint32_t ifd1 = ad_rd32(tiff + next_off_pos, le);
                        if (ifd1 > 0 && ifd1 + 2 <= tlen) {
                            uint16_t cnt1 = ad_rd16(tiff + ifd1, le);
                            uint32_t joff = 0, jlen = 0;
                            for (uint16_t i = 0; i < cnt1; i++) {
                                size_t e = (size_t)ifd1 + 2 + (size_t)i * 12;
                                if (e + 12 > tlen) break;
                                uint16_t tag = ad_rd16(tiff + e, le);
                                uint32_t val = ad_rd32(tiff + e + 8, le);
                                if (tag == 0x0201u) joff = val;
                                else if (tag == 0x0202u) jlen = val;
                            }
                            if (joff > 0 && jlen >= 256 && jlen <= 98304 &&
                                (size_t)joff + (size_t)jlen <= tlen &&
                                tiff[joff] == 0xFFu && tiff[joff + 1] == 0xD8u) {
                                *out_ptr = tiff + joff;
                                *out_len = jlen;
                                return 1;
                            }
                        }
                    }
                }
            }
            /* Fallback: scan inside APP1 for embedded SOI..EOI */
            size_t app_end = pos + 2 + slen;
            for (size_t k = pos + 16; k + 4 < app_end; k++) {
                if (hdr[k] == 0xFFu && hdr[k + 1] == 0xD8u && hdr[k + 2] == 0xFFu) {
                    for (size_t m = k + 4; m + 2 <= app_end; m++) {
                        if (hdr[m] == 0xFFu && hdr[m + 1] == 0xD9u) {
                            size_t tl = (m + 2) - k;
                            if (tl >= 256 && tl <= 98304) {
                                *out_ptr = hdr + k;
                                *out_len = tl;
                                return 1;
                            }
                            break;
                        }
                    }
                    break;
                }
            }
        }
        pos += 2 + slen;
    }
    return 0;
}

/* ---- Decode JPEG thumbnail (TJpgDec) and encode to Apple-required JPEG2000 (.jp2) ---- */
typedef struct {
    const uint8_t *jpg;
    size_t len;
    size_t pos;
    uint8_t *bgr;
    int w;
    int h;
} jp2_jd_ctx;

static size_t jp2_jd_in(JDEC *jd, uint8_t *buff, size_t ndata) {
    jp2_jd_ctx *c = (jp2_jd_ctx *)jd->device;
    if (!c) return 0;
    size_t rem = c->len - c->pos;
    if (ndata > rem) ndata = rem;
    if (buff && ndata > 0) memcpy(buff, c->jpg + c->pos, ndata);
    c->pos += ndata;
    return ndata;
}

static int jp2_jd_out(JDEC *jd, void *bitmap, JRECT *rect) {
    jp2_jd_ctx *c = (jp2_jd_ctx *)jd->device;
    if (!c || !c->bgr || !bitmap || !rect) return 0;
    const uint8_t *src = (const uint8_t *)bitmap;
    int rw = (int)rect->right - (int)rect->left + 1;
    int rh = (int)rect->bottom - (int)rect->top + 1;
    for (int y = 0; y < rh; y++) {
        int dy = (int)rect->top + y;
        if (dy < 0 || dy >= c->h) continue;
        memcpy(c->bgr + ((size_t)dy * (size_t)c->w + (size_t)rect->left) * 3u,
               src + ((size_t)y * (size_t)rw) * 3u,
               (size_t)rw * 3u);
    }
    return 1;
}

typedef struct {
    uint8_t *data;
    size_t size;
    size_t pos;
    size_t cap;
} jp2_mem_out;

static OPJ_SIZE_T jp2_mem_write(void *p_buf, OPJ_SIZE_T nb, void *user) {
    jp2_mem_out *m = (jp2_mem_out *)user;
    if (!m || !p_buf) return (OPJ_SIZE_T)-1;
    if (m->pos + nb > m->cap) {
        size_t ncap = m->cap ? m->cap * 2u : 16384u;
        while (ncap < m->pos + nb) ncap *= 2u;
        uint8_t *nd = (uint8_t *)realloc(m->data, ncap);
        if (!nd) return (OPJ_SIZE_T)-1;
        m->data = nd;
        m->cap = ncap;
    }
    memcpy(m->data + m->pos, p_buf, nb);
    m->pos += nb;
    if (m->pos > m->size) m->size = m->pos;
    return nb;
}

static OPJ_OFF_T jp2_mem_skip(OPJ_OFF_T nb, void *user) {
    jp2_mem_out *m = (jp2_mem_out *)user;
    if (!m || (nb < 0 && (size_t)(-nb) > m->pos)) return -1;
    size_t npos = (size_t)((OPJ_OFF_T)m->pos + nb);
    if (npos > m->cap) {
        size_t ncap = m->cap ? m->cap * 2u : 16384u;
        while (ncap < npos) ncap *= 2u;
        uint8_t *nd = (uint8_t *)realloc(m->data, ncap);
        if (!nd) return -1;
        memset(nd + m->cap, 0, ncap - m->cap);
        m->data = nd;
        m->cap = ncap;
    }
    if (npos > m->size) {
        memset(m->data + m->size, 0, npos - m->size);
        m->size = npos;
    }
    m->pos = npos;
    return nb;
}

static OPJ_BOOL jp2_mem_seek(OPJ_OFF_T off, void *user) {
    jp2_mem_out *m = (jp2_mem_out *)user;
    if (!m || off < 0) return OPJ_FALSE;
    size_t npos = (size_t)off;
    if (npos > m->cap) {
        size_t ncap = m->cap ? m->cap * 2u : 16384u;
        while (ncap < npos) ncap *= 2u;
        uint8_t *nd = (uint8_t *)realloc(m->data, ncap);
        if (!nd) return OPJ_FALSE;
        memset(nd + m->cap, 0, ncap - m->cap);
        m->data = nd;
        m->cap = ncap;
    }
    if (npos > m->size) {
        memset(m->data + m->size, 0, npos - m->size);
        m->size = npos;
    }
    m->pos = npos;
    return OPJ_TRUE;
}

static int encode_jpeg_thumb_to_jp2(const uint8_t *jpg_ptr, size_t jpg_len, int orient,
                                    uint8_t **out_jp2, size_t *out_jp2_len) {
    *out_jp2 = NULL;
    *out_jp2_len = 0;
    if (!jpg_ptr || jpg_len < 128) return 0;

    void *work = malloc(8192u);
    if (!work) return 0;
    jp2_jd_ctx jc;
    memset(&jc, 0, sizeof(jc));
    jc.jpg = jpg_ptr;
    jc.len = jpg_len;

    JDEC jd;
    if (jd_prepare(&jd, jp2_jd_in, work, 8192u, &jc) != JDR_OK ||
        jd.width < 16u || jd.height < 16u || jd.width > 4096u || jd.height > 4096u) {
        free(work);
        return 0;
    }
    uint8_t scale = 0u;
    while (scale < 3u && (((int)jd.width >> scale) > 360 || ((int)jd.height >> scale) > 360))
        scale++;
    int sw = (int)jd.width >> scale;
    int sh = (int)jd.height >> scale;
    if (sw < 16 || sh < 16) {
        free(work);
        return 0;
    }
    jc.w = sw;
    jc.h = sh;
    jc.bgr = (uint8_t *)malloc((size_t)sw * (size_t)sh * 3u);
    if (!jc.bgr) {
        free(work);
        return 0;
    }
    JRESULT jr = jd_decomp(&jd, jp2_jd_out, scale);
    free(work);
    if (jr != JDR_OK) {
        free(jc.bgr);
        return 0;
    }

    int swap_xy = (orient == 6 || orient == 8);
    int dw = swap_xy ? sh : sw;
    int dh = swap_xy ? sw : sh;

    opj_image_cmptparm_t cmpt[3];
    memset(cmpt, 0, sizeof(cmpt));
    for (int i = 0; i < 3; i++) {
        cmpt[i].dx = 1;
        cmpt[i].dy = 1;
        cmpt[i].w = (OPJ_UINT32)dw;
        cmpt[i].h = (OPJ_UINT32)dh;
        cmpt[i].prec = 8;
        cmpt[i].sgnd = 0;
    }
    opj_image_t *img = opj_image_create(3, cmpt, OPJ_CLRSPC_SRGB);
    if (!img) {
        free(jc.bgr);
        return 0;
    }
    img->x0 = 0;
    img->y0 = 0;
    img->x1 = (OPJ_UINT32)dw;
    img->y1 = (OPJ_UINT32)dh;

    /* Note: LVGL tjpgd outputs BGR order: sp[0]=B, sp[1]=G, sp[2]=R */
    for (int sy = 0; sy < sh; sy++) {
        for (int sx = 0; sx < sw; sx++) {
            int dx = sx, dy = sy;
            if (orient == 3)      { dx = sw - 1 - sx; dy = sh - 1 - sy; }
            else if (orient == 6) { dx = sh - 1 - sy; dy = sx; }
            else if (orient == 8) { dx = sy;          dy = sw - 1 - sx; }
            const uint8_t *sp = jc.bgr + ((size_t)sy * (size_t)sw + (size_t)sx) * 3u;
            size_t di = (size_t)dy * (size_t)dw + (size_t)dx;
            img->comps[0].data[di] = sp[2]; /* R */
            img->comps[1].data[di] = sp[1]; /* G */
            img->comps[2].data[di] = sp[0]; /* B */
        }
    }
    free(jc.bgr);

    opj_cparameters_t prm;
    opj_set_default_encoder_parameters(&prm);
    prm.tcp_numlayers = 1;
    prm.tcp_rates[0] = 8.0f;
    prm.cp_disto_alloc = 1;
    int min_dim = (dw < dh) ? dw : dh;
    int nres = 1;
    while (nres < 4 && (min_dim >> nres) >= 16) nres++;
    prm.numresolution = nres;

    opj_codec_t *codec = opj_create_compress(OPJ_CODEC_JP2);
    if (!codec) {
        opj_image_destroy(img);
        return 0;
    }
    opj_set_info_handler(codec, NULL, NULL);
    opj_set_warning_handler(codec, NULL, NULL);
    opj_set_error_handler(codec, NULL, NULL);

    jp2_mem_out mem;
    memset(&mem, 0, sizeof(mem));
    opj_stream_t *stm = opj_stream_create(16384u, OPJ_STREAM_WRITE);
    if (!stm) {
        opj_destroy_codec(codec);
        opj_image_destroy(img);
        return 0;
    }
    opj_stream_set_user_data(stm, &mem, NULL);
    opj_stream_set_write_function(stm, jp2_mem_write);
    opj_stream_set_skip_function(stm, jp2_mem_skip);
    opj_stream_set_seek_function(stm, jp2_mem_seek);

    OPJ_BOOL ok = opj_setup_encoder(codec, &prm, img) &&
                  opj_start_compress(codec, img, stm) &&
                  opj_encode(codec, stm) &&
                  opj_end_compress(codec, stm);
    opj_stream_destroy(stm);
    opj_destroy_codec(codec);
    opj_image_destroy(img);

    static const uint8_t jp2_sig[12] = {
        0x00, 0x00, 0x00, 0x0c, 0x6a, 0x50, 0x20, 0x20, 0x0d, 0x0a, 0x87, 0x0a
    };
    if (!ok || !mem.data || mem.size < 64 || memcmp(mem.data, jp2_sig, 12) != 0) {
        free(mem.data);
        return 0;
    }
    *out_jp2 = mem.data;
    *out_jp2_len = mem.size;
    return 1;
}

static int send_stream_to_peer_inner(const struct discovered_peer *peer,
                                     int ffd, int close_ffd,
                                     const char *fname, uint64_t fsize) {
    if (ffd < 0 || !fname || !fname[0] || fsize == 0) {
        fprintf(stderr, "Invalid upload input\n");
        printf("AD_STATE:ERR:BAD_INPUT\n");
        fflush(stdout);
        if (close_ffd && ffd >= 0) close(ffd);
        return 1;
    }

    /* Pre-read first <= 128 KiB to extract Sony's embedded EXIF JPEG thumbnail and convert to JP2! */
    size_t head_want = (fsize < 131072ULL) ? (size_t)fsize : 131072u;
    uint8_t *head_buf = (uint8_t *)malloc(head_want);
    size_t head_len = 0;
    if (head_buf) {
        while (head_len < head_want) {
            ssize_t r = read(ffd, head_buf + head_len, head_want - head_len);
            if (r < 0 && errno == EINTR) continue;
            if (r <= 0) break;
            head_len += (size_t)r;
        }
    }
    const uint8_t *jpg_thumb_ptr = NULL;
    size_t jpg_thumb_len = 0;
    int orient = 1;
    uint8_t *jp2_icon = NULL;
    size_t jp2_icon_len = 0;
    if (head_buf && head_len >= 64) {
        if (!extract_exif_jpeg_thumb(head_buf, head_len, &jpg_thumb_ptr, &jpg_thumb_len, &orient) &&
            head_len == fsize && head_buf[0] == 0xFFu && head_buf[1] == 0xD8u) {
            jpg_thumb_ptr = head_buf;
            jpg_thumb_len = head_len;
        }
        if (jpg_thumb_ptr && jpg_thumb_len > 0) {
            if (encode_jpeg_thumb_to_jp2(jpg_thumb_ptr, jpg_thumb_len, orient, &jp2_icon, &jp2_icon_len)) {
                printf("Encoded JP2 FileIcon thumbnail: %zu B (from %zu B EXIF, orient=%d)\n",
                       jp2_icon_len, jpg_thumb_len, orient);
                fflush(stdout);
            }
        }
    }

    uint8_t sid[6];
    get_rand_bytes(sid, 6);
    char sender_id[13];
    snprintf(sender_id, sizeof(sender_id), "%02x%02x%02x%02x%02x%02x",
             sid[0], sid[1], sid[2], sid[3], sid[4], sid[5]);

    char uuid[37], pseud[32], token[65];
    gen_upload_ident(uuid, pseud, token);

    size_t ask_cap = 2048u + jp2_icon_len;
    uint8_t *ask_pl = (uint8_t *)malloc(ask_cap);
    size_t ask_len = ask_pl ? ad_bplist_build_ask_icon(ask_pl, ask_cap,
                                                       "Sony ZV-E10", "MacBookPro18,1",
                                                       sender_id, uuid, fname,
                                                       jp2_icon, jp2_icon_len) : 0;
    free(jp2_icon);
    jp2_icon = NULL;
    if (!ask_len) {
        free(ask_pl);
        free(head_buf);
        if (close_ffd) close(ffd);
        return 1;
    }

    printf("AD_STATE:CONNECTING\n");
    printf("Connecting TLS to peer '%s' port %u...\n", peer->name[0] ? peer->name : peer->mdns.instance, peer->mdns.port);
    fflush(stdout);
    struct tls_conn *c = NULL;
    for (int attempt = 1; attempt <= 3; attempt++) {
        if (tls_connect_peer(peer->mdns.ipv6, peer->mdns.port, 10, &c) == 0)
            break;
        fprintf(stderr, "TLS connect attempt %d/3 failed, retrying...\n", attempt);
        sleep(1);
    }
    if (!c) {
        fprintf(stderr, "TLS connect failed\n");
        printf("AD_STATE:ERR:CONNECT\n");
        fflush(stdout);
        free(ask_pl);
        free(head_buf);
        if (close_ffd) close(ffd);
        return 1;
    }
    {
        br_ssl_session_parameters sp;
        br_ssl_engine_get_session_parameters(&c->sc.eng, &sp);
        printf("TLS connected! cipher=0x%04x version=0x%04x\n", (unsigned)sp.cipher_suite, (unsigned)sp.version);
        fflush(stdout);
    }

    struct timeval tv_ask = { 45, 0 };
    setsockopt(c->fd, SOL_SOCKET, SO_RCVTIMEO, &tv_ask, sizeof(tv_ask));
    struct timeval tv_snd = { 60, 0 };
    setsockopt(c->fd, SOL_SOCKET, SO_SNDTIMEO, &tv_snd, sizeof(tv_snd));

    printf("AD_STATE:ASKING\n");
    printf("Sending /Ask (%s, %llu bytes, jp2_thumb=%zu B)... tap Accept on your Apple device!\n",
           fname, (unsigned long long)fsize, jp2_icon_len);
    fflush(stdout);

    int status = 0;
    uint8_t resp[2048];
    size_t rlen = 0;
    int ask_rc = send_post_plist(c, "/Ask", ask_pl, ask_len, &status, resp, sizeof(resp), &rlen);
    free(ask_pl);
    if (ask_rc != 0) {
        fprintf(stderr, "/Ask failed\n");
        printf("AD_STATE:ERR:ASK\n");
        fflush(stdout);
        tls_close_peer(c);
        free(head_buf);
        if (close_ffd) close(ffd);
        return 1;
    }
    if (status != 200) {
        fprintf(stderr, "/Ask declined/error: HTTP %d\n", status);
        printf("AD_STATE:DECLINED\n");
        fflush(stdout);
        tls_close_peer(c);
        free(head_buf);
        if (close_ffd) close(ffd);
        return 1;
    }
    printf("AD_STATE:UPLOADING\n");
    printf("ACCEPTED! Streaming /Upload (STORED dvzip + cpio 070707)...\n");
    fflush(stdout);

    /* KEEP TCP_NODELAY = 1 during /Upload! Disabling TCP_NODELAY stalls every 16,413-byte
     * BearSSL TLS record (11*1440 + 573 B tail) on Nagle + Apple 200ms Delayed ACK! */
    int one_nodelay = 1;
    setsockopt(c->fd, IPPROTO_TCP, TCP_NODELAY, &one_nodelay, sizeof(one_nodelay));

    uint8_t hdr_dot[256], hdr_file[256], hdr_trl[640];
    size_t len_dot = ad_cpio_write_dir_dot(hdr_dot, sizeof(hdr_dot));
    size_t len_fhdr = ad_cpio_write_file_hdr(hdr_file, sizeof(hdr_file), fname, fsize);
    uint64_t total_cpio = (uint64_t)len_dot + len_fhdr + fsize;
    size_t len_trl = ad_cpio_write_trailer(hdr_trl, sizeof(hdr_trl), total_cpio);
    total_cpio += len_trl;

    uint64_t nblocks = (total_cpio + AD_DVZIP_BLOCK_SIZE - 1) / AD_DVZIP_BLOCK_SIZE;
    uint64_t total_dvzip = total_cpio + nblocks * 4ULL;

    char up_hdr[512];
    size_t uhlen = ad_format_upload_headers(up_hdr, sizeof(up_hdr), total_dvzip, pseud, token, uuid);
    if (!uhlen || br_sslio_write_all(&c->ioc, up_hdr, uhlen) != 0) {
        fprintf(stderr, "/Upload header write failed\n");
        printf("AD_STATE:ERR:UPLOAD_HDR\n");
        fflush(stdout);
        tls_close_peer(c);
        free(head_buf);
        if (close_ffd) close(ffd);
        return 1;
    }

    uint8_t *blk_in = (uint8_t *)malloc(AD_DVZIP_BLOCK_SIZE);
    uint8_t *blk_out = (uint8_t *)malloc(AD_DVZIP_BLOCK_SIZE + 64);
    uint8_t *rbuf = (uint8_t *)malloc(65536u);
    if (!blk_in || !blk_out || !rbuf) {
        free(blk_in); free(blk_out); free(rbuf); free(head_buf);
        if (close_ffd) close(ffd);
        tls_close_peer(c);
        return 1;
    }

    size_t blk_fill = 0;
    int failed = 0;

    #define PUSH_BYTES(ptr, cnt) do { \
        const uint8_t *_p = (const uint8_t *)(ptr); \
        size_t _rem = (cnt); \
        while (_rem && !failed) { \
            size_t _take = AD_DVZIP_BLOCK_SIZE - blk_fill; \
            if (_take > _rem) _take = _rem; \
            memcpy(blk_in + blk_fill, _p, _take); \
            blk_fill += _take; _p += _take; _rem -= _take; \
            if (blk_fill == AD_DVZIP_BLOCK_SIZE) { \
                size_t _el = ad_dvzip_encode_block(blk_out, AD_DVZIP_BLOCK_SIZE + 64, blk_in, blk_fill, 1); \
                if (!_el || tls_write_http_chunk(c, blk_out, _el) != 0) failed = 1; \
                blk_fill = 0; \
            } \
        } \
    } while (0)

    struct timespec t_up0;
    clock_gettime(CLOCK_MONOTONIC, &t_up0);
    uint64_t t_up0_ms = (uint64_t)t_up0.tv_sec * 1000ULL + (uint64_t)(t_up0.tv_nsec / 1000000L);

    PUSH_BYTES(hdr_dot, len_dot);
    PUSH_BYTES(hdr_file, len_fhdr);

    uint64_t sent_file = 0;
    int last_pct = -1;
    uint64_t last_prog_ms = t_up0_ms;
    if (head_buf && head_len > 0) {
        PUSH_BYTES(head_buf, head_len);
        sent_file += (uint64_t)head_len;
    }
    free(head_buf);
    head_buf = NULL;

    while (!failed && sent_file < fsize) {
        uint64_t rem = fsize - sent_file;
        size_t want = (rem < 65536ULL) ? (size_t)rem : 65536u;
        ssize_t r = read(ffd, rbuf, want);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) { failed = 1; break; }
        PUSH_BYTES(rbuf, (size_t)r);
        sent_file += (uint64_t)r;
        int pct = (int)((sent_file * 100ULL) / fsize);
        struct timespec tn;
        clock_gettime(CLOCK_MONOTONIC, &tn);
        uint64_t now_ms = (uint64_t)tn.tv_sec * 1000ULL + (uint64_t)(tn.tv_nsec / 1000000L);
        if (pct >= last_pct + 1 || pct == 100 || (now_ms - last_prog_ms >= 250ULL)) {
            uint64_t el_ms = now_ms - t_up0_ms;
            unsigned long kbps = (el_ms > 20ULL) ? (unsigned long)((sent_file * 1000ULL) / (el_ms * 1024ULL)) : 0UL;
            printf("AD_PROGRESS:%d:%lu\n", pct, kbps);
            fflush(stdout);
            last_pct = pct;
            last_prog_ms = now_ms;
        }
    }
    PUSH_BYTES(hdr_trl, len_trl);
    if (!failed && blk_fill > 0) {
        size_t el = ad_dvzip_encode_block(blk_out, AD_DVZIP_BLOCK_SIZE + 64, blk_in, blk_fill, 1);
        if (!el || tls_write_http_chunk(c, blk_out, el) != 0) failed = 1;
    }
    #undef PUSH_BYTES

    if (close_ffd) close(ffd);
    free(rbuf);
    free(blk_in);
    free(blk_out);

    int one_end = 1;
    setsockopt(c->fd, IPPROTO_TCP, TCP_NODELAY, &one_end, sizeof(one_end));
    if (!failed && tls_write_all(c, "0\r\n\r\n", 5) != 0)
        failed = 1;

    if (!failed) {
        int up_status = 0;
        if (http_read_response(c, &up_status, resp, sizeof(resp), &rlen) == 0 && up_status == 200) {
            struct timespec t_end;
            clock_gettime(CLOCK_MONOTONIC, &t_end);
            uint64_t el_ms = ((uint64_t)t_end.tv_sec * 1000ULL + (uint64_t)(t_end.tv_nsec / 1000000L)) - t_up0_ms;
            unsigned long avg_kbps = (el_ms > 10ULL) ? (unsigned long)((fsize * 1000ULL) / (el_ms * 1024ULL)) : 0UL;
            br_ssl_session_parameters sp;
            br_ssl_engine_get_session_parameters(&c->sc.eng, &sp);
            printf("AD_STATE:OK:%lu\n", avg_kbps);
            printf("AIRDROP UPLOAD OK! (%llu bytes in %llu ms = %lu KB/s, cipher=0x%04x to '%s')\n",
                   (unsigned long long)fsize, (unsigned long long)el_ms, avg_kbps,
                   (unsigned)sp.cipher_suite,
                   peer->name[0] ? peer->name : peer->mdns.instance);
            fflush(stdout);
            tls_close_peer(c);
            return 0;
        }
        fprintf(stderr, "/Upload reply failed (HTTP %d)\n", up_status);
        printf("AD_STATE:ERR:HTTP_%d\n", up_status);
        fflush(stdout);
    } else {
        fprintf(stderr, "/Upload stream failed\n");
        printf("AD_STATE:ERR:STREAM\n");
        fflush(stdout);
    }
    tls_close_peer(c);
    return 1;
}

static int send_stream_to_peer(const struct discovered_peer *peer,
                               int ffd, int close_ffd,
                               const char *fname, uint64_t fsize) {
    if (peer)
        pin_owl_target_ipv6(peer->mdns.ipv6);
    int rc = send_stream_to_peer_inner(peer, ffd, close_ffd, fname, fsize);
    unpin_owl_target();
    return rc;
}

static int send_file_to_peer(const struct discovered_peer *peer, const char *filepath) {
    struct stat st;
    if (stat(filepath, &st) != 0 || st.st_size <= 0) {
        fprintf(stderr, "Cannot stat %s: %s\n", filepath, strerror(errno));
        printf("AD_STATE:ERR:STAT\n");
        fflush(stdout);
        return 1;
    }
    int ffd = open(filepath, O_RDONLY);
    if (ffd < 0) {
        fprintf(stderr, "Cannot open %s: %s\n", filepath, strerror(errno));
        printf("AD_STATE:ERR:OPEN\n");
        fflush(stdout);
        return 1;
    }
    const char *fname = strrchr(filepath, '/');
    fname = fname ? (fname + 1) : filepath;
    return send_stream_to_peer(peer, ffd, 1, fname, (uint64_t)st.st_size);
}

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("usage: zve10_airdrop.elf scan [secs] | send <file.jpg> [peer_substr]\n");
        return 0;
    }
    if (strcmp(argv[1], "bench") == 0) {
        /* Measure raw BearSSL ChaCha20-Poly1305 (fast ARMv7 + umull) & AES-128-GCM (big + umull) */
        static uint8_t buf[16384];
        uint8_t key[32] = { 1 }, iv[12] = { 2 }, tag[16];
        memset(buf, 0x5a, sizeof(buf));
        const int iters = 512; /* 8 MiB */
        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        for (int i = 0; i < iters; i++) {
            br_poly1305_ctmul_run(key, iv, buf, sizeof(buf), NULL, 0, tag, zve10_chacha20_fast_run, 1);
        }
        clock_gettime(CLOCK_MONOTONIC, &t1);
        double dt = (double)(t1.tv_sec - t0.tv_sec) + (double)(t1.tv_nsec - t0.tv_nsec) * 1e-9;
        printf("BENCH Fast ChaCha20+Poly1305(umull): 8.0 MiB in %.3fs = %.2f MB/s\n", dt, 8.0 / dt);

        br_aes_big_ctr_keys ak;
        br_gcm_context gc;
        br_aes_big_ctr_init(&ak, key, 16);
        br_gcm_init(&gc, &ak.vtable, br_ghash_ctmul);
        clock_gettime(CLOCK_MONOTONIC, &t0);
        for (int i = 0; i < iters; i++) {
            br_gcm_reset(&gc, iv, 12);
            br_gcm_flip(&gc);
            br_gcm_run(&gc, 1, buf, sizeof(buf));
            br_gcm_get_tag(&gc, tag);
        }
        clock_gettime(CLOCK_MONOTONIC, &t1);
        dt = (double)(t1.tv_sec - t0.tv_sec) + (double)(t1.tv_nsec - t0.tv_nsec) * 1e-9;
        printf("BENCH Fast AES-128-GCM(big+umull):   8.0 MiB in %.3fs = %.2f MB/s\n", dt, 8.0 / dt);
        return 0;
    }
    if (strcmp(argv[1], "scan") == 0) {
        int secs = (argc >= 3) ? atoi(argv[2]) : 12;
        struct discovered_peer peers[8];
        int n = discover_peers(peers, 8, secs, NULL);
        printf("SCAN_DONE peers=%d\n", n);
        return 0;
    }
    if (strcmp(argv[1], "send") == 0 && argc >= 3) {
        const char *fpath = argv[2];
        const char *substr = (argc >= 4) ? argv[3] : "";
        struct discovered_peer peers[8];
        int n = discover_peers(peers, 8, 20, substr);
        if (n <= 0) {
            fprintf(stderr, "No AirDrop peer found on awdl0!\n");
            return 1;
        }
        return send_file_to_peer(&peers[n - 1], fpath);
    }
    if (strcmp(argv[1], "direct") == 0 && argc >= 5) {
        struct discovered_peer dp;
        memset(&dp, 0, sizeof(dp));
        if (inet_pton(AF_INET6, argv[2], dp.mdns.ipv6) != 1) {
            fprintf(stderr, "Bad IPv6: %s\n", argv[2]);
            return 1;
        }
        dp.mdns.port = (uint16_t)atoi(argv[3]);
        snprintf(dp.mdns.instance, sizeof(dp.mdns.instance), "%s", argv[2]);
        pin_owl_target_ipv6(dp.mdns.ipv6);
        if (probe_discover(&dp) == 0) {
            printf("/Discover OK -> name='%s' model='%s'\n", dp.name, dp.model);
            fflush(stdout);
        } else {
            printf("/Discover failed (trying /Ask directly)\n");
            fflush(stdout);
        }
        int rc = send_file_to_peer(&dp, argv[4]);
        unpin_owl_target();
        return rc;
    }
    if (strcmp(argv[1], "probe-bench") == 0 && argc >= 4) {
        /* Non-interactive live over-the-air throughput & RTT benchmark via padded /Discover */
        uint8_t ipv6[16];
        if (inet_pton(AF_INET6, argv[2], ipv6) != 1) {
            fprintf(stderr, "Bad IPv6: %s\n", argv[2]);
            return 1;
        }
        uint16_t port = (uint16_t)atoi(argv[3]);
        int iters = (argc >= 5) ? atoi(argv[4]) : 16;
        int pad_kb = (argc >= 6) ? atoi(argv[5]) : 32;
        if (iters < 1) iters = 1;
        if (pad_kb < 0) pad_kb = 0;
        if (pad_kb > 256) pad_kb = 256;

        size_t pad_bytes = (size_t)pad_kb * 1024u;
        size_t pl_cap = pad_bytes + 512u;
        uint8_t *pl = (uint8_t *)malloc(pl_cap);
        if (!pl) return 1;
        size_t plen = ad_bplist_build_discover_padded(pl, pl_cap, pad_bytes);
        if (!plen) { free(pl); return 1; }

        pin_owl_target_ipv6(ipv6);
        struct timespec t_hs0, t_hs1;
        clock_gettime(CLOCK_MONOTONIC, &t_hs0);
        struct tls_conn *c = NULL;
        if (tls_connect_peer(ipv6, port, 6, &c) != 0 || !c) {
            fprintf(stderr, "probe-bench TLS connect failed\n");
            unpin_owl_target();
            free(pl);
            return 1;
        }
        clock_gettime(CLOCK_MONOTONIC, &t_hs1);
        double hs_ms = ((double)(t_hs1.tv_sec - t_hs0.tv_sec) * 1000.0) +
                       ((double)(t_hs1.tv_nsec - t_hs0.tv_nsec) / 1e6);
        br_ssl_session_parameters sp;
        br_ssl_engine_get_session_parameters(&c->sc.eng, &sp);

        uint8_t resp[4096];
        size_t rlen = 0;
        int status = 0;
        int ok_cnt = 0;
        uint64_t total_tx = 0;
        char peer_name[64] = {0};

        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        for (int i = 0; i < iters; i++) {
            struct timespec ti0, ti1;
            clock_gettime(CLOCK_MONOTONIC, &ti0);
            int rc = send_post_plist(c, "/Discover", pl, plen, &status, resp, sizeof(resp), &rlen);
            clock_gettime(CLOCK_MONOTONIC, &ti1);
            double ims = ((double)(ti1.tv_sec - ti0.tv_sec) * 1000.0) +
                         ((double)(ti1.tv_nsec - ti0.tv_nsec) / 1e6);
            if (rc == 0 && status == 200) {
                ok_cnt++;
                total_tx += (uint64_t)plen + 180ULL;
                if (!peer_name[0])
                    ad_bplist_find_string(resp, rlen, "ReceiverComputerName", peer_name, sizeof(peer_name));
                printf("  iter=%d ok dt=%.1fms (%.1f KB/s)\n", i, ims, (ims > 0.1) ? ((double)(plen + 180u) * 1000.0 / 1024.0 / ims) : 0.0);
                if (iters == 1) break;
                /* Apple sharingd closes TCP after /Discover; wait only on multi-iter tests */
            } else {
                printf("  iter=%d fail rc=%d http=%d dt=%.1fms\n", i, rc, status, ims);
                /* Reconnect once if Apple closes keep-alive after N requests */
                tls_close_peer(c);
                c = NULL;
                if (tls_connect_peer(ipv6, port, 3, &c) != 0 || !c) break;
                clock_gettime(CLOCK_MONOTONIC, &ti0);
                rc = send_post_plist(c, "/Discover", pl, plen, &status, resp, sizeof(resp), &rlen);
                clock_gettime(CLOCK_MONOTONIC, &ti1);
                ims = ((double)(ti1.tv_sec - ti0.tv_sec) * 1000.0) +
                      ((double)(ti1.tv_nsec - ti0.tv_nsec) / 1e6);
                if (rc == 0 && status == 200) {
                    ok_cnt++;
                    total_tx += (uint64_t)plen + 180ULL;
                    printf("  iter=%d ok(reconn) dt=%.1fms\n", i, ims);
                } else {
                    printf("  iter=%d fail(reconn) rc=%d http=%d dt=%.1fms\n", i, rc, status, ims);
                    break;
                }
            }
        }
        clock_gettime(CLOCK_MONOTONIC, &t1);
        if (c) tls_close_peer(c);
        unpin_owl_target();
        free(pl);

        double dt_s = (double)(t1.tv_sec - t0.tv_sec) + (double)(t1.tv_nsec - t0.tv_nsec) * 1e-9;
        double kbps = (dt_s > 0.001) ? ((double)total_tx / 1024.0 / dt_s) : 0.0;
        printf("PROBE_BENCH peer='%s' cipher=0x%04x hs=%.1fms ok=%d/%d tx=%lluB dt=%.3fs speed=%.1f KB/s (%.2f MB/s)\n",
               peer_name, (unsigned)sp.cipher_suite, hs_ms, ok_cnt, iters,
               (unsigned long long)total_tx, dt_s, kbps, kbps / 1024.0);
        return (ok_cnt == iters) ? 0 : 1;
    }
    if (strcmp(argv[1], "icmp6-bench") == 0 && argc >= 3) {
        /* Raw ICMPv6 1400B Echo burst benchmark over awdl0 (independent of AirDrop port 8770!) */
        unsigned int ifidx = if_nametoindex("awdl0");
        if (!ifidx) { fprintf(stderr, "no awdl0\n"); return 1; }
        struct sockaddr_in6 dst;
        memset(&dst, 0, sizeof(dst));
        dst.sin6_family = AF_INET6;
        dst.sin6_scope_id = ifidx;
        if (inet_pton(AF_INET6, argv[2], &dst.sin6_addr) != 1) {
            fprintf(stderr, "Bad IPv6: %s\n", argv[2]);
            return 1;
        }
        int count = (argc >= 4) ? atoi(argv[3]) : 64;
        int plen  = (argc >= 5) ? atoi(argv[4]) : 1380;
        int gap_us = (argc >= 6) ? atoi(argv[5]) : 400;
        if (count < 1) count = 1;
        if (count > 500) count = 500;
        if (plen < 16) plen = 16;
        if (plen > 1380) plen = 1380;
        if (gap_us < 0) gap_us = 0;
        if (gap_us > 10000) gap_us = 10000;

        int s = socket(AF_INET6, SOCK_RAW | SOCK_CLOEXEC, IPPROTO_ICMPV6);
        if (s < 0) { perror("icmp6 socket"); return 1; }
        int csum_off = 2;
        setsockopt(s, IPPROTO_IPV6, IPV6_CHECKSUM, &csum_off, sizeof(csum_off));
        struct icmp6_filter filt;
        ICMP6_FILTER_SETBLOCKALL(&filt);
        ICMP6_FILTER_SETPASS(ICMP6_ECHO_REPLY, &filt);
        setsockopt(s, IPPROTO_ICMPV6, ICMP6_FILTER, &filt, sizeof(filt));
        int hops = 255;
        setsockopt(s, IPPROTO_IPV6, IPV6_UNICAST_HOPS, &hops, sizeof(hops));
        int rcvbuf = 524288, sndbuf = 524288;
        setsockopt(s, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof(rcvbuf));
        setsockopt(s, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof(sndbuf));

        pin_owl_target_ipv6(dst.sin6_addr.s6_addr);

        uint8_t *pkt = (uint8_t *)calloc(1, 8u + (size_t)plen);
        uint8_t rxbuf[2048];
        if (!pkt) { close(s); unpin_owl_target(); return 1; }
        uint16_t ident = (uint16_t)(getpid() & 0xffffu);

        struct timespec t0, t_last_rx;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        t_last_rx = t0;
        int rx_cnt = 0;
        uint64_t tx_ts[500];
        double rtt_sum = 0.0, rtt_min = 1e9, rtt_max = 0.0;

        /* Paced burst send + non-blocking drain */
        for (int i = 0; i < count; i++) {
            struct icmp6_hdr *ih = (struct icmp6_hdr *)pkt;
            ih->icmp6_type = ICMP6_ECHO_REQUEST;
            ih->icmp6_code = 0;
            ih->icmp6_cksum = 0;
            ih->icmp6_id = htons(ident);
            ih->icmp6_seq = htons((uint16_t)i);
            struct timespec ts_now;
            clock_gettime(CLOCK_MONOTONIC, &ts_now);
            tx_ts[i] = (uint64_t)ts_now.tv_sec * 1000000ULL + (uint64_t)(ts_now.tv_nsec / 1000L);
            for (int k = 8; k < 8 + plen; k++) pkt[k] = (uint8_t)(k & 0xffu);
            (void)sendto(s, pkt, 8u + (size_t)plen, 0, (struct sockaddr *)&dst, sizeof(dst));
            /* Drain any replies so receive buffer never overflows */
            for (;;) {
                ssize_t rn = recvfrom(s, rxbuf, sizeof(rxbuf), MSG_DONTWAIT, NULL, NULL);
                if (rn < 8) break;
                const struct icmp6_hdr *rh = (const struct icmp6_hdr *)rxbuf;
                if (rh->icmp6_type == ICMP6_ECHO_REPLY && rh->icmp6_id == htons(ident)) {
                    uint16_t seq = ntohs(rh->icmp6_seq);
                    if (seq < (uint16_t)count) {
                        clock_gettime(CLOCK_MONOTONIC, &t_last_rx);
                        uint64_t rnow = (uint64_t)t_last_rx.tv_sec * 1000000ULL + (uint64_t)(t_last_rx.tv_nsec / 1000L);
                        double rtt = (double)(rnow - tx_ts[seq]) / 1000.0;
                        rtt_sum += rtt;
                        if (rtt < rtt_min) rtt_min = rtt;
                        if (rtt > rtt_max) rtt_max = rtt;
                        rx_cnt++;
                    }
                }
            }
            if (gap_us > 0) usleep((useconds_t)gap_us);
        }
        struct timespec t_txdone;
        clock_gettime(CLOCK_MONOTONIC, &t_txdone);
        double tx_dt_ms = ((double)(t_txdone.tv_sec - t0.tv_sec) * 1000.0) +
                          ((double)(t_txdone.tv_nsec - t0.tv_nsec) / 1e6);
        /* Wait up to 800ms for remaining replies */
        struct pollfd pfd = { s, POLLIN, 0 };
        while (rx_cnt < count && poll(&pfd, 1, 800) > 0) {
            ssize_t rn = recvfrom(s, rxbuf, sizeof(rxbuf), MSG_DONTWAIT, NULL, NULL);
            if (rn < 8) break;
            const struct icmp6_hdr *rh = (const struct icmp6_hdr *)rxbuf;
            if (rh->icmp6_type == ICMP6_ECHO_REPLY && rh->icmp6_id == htons(ident)) {
                uint16_t seq = ntohs(rh->icmp6_seq);
                if (seq < (uint16_t)count) {
                    clock_gettime(CLOCK_MONOTONIC, &t_last_rx);
                    uint64_t rnow = (uint64_t)t_last_rx.tv_sec * 1000000ULL + (uint64_t)(t_last_rx.tv_nsec / 1000L);
                    double rtt = (double)(rnow - tx_ts[seq]) / 1000.0;
                    rtt_sum += rtt;
                    if (rtt < rtt_min) rtt_min = rtt;
                    if (rtt > rtt_max) rtt_max = rtt;
                    rx_cnt++;
                }
            }
        }
        free(pkt);
        close(s);
        unpin_owl_target();
        double dt_s = (double)(t_last_rx.tv_sec - t0.tv_sec) + (double)(t_last_rx.tv_nsec - t0.tv_nsec) * 1e-9;
        double goodput_kbps = (dt_s > 0.005 && rx_cnt > 0) ? ((double)rx_cnt * (double)plen / 1024.0 / dt_s) : 0.0;
        printf("ICMP6_BENCH tx=%d rx=%d loss=%.1f%% len=%dB tx_dt=%.1fms rtt_min=%.1fms rtt_avg=%.1fms rtt_max=%.1fms dt=%.3fs rx_goodput=%.1f KB/s (%.2f MB/s)\n",
               count, rx_cnt, 100.0 * (count - rx_cnt) / count, plen, tx_dt_ms,
               (rx_cnt ? rtt_min : 0.0), (rx_cnt ? (rtt_sum / rx_cnt) : 0.0), rtt_max,
               dt_s, goodput_kbps, goodput_kbps / 1024.0);
        return (rx_cnt > 0) ? 0 : 1;
    }
    if (strcmp(argv[1], "test-jp2") == 0 && argc >= 3) {
        int fd = open(argv[2], O_RDONLY);
        if (fd < 0) { perror("open"); return 1; }
        uint8_t *hb = (uint8_t *)malloc(131072u);
        ssize_t n = hb ? read(fd, hb, 131072u) : -1;
        close(fd);
        if (n <= 64) { free(hb); return 1; }
        const uint8_t *tp = NULL; size_t tl = 0; int ori = 1;
        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        if (!extract_exif_jpeg_thumb(hb, (size_t)n, &tp, &tl, &ori)) {
            tp = hb; tl = (size_t)n;
        }
        uint8_t *jp2 = NULL; size_t jp2_len = 0;
        int ok = encode_jpeg_thumb_to_jp2(tp, tl, ori, &jp2, &jp2_len);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        double ms = ((double)(t1.tv_sec - t0.tv_sec) * 1000.0) + ((double)(t1.tv_nsec - t0.tv_nsec) / 1e6);
        printf("TEST_JP2 ok=%d exif_len=%zu orient=%d jp2_len=%zu dt=%.2fms\n",
               ok, tl, ori, jp2_len, ms);
        if (ok && argc >= 4) {
            int ofd = open(argv[3], O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (ofd >= 0) { (void)write(ofd, jp2, jp2_len); close(ofd); }
        }
        free(jp2);
        free(hb);
        return ok ? 0 : 1;
    }
    if (strcmp(argv[1], "direct-pipe") == 0 && argc >= 6) {
        struct discovered_peer dp;
        memset(&dp, 0, sizeof(dp));
        if (inet_pton(AF_INET6, argv[2], dp.mdns.ipv6) != 1) {
            fprintf(stderr, "Bad IPv6: %s\n", argv[2]);
            return 1;
        }
        dp.mdns.port = (uint16_t)atoi(argv[3]);
        snprintf(dp.mdns.instance, sizeof(dp.mdns.instance), "%s", argv[2]);
        uint64_t fsize = strtoull(argv[5], NULL, 10);
        return send_stream_to_peer(&dp, STDIN_FILENO, 0, argv[4], fsize);
    }
    fprintf(stderr, "unknown command\n");
    return 1;
}
