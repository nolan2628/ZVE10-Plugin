/*
 * zve10_ad_probe.c - Standalone static ARMv7 Linux test tool for Sony ZV-E10 BCM4339 Nexmon.
 *
 * Subcommands:
 *   gpio <port> <pin> <val>      Toggle /dev/gpio ioctl 0xc0104702 (9=WL_REG_ON, 17=OFF)
 *   rx <ifname> <seconds>        Capture raw Radiotap + 802.11 frames via AF_PACKET SOCK_RAW
 *   tx <ifname> <count>          Inject test Radiotap + 802.11 AWDL Action frame(s) via AF_PACKET
 *   chan <ifname> <ch>           Set BCM4339 20MHz channel via Broadcom WLC_SET_VAR "chanspec" ioctl
 */
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/if_packet.h>
#include <net/ethernet.h>
#include <net/if.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#define GPIO_IOCTL_SET  0xc0104702UL
#define SIOCDEVPRIVATE_WL 0x89f0UL
#define WLC_UP          2
#define WLC_SET_PM      86
#define WLC_GET_MONITOR 107
#define WLC_SET_MONITOR 108
#define WLC_GET_VAR     262
#define WLC_SET_VAR     263

struct sony_gpio_req {
    uint32_t unk0;
    uint8_t  port;
    uint8_t  pad5[3];
    uint8_t  pin;
    uint8_t  pad9[3];
    uint32_t val;
};

struct wl_ioctl {
    uint32_t cmd;
    void    *buf;
    uint32_t len;
    uint8_t  set;
    uint8_t  pad[3];
    uint32_t used;
    uint32_t needed;
};

static int wl_do_ioctl(const char *ifname, uint32_t cmd, void *buf, uint32_t len, uint8_t set) {
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return -errno;
    struct wl_ioctl ioc;
    memset(&ioc, 0, sizeof(ioc));
    ioc.cmd = cmd;
    ioc.buf = buf;
    ioc.len = len;
    ioc.set = set;
    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, ifname, IFNAMSIZ - 1);
    ifr.ifr_data = (char *)&ioc;
    int rc = ioctl(s, SIOCDEVPRIVATE_WL, &ifr);
    int e = errno;
    close(s);
    return (rc < 0) ? -e : 0;
}

static int wl_set_iovar_u32(const char *ifname, const char *name, uint32_t val) {
    uint8_t buf[64];
    size_t nlen = strlen(name) + 1;
    if (nlen + 4 > sizeof(buf)) return -EINVAL;
    memcpy(buf, name, nlen);
    memcpy(buf + nlen, &val, 4);
    return wl_do_ioctl(ifname, WLC_SET_VAR, buf, (uint32_t)(nlen + 4), 1);
}

static uint32_t ch_to_bcm_chanspec(int ch) {
    /* D11AC chanspec (BCM4339A0): 20MHz = 0x1000, 2G = 0x0000, 5G = 0xc000 -> 2G: 0x1000|ch, 5G: 0xd000|ch */
    if (ch <= 14) return (uint32_t)(0x1000u | (uint32_t)ch);
    return (uint32_t)(0xd000u | (uint32_t)ch);
}

static int cmd_gpio(int port, int pin, int val) {
    int fd = open("/dev/gpio", O_RDWR);
    if (fd < 0) {
        printf("open /dev/gpio failed: %s\n", strerror(errno));
        return 1;
    }
    struct sony_gpio_req req;
    memset(&req, 0, sizeof(req));
    req.unk0 = 0;
    req.port = (uint8_t)port;
    req.pin  = (uint8_t)pin;
    req.val  = (uint32_t)val;
    int rc = ioctl(fd, GPIO_IOCTL_SET, &req);
    int e = errno;
    close(fd);
    printf("gpio port=%d pin=%d val=%d -> rc=%d (err=%d)\n", port, pin, val, rc, rc < 0 ? e : 0);
    return (rc < 0) ? 1 : 0;
}

static int open_raw(const char *ifname) {
    int fd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    if (fd < 0) {
        printf("socket(AF_PACKET) failed: %s\n", strerror(errno));
        return -1;
    }
    int ifidx = (int)if_nametoindex(ifname);
    if (ifidx <= 0) {
        printf("if_nametoindex(%s) failed\n", ifname);
        close(fd);
        return -1;
    }
    struct sockaddr_ll sll;
    memset(&sll, 0, sizeof(sll));
    sll.sll_family = AF_PACKET;
    sll.sll_protocol = htons(ETH_P_ALL);
    sll.sll_ifindex = ifidx;
    if (bind(fd, (struct sockaddr *)&sll, sizeof(sll)) < 0) {
        printf("bind(%s) failed: %s\n", ifname, strerror(errno));
        close(fd);
        return -1;
    }
    return fd;
}

static int cmd_rx(const char *ifname, int secs) {
    int fd = open_raw(ifname);
    if (fd < 0) return 1;

    struct timeval tv = { 0, 200000 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    time_t t0 = time(NULL);
    int total = 0, rt_ok = 0, mgmt = 0, action = 0, awdl = 0;
    uint8_t buf[4096];
    static const uint8_t awdl_bssid[6] = { 0x00, 0x25, 0x00, 0xff, 0x94, 0x73 };

    while (time(NULL) - t0 < secs) {
        struct sockaddr_ll sll;
        socklen_t slen = sizeof(sll);
        ssize_t n = recvfrom(fd, buf, sizeof(buf), 0, (struct sockaddr *)&sll, &slen);
        if (n <= 0) continue;
        if (sll.sll_pkttype == PACKET_OUTGOING) continue;
        total++;
        if (n >= 32 && buf[0] == 0 && buf[1] == 0) {
            uint16_t rt_len = (uint16_t)buf[2] | ((uint16_t)buf[3] << 8);
            if (rt_len >= 8 && (ssize_t)(rt_len + 24) <= n) {
                rt_ok++;
                const uint8_t *dot11 = buf + rt_len;
                uint8_t fc0 = dot11[0];
                uint8_t type = (fc0 >> 2) & 3;
                uint8_t subtype = (fc0 >> 4) & 0xf;
                if (type == 0) mgmt++;
                if (type == 0 && subtype == 0xd) action++;
                int is_awdl = (memcmp(dot11 + 16, awdl_bssid, 6) == 0);
                if (is_awdl) awdl++;
                if (rt_ok <= 12 || (is_awdl && awdl <= 10)) {
                    uint16_t freq = (rt_len >= 20) ? ((uint16_t)buf[18] | ((uint16_t)buf[19] << 8)) : 0;
                    int8_t sig = (rt_len >= 23) ? (int8_t)buf[22] : 0;
                    printf("RX #%d len=%zd rt=%u freq=%u sig=%d fc=0x%02x%02x bssid=%02x:%02x:%02x:%02x:%02x:%02x%s\n",
                           rt_ok, n, rt_len, freq, (int)sig, dot11[0], dot11[1],
                           dot11[16], dot11[17], dot11[18], dot11[19], dot11[20], dot11[21],
                           is_awdl ? " [AWDL!]" : "");
                }
            }
        }
    }
    close(fd);
    printf("SUMMARY secs=%d total=%d rt_ok=%d mgmt=%d action=%d awdl=%d\n",
           secs, total, rt_ok, mgmt, action, awdl);
    return 0;
}

static int cmd_tx(const char *ifname, int count) {
    int fd = open_raw(ifname);
    if (fd < 0) return 1;

    /* Minimal 12-byte Radiotap (FLAGS + RATE=12 -> 6Mbps) + 802.11 Vendor Action frame (AWDL BSSID) */
    uint8_t pkt[128];
    memset(pkt, 0, sizeof(pkt));
    /* Radiotap header (10 bytes: ver=0, pad=0, len=10, present=FLAGS|RATE=0x06, flags=0, rate=12) */
    pkt[0] = 0x00; pkt[1] = 0x00;
    pkt[2] = 0x0a; pkt[3] = 0x00;
    pkt[4] = 0x06; pkt[5] = 0x00; pkt[6] = 0x00; pkt[7] = 0x00;
    pkt[8] = 0x00; /* flags */
    pkt[9] = 12;   /* 6 Mbps */

    /* 802.11 Management Action (0xd0 0x00), dst=ff:ff:ff:ff:ff:ff, src=02:5a:56:45:10:01, bssid=00:25:00:ff:94:73 */
    uint8_t *m = pkt + 10;
    m[0] = 0xd0; m[1] = 0x00;
    m[2] = 0x00; m[3] = 0x00;
    memset(m + 4, 0xff, 6);
    m[10] = 0x02; m[11] = 0x5a; m[12] = 0x56; m[13] = 0x45; m[14] = 0x10; m[15] = 0x01;
    m[16] = 0x00; m[17] = 0x25; m[18] = 0x00; m[19] = 0xff; m[20] = 0x94; m[21] = 0x73;
    m[22] = 0x00; m[23] = 0x00;
    /* Vendor-specific Action body: cat=0x7f, OUI=00:17:f2, type=0x08 (AWDL), ver=0x10, subtype=0x00 */
    m[24] = 0x7f; m[25] = 0x00; m[26] = 0x17; m[27] = 0xf2;
    m[28] = 0x08; m[29] = 0x10; m[30] = 0x00; m[31] = 0x00;
    size_t pkt_len = 10 + 36;

    int ok = 0;
    for (int i = 0; i < count; i++) {
        m[22] = (uint8_t)((i & 0xf) << 4);
        m[23] = (uint8_t)(i >> 4);
        ssize_t wr = write(fd, pkt, pkt_len);
        if (wr == (ssize_t)pkt_len) ok++;
        else printf("TX #%d err=%s\n", i, strerror(errno));
        usleep(5000);
    }
    close(fd);
    printf("TX_DONE sent=%d/%d\n", ok, count);
    return (ok == count) ? 0 : 1;
}

static int hci_cmd_quiet(int fd, const uint8_t *cmd, size_t len, uint8_t *rx_out, int *rx_len) {
    size_t off = 0;
    while (off < len) {
        ssize_t w = write(fd, cmd + off, len - off);
        if (w < 0) {
            if (errno == EAGAIN || errno == EINTR) {
                struct pollfd wpfd = { fd, POLLOUT, 0 };
                (void)poll(&wpfd, 1, 50);
                continue;
            }
            return -1;
        }
        off += (size_t)w;
    }
    uint8_t rx[64];
    int got = 0;
    int need = 7;
    struct timespec t0;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    uint64_t t0_ms = (uint64_t)t0.tv_sec * 1000ULL + (uint64_t)(t0.tv_nsec / 1000000L);
    for (;;) {
        ssize_t r = read(fd, rx + got, sizeof(rx) - (size_t)got);
        if (r > 0) {
            got += (int)r;
            if (got >= 3) need = 3 + rx[2];
            if (got >= need) break;
            continue;
        }
        struct timespec tn;
        clock_gettime(CLOCK_MONOTONIC, &tn);
        uint64_t el = ((uint64_t)tn.tv_sec * 1000ULL + (uint64_t)(tn.tv_nsec / 1000000L)) - t0_ms;
        if (el >= 350ULL) break;
        struct pollfd rpfd = { fd, POLLIN, 0 };
        if (poll(&rpfd, 1, (int)(350ULL - el)) <= 0) break;
    }
    if (rx_out && got > 0) memcpy(rx_out, rx, (size_t)(got < 64 ? got : 64));
    if (rx_len) *rx_len = got;
    return (got >= 7 && rx[0] == 0x04 && rx[1] == 0x0e && rx[6] == 0x00) ? 0 : -1;
}

static int hci_cmd(int fd, const uint8_t *cmd, size_t len, const char *name) {
    uint8_t rx[64];
    int got = 0;
    int ok = hci_cmd_quiet(fd, cmd, len, rx, &got);
    printf("HCI %-16s rx(%d):", name, got);
    for (int i = 0; i < got && i < 16; i++) printf(" %02x", rx[i]);
    printf("\n");
    return ok;
}

static int load_bt_hcd(int fd, const char *path) {
    int hfd = open(path, O_RDONLY);
    if (hfd < 0) {
        printf("HCD open %s failed: %s\n", path, strerror(errno));
        return -1;
    }
    static const uint8_t vsc_dl[] = { 0x01, 0x2e, 0xfc, 0x00 };
    if (hci_cmd(fd, vsc_dl, sizeof(vsc_dl), "DownloadMini") != 0) {
        close(hfd);
        return -1;
    }
    usleep(50000);

    uint8_t pkt[260];
    int count = 0;
    for (;;) {
        uint8_t hdr[3];
        ssize_t r = read(hfd, hdr, 3);
        if (r == 0) break;
        if (r != 3) { printf("HCD short hdr\n"); close(hfd); return -1; }
        uint8_t plen = hdr[2];
        pkt[0] = 0x01;
        pkt[1] = hdr[0];
        pkt[2] = hdr[1];
        pkt[3] = plen;
        size_t got = 0;
        while (got < plen) {
            ssize_t pr = read(hfd, pkt + 4 + got, plen - got);
            if (pr <= 0) { printf("HCD short payload\n"); close(hfd); return -1; }
            got += (size_t)pr;
        }
        if (hci_cmd_quiet(fd, pkt, 4u + plen, NULL, NULL) != 0) {
            printf("HCD cmd #%d (op=0x%02x%02x len=%u) failed\n", count, hdr[1], hdr[0], plen);
            close(hfd);
            return -1;
        }
        count++;
        /* Launch RAM opcode = 0xfc4e */
        if (hdr[0] == 0x4e && hdr[1] == 0xfc) break;
    }
    close(hfd);
    printf("HCD loaded %s (%d cmds)\n", path, count);
    usleep(120000);
    return 0;
}

static int ble_start_airdrop_adv(int fd) {
    /* Stop any existing adv first (ignore error if not advertising) */
    static const uint8_t hci_dis[5] = { 0x01, 0x0a, 0x20, 0x01, 0x00 };
    (void)hci_cmd_quiet(fd, hci_dis, sizeof(hci_dis), NULL, NULL);

    /* Fresh Random Resolvable address (top 2 bits = 01 for RPA -> wakes Apple sharingd instantly!) */
    uint8_t hci_addr[10] = { 0x01, 0x05, 0x20, 0x06, 0x11, 0x22, 0x33, 0x44, 0x55, 0x5a };
    int ufd = open("/dev/urandom", O_RDONLY);
    if (ufd >= 0) {
        (void)read(ufd, hci_addr + 4, 6);
        close(ufd);
        hci_addr[9] = (uint8_t)((hci_addr[9] & 0x3fu) | 0x40u);
    }
    if (hci_cmd(fd, hci_addr, sizeof(hci_addr), "LE_SetRandAddr") != 0) return -1;

    /* Fast BLE interval: 20ms..30ms (0x0020..0x0030) for instant iPhone/MacBook wake-up! */
    static const uint8_t hci_parm[19] = {
        0x01, 0x06, 0x20, 0x0f,
        0x20, 0x00, 0x30, 0x00,
        0x00, 0x01, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x07, 0x00
    };
    if (hci_cmd(fd, hci_parm, sizeof(hci_parm), "LE_SetAdvParm") != 0) return -1;

    /* Exact 27-byte Apple Continuity AirDrop Type 0x05 wake-up beacon */
    static const uint8_t hci_data[36] = {
        0x01, 0x08, 0x20, 0x20,
        27,
        0x02, 0x01, 0x1A,
        0x17, 0xFF, 0x4C, 0x00, 0x05, 0x12,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x01,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00,
        0x00, 0x00, 0x00, 0x00
    };
    if (hci_cmd(fd, hci_data, sizeof(hci_data), "LE_SetAdvData") != 0) return -1;

    static const uint8_t hci_en[5] = { 0x01, 0x0a, 0x20, 0x01, 0x01 };
    return hci_cmd(fd, hci_en, sizeof(hci_en), "LE_SetAdvEn");
}

static int open_tty_bt(int use_rtscts) {
    int fd = open("/dev/ttyBT", O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) return -1;
    struct termios tio;
    memset(&tio, 0, sizeof(tio));
    tcgetattr(fd, &tio);
    cfmakeraw(&tio);
    cfsetispeed(&tio, B115200);
    cfsetospeed(&tio, B115200);
    tio.c_cflag |= (CLOCAL | CREAD | CS8);
    if (use_rtscts) tio.c_cflag |= CRTSCTS;
    else tio.c_cflag &= ~CRTSCTS;
    tcsetattr(fd, TCSANOW, &tio);
    tcflush(fd, TCIOFLUSH);
    return fd;
}

static int cmd_ble(int p1, int pin1, int p2, int pin2, int enable, int fast_mode) {
    setvbuf(stdout, NULL, _IONBF, 0);
    if (!enable) {
        (void)unlink("/tmp/zve10_ad/.bt_hcd_loaded");
        if (p1 >= 0 && p1 != 255) cmd_gpio(p1, pin1, 17);
        if (p2 >= 0 && p2 != 255) cmd_gpio(p2, pin2, 17);
        return 0;
    }

    int lfd = open("/tmp/zve10_ad/.bt.lock", O_WRONLY | O_CREAT, 0644);
    if (lfd >= 0 && flock(lfd, LOCK_EX | LOCK_NB) != 0 &&
        (errno == EWOULDBLOCK || errno == EAGAIN)) {
        close(lfd);
        printf("BLE_AIRDROP_BEACON=BUSY_SKIP\n");
        return 0;
    }

    /* Fast path: ONLY if /usr/bin/bt_firm.hcd was ALREADY loaded since boot! */
    if (fast_mode && access("/tmp/zve10_ad/.bt_hcd_loaded", F_OK) == 0) {
        int ffd = open_tty_bt(1);
        if (ffd >= 0) {
            if (ble_start_airdrop_adv(ffd) == 0) {
                close(ffd);
                if (lfd >= 0) close(lfd);
                printf("BLE_AIRDROP_BEACON=ACTIVE_FAST\n");
                return 0;
            }
            close(ffd);
        }
        ffd = open_tty_bt(0);
        if (ffd >= 0) {
            if (ble_start_airdrop_adv(ffd) == 0) {
                close(ffd);
                if (lfd >= 0) close(lfd);
                printf("BLE_AIRDROP_BEACON=ACTIVE_FAST\n");
                return 0;
            }
            close(ffd);
        }
    }

    if (p1 >= 0 && p1 != 255) cmd_gpio(p1, pin1, 17);
    if (p2 >= 0 && p2 != 255) cmd_gpio(p2, pin2, 17);
    (void)unlink("/tmp/zve10_ad/.bt_hcd_loaded");
    usleep(100000);
    if (p1 >= 0 && p1 != 255) cmd_gpio(p1, pin1, 9);
    if (p2 >= 0 && p2 != 255) cmd_gpio(p2, pin2, 9);
    usleep(250000);
    int fd = open_tty_bt(1);
    if (fd < 0) {
        printf("open /dev/ttyBT failed: %s\n", strerror(errno));
        if (lfd >= 0) close(lfd);
        return 1;
    }
    usleep(30000);
    tcflush(fd, TCIOFLUSH);

    static const uint8_t hci_reset[] = { 0x01, 0x03, 0x0c, 0x00 };
    if (hci_cmd(fd, hci_reset, sizeof(hci_reset), "Reset(CTS)") != 0) {
        close(fd);
        fd = open_tty_bt(0);
        if (fd < 0 || hci_cmd(fd, hci_reset, sizeof(hci_reset), "Reset(noCTS)") != 0) {
            if (fd >= 0) close(fd);
            if (lfd >= 0) close(lfd);
            return 1;
        }
    }

    /* Load Sony's BCM4339A0 Bluetooth patchram firmware so BLE RF PA is calibrated! */
    if (load_bt_hcd(fd, "/usr/bin/bt_firm.hcd") == 0) {
        tcflush(fd, TCIOFLUSH);
        hci_cmd(fd, hci_reset, sizeof(hci_reset), "PostHCD_Reset");
        int mfd = open("/tmp/zve10_ad/.bt_hcd_loaded", O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (mfd >= 0) close(mfd);
    }
    static const uint8_t hci_ver[] = { 0x01, 0x01, 0x10, 0x00 };
    hci_cmd(fd, hci_ver, sizeof(hci_ver), "ReadLocalVer");

    int ok = ble_start_airdrop_adv(fd);
    close(fd);
    if (lfd >= 0) close(lfd);
    printf("BLE_AIRDROP_BEACON=%s\n", ok == 0 ? "ACTIVE" : "FAILED");
    return (ok == 0) ? 0 : 1;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("usage: ad_probe gpio <port> <pin> <val> | rx <if> <sec> | tx <if> <cnt> | chan <if> <ch>\n");
        return 0;
    }
    if (strcmp(argv[1], "ping") == 0) {
        printf("ZVE10_AD_PROBE_OK\n");
        return 0;
    }
    if (strcmp(argv[1], "gpio") == 0 && argc >= 5) {
        return cmd_gpio(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]));
    }
    if (strcmp(argv[1], "rx") == 0 && argc >= 4) {
        return cmd_rx(argv[2], atoi(argv[3]));
    }
    if (strcmp(argv[1], "tx") == 0 && argc >= 4) {
        return cmd_tx(argv[2], atoi(argv[3]));
    }
    if (strcmp(argv[1], "chan") == 0 && argc >= 4) {
        int ch = atoi(argv[3]);
        uint32_t cs = ch_to_bcm_chanspec(ch);
        int rc = wl_set_iovar_u32(argv[2], "chanspec", cs);
        printf("chan %s ch=%d chanspec=0x%04x -> rc=%d\n", argv[2], ch, cs, rc);
        return rc != 0;
    }
    if (strcmp(argv[1], "mon") == 0 && argc >= 4) {
        uint32_t v = (uint32_t)atoi(argv[3]);
        int rc = wl_do_ioctl(argv[2], WLC_SET_MONITOR, &v, 4, 1);
        printf("monitor %s val=%u -> rc=%d\n", argv[2], v, rc);
        return rc != 0;
    }
    if (strcmp(argv[1], "ble") == 0 && argc >= 7) {
        return cmd_ble(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), atoi(argv[5]), atoi(argv[6]), 0);
    }
    if (strcmp(argv[1], "ble-fast") == 0 && argc >= 7) {
        return cmd_ble(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), atoi(argv[5]), atoi(argv[6]), 1);
    }
    printf("unknown cmd\n");
    return 1;
}
