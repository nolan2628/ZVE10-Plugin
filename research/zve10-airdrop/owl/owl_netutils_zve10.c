/*
 * ZV-E10 Broadcom bcmdhd (BCM4339A0 Nexmon) + NETLINK_ROUTE netutils for OWL.
 * Replaces nl80211 channel switching with Broadcom SIOCDEVPRIVATE WLC_SET_VAR "chanspec"
 * (<1ms synchronous ioctl directly on wlan0, works on stock ZV-E10 Linux 3.0.27 bcmdhd.ko).
 */
#include "netutils.h"
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <ieee80211.h>
#include <log.h>

#define SIOCDEVPRIVATE_WL 0x89f0UL
#define WLC_UP            2
#define WLC_SET_PM        86
#define WLC_SET_MONITOR   108
#define WLC_SET_VAR       263

struct bcm_wl_ioctl {
    uint32_t cmd;
    void    *buf;
    uint32_t len;
    uint8_t  set;
    uint8_t  pad[3];
    uint32_t used;
    uint32_t needed;
};

static int g_rt_fd = -1;
static int g_wl_fd = -1;
static uint32_t g_nl_seq = 1;
static int8_t g_chan_hw[256];
static int g_cur_chan = 6;
static int g_peer_cnt = 0;
static struct in6_addr g_peers[32];
static int g_peers_n = 0;

static void write_owl_peers(void) {
    int fd = open("/tmp/zve10_ad/owl_peers", O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0)
        return;
    for (int i = 0; i < g_peers_n; i++) {
        char ip[INET6_ADDRSTRLEN + 2];
        if (inet_ntop(AF_INET6, &g_peers[i], ip, INET6_ADDRSTRLEN)) {
            size_t n = strlen(ip);
            ip[n++] = '\n';
            (void)write(fd, ip, n);
        }
    }
    close(fd);
}

static void write_owl_stat(void) {
    int fd = open("/tmp/zve10_ad/owl_stat", O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0)
        return;
    char buf[32];
    int n = snprintf(buf, sizeof(buf), "%d %d\n", g_cur_chan, g_peer_cnt);
    if (n > 0)
        (void)write(fd, buf, (size_t)n);
    close(fd);
}

static int wl_ioctl_ifidx(int ifindex, uint32_t cmd, void *buf, uint32_t len, uint8_t set) {
    char ifname[IFNAMSIZ];
    if (!if_indextoname((unsigned int)ifindex, ifname))
        return -ENODEV;
    if (g_wl_fd < 0) {
        g_wl_fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
        if (g_wl_fd < 0)
            return -errno;
    }
    struct bcm_wl_ioctl ioc;
    memset(&ioc, 0, sizeof(ioc));
    ioc.cmd = cmd;
    ioc.buf = buf;
    ioc.len = len;
    ioc.set = set;

    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, ifname, IFNAMSIZ - 1);
    ifr.ifr_data = (char *)&ioc;

    if (ioctl(g_wl_fd, SIOCDEVPRIVATE_WL, &ifr) < 0)
        return -errno;
    return 0;
}

static int wl_set_u32(int ifindex, uint32_t cmd, uint32_t val) {
    return wl_ioctl_ifidx(ifindex, cmd, &val, sizeof(val), 1);
}

static int wl_set_iovar_u32(int ifindex, const char *name, uint32_t val) {
    uint8_t buf[64];
    size_t nlen = strlen(name) + 1;
    if (nlen + 4 > sizeof(buf))
        return -EINVAL;
    memcpy(buf, name, nlen);
    memcpy(buf + nlen, &val, 4);
    return wl_ioctl_ifidx(ifindex, WLC_SET_VAR, buf, (uint32_t)(nlen + 4), 1);
}

static uint32_t bcm_chanspec_20mhz(int channel) {
    /* BCM4339A0 (D11AC): 20MHz = 0x1000, 2G = 0x0000, 5G = 0xc000 */
    if (channel <= 14)
        return (uint32_t)(0x1000u | (uint32_t)channel);
    return (uint32_t)(0xd000u | (uint32_t)channel);
}

static uint32_t bcm_chanspec_80mhz(int channel) {
    /* BCM4339A0 (D11AC): 80MHz = 0x2000, 5G = 0xc000, CTL_SB = LL(0x000), LU(0x100), UL(0x200), UU(0x300) */
    switch (channel) {
        case 36:  return 0xe02au; /* 36/80  (center 42, LL) */
        case 40:  return 0xe12au; /* 40/80  (center 42, LU) */
        case 44:  return 0xe22au; /* 44/80  (center 42, UL) */
        case 48:  return 0xe32au; /* 48/80  (center 42, UU) */
        case 149: return 0xe09bu; /* 149/80 (center 155, LL) */
        case 153: return 0xe19bu; /* 153/80 (center 155, LU) */
        case 157: return 0xe29bu; /* 157/80 (center 155, UL) */
        case 161: return 0xe39bu; /* 161/80 (center 155, UU) */
        default:  return 0u;
    }
}

static int open_rt_socket(void) {
    int fd = socket(AF_NETLINK, SOCK_RAW | SOCK_CLOEXEC, NETLINK_ROUTE);
    if (fd < 0)
        return -errno;
    struct sockaddr_nl sa;
    memset(&sa, 0, sizeof(sa));
    sa.nl_family = AF_NETLINK;
    if (bind(fd, (struct sockaddr *)&sa, sizeof(sa)) < 0) {
        int e = -errno;
        close(fd);
        return e;
    }
    return fd;
}

static uint8_t *nla_append(uint8_t *p, uint16_t type, const void *data, uint16_t len) {
    struct nlattr *nla = (struct nlattr *)p;
    nla->nla_len = (uint16_t)(NLA_HDRLEN + len);
    nla->nla_type = type;
    if (len && data)
        memcpy(p + NLA_HDRLEN, data, len);
    return p + NLA_ALIGN(nla->nla_len);
}

int netutils_init(void) {
    g_rt_fd = open_rt_socket();
    if (g_rt_fd < 0)
        return g_rt_fd;
    g_wl_fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (g_wl_fd < 0) {
        int e = -errno;
        close(g_rt_fd);
        g_rt_fd = -1;
        return e;
    }
    return 0;
}

void netutils_cleanup(void) {
    if (g_wl_fd >= 0) { close(g_wl_fd); g_wl_fd = -1; }
    if (g_rt_fd >= 0) { close(g_rt_fd); g_rt_fd = -1; }
}

static int rt_neigh_op(int ifindex, uint16_t type, uint16_t flags,
                       const struct ether_addr *eth, const struct in6_addr *in6) {
    uint8_t buf[256];
    memset(buf, 0, sizeof(buf));
    struct nlmsghdr *nlh = (struct nlmsghdr *)buf;
    struct ndmsg *ndm = (struct ndmsg *)(buf + NLMSG_HDRLEN);
    ndm->ndm_family = AF_INET6;
    ndm->ndm_ifindex = ifindex;
    ndm->ndm_state = NUD_PERMANENT;
    uint8_t *p = buf + NLMSG_HDRLEN + NLMSG_ALIGN(sizeof(struct ndmsg));
    p = nla_append(p, NDA_DST, in6, sizeof(*in6));
    if (eth)
        p = nla_append(p, NDA_LLADDR, eth, sizeof(*eth));

    nlh->nlmsg_len = (uint32_t)(p - buf);
    nlh->nlmsg_type = type;
    nlh->nlmsg_flags = NLM_F_REQUEST | NLM_F_ACK | flags;
    nlh->nlmsg_seq = g_nl_seq++;

    struct sockaddr_nl dst;
    memset(&dst, 0, sizeof(dst));
    dst.nl_family = AF_NETLINK;
    if (sendto(g_rt_fd, buf, nlh->nlmsg_len, 0, (struct sockaddr *)&dst, sizeof(dst)) < 0)
        return -errno;
    uint8_t rx[512];
    ssize_t n = recv(g_rt_fd, rx, sizeof(rx), 0);
    if (n >= (ssize_t)(NLMSG_HDRLEN + sizeof(int))) {
        struct nlmsghdr *rh = (struct nlmsghdr *)rx;
        if (rh->nlmsg_type == NLMSG_ERROR) {
            struct nlmsgerr *er = (struct nlmsgerr *)NLMSG_DATA(rh);
            return er->error;
        }
    }
    return 0;
}

int neighbor_add(int ifindex, const struct ether_addr *eth, const struct in6_addr *in6) {
    int rc = rt_neigh_op(ifindex, RTM_NEWNEIGH, NLM_F_CREATE | NLM_F_REPLACE, eth, in6);
    if (rc == 0) {
        int found = 0;
        for (int i = 0; i < g_peers_n; i++) {
            if (memcmp(&g_peers[i], in6, sizeof(*in6)) == 0) { found = 1; break; }
        }
        if (!found && g_peers_n < 32) {
            g_peers[g_peers_n++] = *in6;
        }
        g_peer_cnt = g_peers_n;
        write_owl_stat();
        write_owl_peers();
    }
    return rc;
}

int neighbor_remove(int ifindex, const struct in6_addr *in6) {
    int rc = rt_neigh_op(ifindex, RTM_DELNEIGH, 0, NULL, in6);
    if (rc == 0) {
        for (int i = 0; i < g_peers_n; i++) {
            if (memcmp(&g_peers[i], in6, sizeof(*in6)) == 0) {
                g_peers[i] = g_peers[--g_peers_n];
                break;
            }
        }
        g_peer_cnt = g_peers_n;
        write_owl_stat();
        write_owl_peers();
    }
    return rc;
}

void rfc4291_addr(const struct ether_addr *eth, struct in6_addr *in6) {
    memset(in6, 0, sizeof(*in6));
    in6->s6_addr[0] = 0xfe;
    in6->s6_addr[1] = 0x80;
    in6->s6_addr[8] = eth->ether_addr_octet[0] ^ 0x02;
    in6->s6_addr[9] = eth->ether_addr_octet[1];
    in6->s6_addr[10] = eth->ether_addr_octet[2];
    in6->s6_addr[11] = 0xff;
    in6->s6_addr[12] = 0xfe;
    in6->s6_addr[13] = eth->ether_addr_octet[3];
    in6->s6_addr[14] = eth->ether_addr_octet[4];
    in6->s6_addr[15] = eth->ether_addr_octet[5];
}

int neighbor_add_rfc4291(int ifindex, const struct ether_addr *eth) {
    struct in6_addr in6;
    rfc4291_addr(eth, &in6);
    return neighbor_add(ifindex, eth, &in6);
}

int neighbor_remove_rfc4291(int ifindex, const struct ether_addr *eth) {
    struct in6_addr in6;
    rfc4291_addr(eth, &in6);
    return neighbor_remove(ifindex, &in6);
}

static int wl_set_country_us(int ifindex) {
    /* Broadcom wl_country_t: char country_abbrev[4], int32_t rev, char ccode[4] */
    uint8_t buf[32];
    memset(buf, 0, sizeof(buf));
    memcpy(buf, "country", 8);
    buf[8] = 'U'; buf[9] = 'S';
    int32_t rev = -1;
    memcpy(buf + 12, &rev, 4);
    buf[16] = 'U'; buf[17] = 'S';
    return wl_ioctl_ifidx(ifindex, WLC_SET_VAR, buf, 20u, 1);
}

int set_monitor_mode(int ifindex) {
    (void)wl_set_country_us(ifindex);
    (void)wl_set_iovar_u32(ifindex, "mpc", 0u);
    (void)wl_set_u32(ifindex, WLC_UP, 0u);
    (void)wl_set_u32(ifindex, WLC_SET_PM, 0u);
    (void)wl_set_iovar_u32(ifindex, "sgi_tx", 1u);
    (void)wl_set_iovar_u32(ifindex, "allmulti", 1u);
    int rc = wl_set_u32(ifindex, WLC_SET_MONITOR, 2u); /* MONITOR_RADIOTAP */
    if (rc < 0)
        log_error("wl monitor 2 failed (%d)", rc);
    return rc;
}

int is_channel_available(int ifindex, const int channel, bool *is_available) {
    (void)ifindex;
    *is_available = (channel > 0 && channel < 200 &&
                     ieee80211_channel_to_frequency(channel) > 0 &&
                     g_chan_hw[channel] >= 0);
    return 0;
}

int set_channel(int ifindex, int channel) {
    static int want_bw = -1;
    if (channel <= 0 || channel >= 200 || g_chan_hw[channel] < 0)
        return -EINVAL;
    if (ieee80211_channel_to_frequency(channel) <= 0)
        return -EINVAL;

    if (want_bw < 0) {
        const char *ebw = getenv("OWL_BW");
        want_bw = (ebw && atoi(ebw) == 80) ? 80 : 20;
    }

    int rc = -1;
    if (want_bw == 80) {
        uint32_t cs80 = bcm_chanspec_80mhz(channel);
        if (cs80)
            rc = wl_set_iovar_u32(ifindex, "chanspec", cs80);
    }
    if (rc < 0) {
        uint32_t cs = bcm_chanspec_20mhz(channel);
        rc = wl_set_iovar_u32(ifindex, "chanspec", cs);
        if (rc < 0) {
            g_chan_hw[channel] = -1;
            log_warn("wl chanspec %d (0x%04x) failed (%d)", channel, cs, rc);
            return rc;
        }
    }
    g_chan_hw[channel] = 1;
    g_cur_chan = channel;
    return 0;
}

int owl_chan_supported_hw(int ifindex, int channel, int restore_chan) {
    if (channel <= 0 || channel >= 200 || ieee80211_channel_to_frequency(channel) <= 0)
        return 0;
    if (g_chan_hw[channel] == 0) {
        int rc = set_channel(ifindex, channel);
        if (rc == 0 && restore_chan > 0 && restore_chan != channel)
            (void)set_channel(ifindex, restore_chan);
    }
    return (g_chan_hw[channel] > 0) ? 1 : 0;
}

int set_channel_fd(void) {
    return -1;
}

void set_channel_drain(void) {
}

static int link_updown(int ifindex, int up) {
    char name[IFNAMSIZ];
    if (!if_indextoname((unsigned int)ifindex, name))
        return -ENODEV;
    int s = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (s < 0)
        return -errno;
    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, name, IFNAMSIZ - 1);
    if (ioctl(s, SIOCGIFFLAGS, &ifr) < 0) {
        int e = -errno;
        close(s);
        return e;
    }
    if (up)
        ifr.ifr_flags |= IFF_UP;
    else
        ifr.ifr_flags &= (short)~IFF_UP;
    int r = (ioctl(s, SIOCSIFFLAGS, &ifr) < 0) ? -errno : 0;
    close(s);
    return r;
}

int link_up(int ifindex) { return link_updown(ifindex, 1); }
int link_down(int ifindex) { return link_updown(ifindex, 0); }

int link_ether_addr_get(const char *ifname, struct ether_addr *addr) {
    int s = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (s < 0)
        return -errno;
    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, ifname, IFNAMSIZ - 1);
    int r = ioctl(s, SIOCGIFHWADDR, &ifr);
    int e = errno;
    close(s);
    if (r < 0)
        return -e;
    memcpy(addr->ether_addr_octet, ifr.ifr_hwaddr.sa_data, 6);
    return 0;
}

int get_hostname(char *name, size_t len) {
    if (gethostname(name, len) < 0 || !name[0]) {
        strncpy(name, "Sony-ZV-E10", len - 1);
        name[len - 1] = '\0';
    }
    return 0;
}
