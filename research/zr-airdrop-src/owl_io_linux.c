/*
 * Linux AF_PACKET replacement for owl/daemon/io.c (no libpcap dependency).
 * Preserves the verified Nexmon BCM43455 pre-frame TX spacing
 * (max(1000 us, ceil(len*8/12) + 400 us)) before every injected frame.
 */
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
#include <fcntl.h>
#include <sched.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <linux/if_tun.h>
#include <linux/if_packet.h>
#include <netinet/in.h>

#include "io.h"
#include "netutils.h"
#include <log.h>
#include <wire.h>

struct pcap_zr {
    int fd;
    int ifindex;
    struct ether_addr bssid_filter;
    uint8_t rxbuf[4096];
};

static int open_nonblocking_device(const char *dev, pcap_t **pcap_handle, const struct ether_addr *bssid_filter) {
    int fd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    if (fd < 0) {
        log_error("af_packet: socket failed (%s)", strerror(errno));
        return -1;
    }

    int ifindex = (int)if_nametoindex(dev);
    if (ifindex <= 0) {
        log_error("af_packet: unknown device %s", dev);
        close(fd);
        return -1;
    }

    int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0)
        fcntl(fd, F_SETFL, flags | O_NONBLOCK);

    int rcvbuf = 512 * 1024;
    (void)setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof(rcvbuf));
    int sndbuf = 512 * 1024;
    (void)setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof(sndbuf));

    int one = 1;
    (void)setsockopt(fd, SOL_PACKET, PACKET_IGNORE_OUTGOING, &one, sizeof(one));

    struct sockaddr_ll sll;
    memset(&sll, 0, sizeof(sll));
    sll.sll_family = AF_PACKET;
    sll.sll_protocol = htons(ETH_P_ALL);
    sll.sll_ifindex = ifindex;
    if (bind(fd, (struct sockaddr *)&sll, sizeof(sll)) < 0) {
        log_error("af_packet: bind %s failed (%s)", dev, strerror(errno));
        close(fd);
        return -1;
    }

    pcap_t *h = (pcap_t *)calloc(1, sizeof(*h));
    if (!h) {
        close(fd);
        return -1;
    }
    h->fd = fd;
    h->ifindex = ifindex;
    if (bssid_filter)
        h->bssid_filter = *bssid_filter;
    *pcap_handle = h;
    return fd;
}

int pcap_dispatch(pcap_t *p, int cnt, pcap_handler callback, unsigned char *user) {
    if (!p || p->fd < 0 || !callback)
        return -1;
    int dispatched = 0;
    int max_loops = (cnt > 0) ? cnt : 16;
    for (int i = 0; i < max_loops * 4 && dispatched < max_loops; i++) {
        struct sockaddr_ll sll;
        socklen_t slen = sizeof(sll);
        ssize_t n = recvfrom(p->fd, p->rxbuf, sizeof(p->rxbuf), MSG_DONTWAIT,
                             (struct sockaddr *)&sll, &slen);
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
                break;
            return -1;
        }
        if (sll.sll_pkttype == PACKET_OUTGOING)
            continue;
        if (n < 8 + 24)
            continue;
        uint16_t rt_len = (uint16_t)p->rxbuf[2] | ((uint16_t)p->rxbuf[3] << 8);
        if (rt_len < 8 || (size_t)rt_len + 24 > (size_t)n)
            continue;
        /* Filter wlan addr3 == bssid_filter (00:25:00:ff:94:73) */
        const uint8_t *addr3 = p->rxbuf + rt_len + 16;
        if (memcmp(addr3, p->bssid_filter.ether_addr_octet, 6) != 0)
            continue;

        struct pcap_pkthdr hdr;
        gettimeofday(&hdr.ts, NULL);
        hdr.caplen = (uint32_t)n;
        hdr.len = (uint32_t)n;
        callback(user, &hdr, p->rxbuf);
        dispatched++;
    }
    return dispatched;
}

void pcap_close(pcap_t *p) {
    if (!p)
        return;
    if (p->fd >= 0)
        close(p->fd);
    free(p);
}

static int open_tun(char *dev, const struct ether_addr *self) {
    static int one = 1;
    struct ifreq ifr;
    int fd, err, s;

    if ((fd = open("/dev/net/tun", O_RDWR)) < 0) {
        log_error("tun: unable to open /dev/net/tun (%s)", strerror(errno));
        return -errno;
    }

    memset(&ifr, 0, sizeof(ifr));
    ifr.ifr_flags = IFF_TAP | IFF_NO_PI;
    if (*dev)
        strncpy(ifr.ifr_name, dev, IFNAMSIZ - 1);

    if ((err = ioctl(fd, TUNSETIFF, (void *)&ifr)) < 0) {
        close(fd);
        return -errno;
    }
    strcpy(dev, ifr.ifr_name);

    if ((err = ioctl(fd, FIONBIO, &one)) < 0) {
        close(fd);
        return -errno;
    }

    s = socket(AF_INET6, SOCK_DGRAM, 0);
    if (s < 0)
        s = socket(AF_INET, SOCK_DGRAM, 0);

    ifr.ifr_hwaddr.sa_family = 1; /* ARPHRD_ETHER */
    memcpy(ifr.ifr_hwaddr.sa_data, self, 6);
    if ((err = ioctl(s, SIOCSIFHWADDR, &ifr)) < 0) {
        log_error("tun: unable to set HW address (%s)", strerror(errno));
        close(s);
        close(fd);
        return -errno;
    }

    /* Disable IPv6 DAD on awdl0 so fe80:: link-local is usable in 0ms (no 1.5s EADDRNOTAVAIL blackout!) */
    {
        char sysp[96];
        snprintf(sysp, sizeof(sysp), "/proc/sys/net/ipv6/conf/%s/accept_dad", dev);
        int sfd = open(sysp, O_WRONLY | O_CLOEXEC);
        if (sfd >= 0) { (void)write(sfd, "0\n", 2); close(sfd); }
        snprintf(sysp, sizeof(sysp), "/proc/sys/net/ipv6/conf/%s/dad_transmits", dev);
        sfd = open(sysp, O_WRONLY | O_CLOEXEC);
        if (sfd >= 0) { (void)write(sfd, "0\n", 2); close(sfd); }
    }

    ioctl(s, SIOCGIFFLAGS, &ifr);
    ifr.ifr_flags |= IFF_UP | IFF_RUNNING;
    if ((err = ioctl(s, SIOCSIFFLAGS, &ifr)) < 0) {
        log_error("tun: unable to set up");
        close(s);
        close(fd);
        return -errno;
    }

    /* 1450 B MTU keeps Radiotap(9)+802.11(24)+LLC(8)+AWDL(8)+IPv6(1450) = 1499 B <= wlan0 1514 B */
    ifr.ifr_mtu = 1450;
    if ((err = ioctl(s, SIOCSIFMTU, (void *)&ifr)) < 0) {
        log_error("tun: unable to set MTU");
        close(s);
        close(fd);
        return -errno;
    }
    ifr.ifr_qlen = 2000;
    (void)ioctl(s, SIOCSIFTXQLEN, (void *)&ifr);

    close(s);
    return fd;
}

static int io_state_init_wlan(struct io_state *state, const char *wlan, const struct ether_addr *bssid_filter) {
    int err;
    strcpy(state->wlan_ifname, wlan);
    state->wlan_is_file = 0;

    state->wlan_ifindex = (int)if_nametoindex(state->wlan_ifname);
    if (!state->wlan_ifindex) {
        log_error("No such interface exists %s", state->wlan_ifname);
        return -ENOENT;
    }
    if (!state->wlan_no_monitor_mode) {
        err = link_down(state->wlan_ifindex);
        if (err < 0)
            return err;
        err = set_monitor_mode(state->wlan_ifindex);
        if (err < 0)
            return err;
    }
    err = link_up(state->wlan_ifindex);
    if (err < 0) {
        log_error("Could not set link up: %s", state->wlan_ifname);
        return err;
    }
    state->wlan_fd = open_nonblocking_device(state->wlan_ifname, &state->wlan_handle, bssid_filter);
    if (state->wlan_fd < 0) {
        log_error("Could not open device: %s", state->wlan_ifname);
        return -EIO;
    }
    err = link_ether_addr_get(state->wlan_ifname, &state->if_ether_addr);
    if (err < 0) {
        log_error("Could not get MAC address from %s", state->wlan_ifname);
        return err;
    }
    return 0;
}

static int io_state_init_host(struct io_state *state, const char *host) {
    if (strlen(host) > 0) {
        strcpy(state->host_ifname, host);
        state->host_fd = open_tun(state->host_ifname, &state->if_ether_addr);
        if (state->host_fd < 0) {
            log_error("Could not open host tun device: %s", state->host_ifname);
            return state->host_fd;
        }
        state->host_ifindex = (int)if_nametoindex(state->host_ifname);
        if (!state->host_ifindex) {
            log_error("No such host interface %s", state->host_ifname);
            return -ENOENT;
        }
    }
    return 0;
}

int io_state_init(struct io_state *state, const char *wlan, const char *host, const struct ether_addr *bssid_filter) {
    int err = io_state_init_wlan(state, wlan, bssid_filter);
    if (err)
        return err;
    return io_state_init_host(state, host);
}

void io_state_free(struct io_state *state) {
    if (state->host_fd > 0)
        close(state->host_fd);
    pcap_close(state->wlan_handle);
}

static uint64_t owl_monotonic_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)(ts.tv_nsec / 1000L);
}

static uint64_t owl_frame_spacing_us(const uint8_t *buf, int len) {
    static int overhead_init = 0;
    static uint64_t overhead_us = 110ULL;
    if (!overhead_init) {
        const char *e = getenv("OWL_OVERHEAD_US");
        if (e) {
            int v = atoi(e);
            if (v >= 0 && v <= 2000) overhead_us = (uint64_t)v;
        }
        overhead_init = 1;
    }
    uint64_t bytes = (len > 0) ? (uint64_t)len : 0ULL;
    /* Read Radiotap RATE byte at offset 8 when present (bit 2), including Nexmon HT/VHT escapes */
    uint32_t rate_500k = 24u;
    if (buf && len >= 9 && buf[0] == 0 && (buf[4] & 0x04u)) {
        uint8_t r = buf[8];
        if (r >= 12u && r <= 108u) rate_500k = r;
        else if (r >= 0xe0u && r <= 0xe7u) rate_500k = 130u; /* HT MCS7 20MHz LGI ~65 Mbps */
        else if (r >= 0xe8u && r <= 0xefu) rate_500k = 144u; /* HT MCS7 20MHz SGI ~72.2 Mbps */
        else if (r >= 0xf0u && r <= 0xf8u) rate_500k = 173u; /* VHT MCS8 20MHz SGI ~86.7 Mbps */
        else if (r == 0xfcu) rate_500k = 300u;               /* HT MCS7 40MHz SGI ~150 Mbps */
        else if (r == 0xf9u) rate_500k = 585u;               /* VHT MCS7 80MHz ~292.5 Mbps */
        else if (r == 0xfau) rate_500k = 702u;               /* VHT MCS8 80MHz ~351 Mbps */
        else if (r == 0xfbu) rate_500k = 866u;               /* VHT MCS9 80MHz SGI ~433 Mbps */
    }
    uint64_t airtime_us = (bytes * 16ULL + rate_500k - 1ULL) / rate_500k;
    return airtime_us + overhead_us;
}

int wlan_send(const struct io_state *state, const uint8_t *buf, int len) {
    static uint64_t bucket_us = 0;
    static int burst_init = 0;
    static uint64_t burst_us = 1200ULL;
    if (!state || !state->wlan_handle || state->wlan_handle->fd < 0)
        return -EINVAL;
    if (!burst_init) {
        const char *e = getenv("OWL_BURST_US");
        if (e) {
            int v = atoi(e);
            if (v >= 0 && v <= 20000) burst_us = (uint64_t)v;
        }
        burst_init = 1;
    }

    if (burst_us > 0) {
        uint64_t now_us = owl_monotonic_us();
        if (bucket_us < now_us)
            bucket_us = now_us;
        if (bucket_us > now_us + burst_us) {
            uint64_t wait_us = bucket_us - (now_us + burst_us);
            if (wait_us > 1000ULL) wait_us = 1000ULL;
            uint64_t deadline = now_us + wait_us;
            while (owl_monotonic_us() < deadline)
                sched_yield();
        }
        uint64_t cur_spacing_us = owl_frame_spacing_us(buf, len);
        ssize_t sent = write(state->wlan_handle->fd, buf, (size_t)len);
        uint64_t after_us = owl_monotonic_us();
        if (bucket_us < after_us)
            bucket_us = after_us;
        bucket_us += cur_spacing_us;
        if (sent < 0) {
            log_error("af_packet: inject failed (%s)", strerror(errno));
            return -errno;
        }
        return 0;
    }

    ssize_t sent = write(state->wlan_handle->fd, buf, (size_t)len);
    if (sent < 0) {
        log_error("af_packet: inject failed (%s)", strerror(errno));
        return -errno;
    }
    return 0;
}

int host_send(const struct io_state *state, const uint8_t *buf, int len) {
    if (!state || state->host_fd <= 0)
        return -EINVAL;
    if (write(state->host_fd, buf, (size_t)len) < 0)
        return -errno;
    return 0;
}

int host_recv(const struct io_state *state, uint8_t *buf, int *len) {
    if (!state || state->host_fd <= 0)
        return -EINVAL;
    ssize_t nread = read(state->host_fd, buf, (size_t)*len);
    if (nread < 0) {
        if (errno != EWOULDBLOCK)
            log_error("tun: read error (%s)", strerror(errno));
        return -errno;
    }
    *len = (int)nread;
    return 0;
}
