/* Minimal poll()-based libev shim for OWL on Nikon ZR Linux (zero external deps). */
#include <ev.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define MAX_IOS 16
#define MAX_TIMERS 32
#define MAX_SIGS 8

struct ev_loop {
    ev_io *ios[MAX_IOS];
    int n_ios;
    ev_timer *timers[MAX_TIMERS];
    int n_timers;
    ev_signal *sigs[MAX_SIGS];
    int n_sigs;
    int running;
    int sig_pipe[2];
};

static struct ev_loop g_default_loop;
static int g_loop_inited = 0;
static volatile sig_atomic_t g_sig_pending[64];

static ev_tstamp now_mono(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (ev_tstamp)ts.tv_sec + (ev_tstamp)ts.tv_nsec * 1e-9;
}

static void sig_trampoline(int sig) {
    if (sig > 0 && sig < 64)
        g_sig_pending[sig] = 1;
    if (g_default_loop.sig_pipe[1] >= 0) {
        unsigned char b = (unsigned char)sig;
        (void)write(g_default_loop.sig_pipe[1], &b, 1);
    }
}

struct ev_loop *ev_default_loop(unsigned int flags) {
    (void)flags;
    if (!g_loop_inited) {
        memset(&g_default_loop, 0, sizeof(g_default_loop));
        g_default_loop.sig_pipe[0] = -1;
        g_default_loop.sig_pipe[1] = -1;
        if (pipe2(g_default_loop.sig_pipe, O_NONBLOCK | O_CLOEXEC) < 0) {
            g_default_loop.sig_pipe[0] = -1;
            g_default_loop.sig_pipe[1] = -1;
        }
        g_loop_inited = 1;
    }
    return &g_default_loop;
}

void ev_break(struct ev_loop *loop, int how) {
    (void)how;
    if (loop)
        loop->running = 0;
}

void ev_io_init(ev_io *w, void (*cb)(struct ev_loop *, ev_io *, int), int fd, int events) {
    w->active = 0;
    w->fd = fd;
    w->events = events;
    w->pending_revents = 0;
    w->cb = cb;
}

void ev_io_start(struct ev_loop *loop, ev_io *w) {
    if (!loop || !w || w->active)
        return;
    if (loop->n_ios < MAX_IOS) {
        loop->ios[loop->n_ios++] = w;
        w->active = 1;
    }
}

void ev_io_stop(struct ev_loop *loop, ev_io *w) {
    if (!loop || !w || !w->active)
        return;
    for (int i = 0; i < loop->n_ios; i++) {
        if (loop->ios[i] == w) {
            loop->ios[i] = loop->ios[--loop->n_ios];
            break;
        }
    }
    w->active = 0;
    w->pending_revents = 0;
}

void ev_feed_event(struct ev_loop *loop, void *w_ptr, int revents) {
    if (!loop || !w_ptr)
        return;
    ev_io *w = (ev_io *)w_ptr;
    w->pending_revents |= (revents ? revents : EV_READ);
}

void ev_timer_init(ev_timer *w, void (*cb)(struct ev_loop *, ev_timer *, int), ev_tstamp after, ev_tstamp repeat) {
    w->active = 0;
    w->at = after;
    w->repeat = repeat;
    w->cb = cb;
}

void ev_timer_set(ev_timer *w, ev_tstamp after, ev_tstamp repeat) {
    w->at = after;
    w->repeat = repeat;
}

void ev_timer_start(struct ev_loop *loop, ev_timer *w) {
    if (!loop || !w)
        return;
    if (w->active)
        ev_timer_stop(loop, w);
    w->at = now_mono() + (w->at > 0.0 ? w->at : 0.0);
    if (loop->n_timers < MAX_TIMERS) {
        loop->timers[loop->n_timers++] = w;
        w->active = 1;
    }
}

void ev_timer_stop(struct ev_loop *loop, ev_timer *w) {
    if (!loop || !w || !w->active)
        return;
    for (int i = 0; i < loop->n_timers; i++) {
        if (loop->timers[i] == w) {
            loop->timers[i] = loop->timers[--loop->n_timers];
            break;
        }
    }
    w->active = 0;
}

void ev_timer_again(struct ev_loop *loop, ev_timer *w) {
    if (!loop || !w)
        return;
    if (w->repeat > 0.0) {
        ev_timer_stop(loop, w);
        w->at = w->repeat;
        ev_timer_start(loop, w);
    } else {
        ev_timer_stop(loop, w);
    }
}

void ev_signal_init(ev_signal *w, void (*cb)(struct ev_loop *, ev_signal *, int), int signum) {
    w->active = 0;
    w->signum = signum;
    w->cb = cb;
}

void ev_signal_start(struct ev_loop *loop, ev_signal *w) {
    if (!loop || !w || w->active || w->signum <= 0 || w->signum >= 64)
        return;
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sig_trampoline;
    sa.sa_flags = SA_RESTART;
    sigemptyset(&sa.sa_mask);
    sigaction(w->signum, &sa, NULL);
    if (loop->n_sigs < MAX_SIGS) {
        loop->sigs[loop->n_sigs++] = w;
        w->active = 1;
    }
}

void ev_signal_stop(struct ev_loop *loop, ev_signal *w) {
    if (!loop || !w || !w->active)
        return;
    for (int i = 0; i < loop->n_sigs; i++) {
        if (loop->sigs[i] == w) {
            loop->sigs[i] = loop->sigs[--loop->n_sigs];
            break;
        }
    }
    w->active = 0;
}

int ev_run(struct ev_loop *loop, int flags) {
    (void)flags;
    if (!loop)
        return 0;
    loop->running = 1;

    while (loop->running) {
        /* 1. Deliver any fed I/O events first (bounded per iteration) */
        int fed = 0;
        for (int i = 0; i < loop->n_ios && loop->running; i++) {
            ev_io *w = loop->ios[i];
            if (w->active && w->pending_revents) {
                int rev = w->pending_revents;
                w->pending_revents = 0;
                fed = 1;
                if (w->cb)
                    w->cb(loop, w, rev);
            }
        }

        /* 2. Snapshot timers: callbacks may stop/rearm timers. Each watcher
         * runs at most once per turn so a zero-delay TX timer cannot starve RX. */
        ev_tstamp now = now_mono();
        ev_timer *timers[MAX_TIMERS];
        int n_timers = loop->n_timers;
        memcpy(timers, loop->timers, (size_t)n_timers * sizeof(timers[0]));
        for (int i = 0; i < n_timers && loop->running; i++) {
            ev_timer *t = timers[i];
            if (!t->active) continue;
            if (t->at <= now) {
                if (t->repeat > 0.0) {
                    t->at = now + t->repeat;
                } else {
                    ev_timer_stop(loop, t);
                }
                if (t->cb)
                    t->cb(loop, t, EV_TIMER);
            }
        }
        if (!loop->running)
            break;

        /* Include events fed and deadlines changed by timer callbacks before
         * deciding whether poll may sleep. Otherwise an idle TAP can cost an
         * extra 50 ms per batch while ACKs/TX work are already pending. */
        ev_tstamp next_at = now_mono() + 0.05;
        for (int i = 0; i < loop->n_timers; i++) {
            ev_timer *t = loop->timers[i];
            if (t->active && t->at < next_at) next_at = t->at;
        }
        for (int i = 0; i < loop->n_ios; i++) {
            if (loop->ios[i]->active && loop->ios[i]->pending_revents) fed = 1;
        }

        /* 3. Poll active I/O fds + signal self-pipe */
        struct pollfd pfds[MAX_IOS + 1];
        ev_io *p_ios[MAX_IOS];
        int np = 0;
        for (int i = 0; i < loop->n_ios; i++) {
            ev_io *w = loop->ios[i];
            if (w->active && w->fd >= 0) {
                pfds[np].fd = w->fd;
                pfds[np].events = ((w->events & EV_READ) ? POLLIN : 0) | ((w->events & EV_WRITE) ? POLLOUT : 0);
                pfds[np].revents = 0;
                p_ios[np] = w;
                np++;
            }
        }
        int sig_idx = -1;
        if (loop->sig_pipe[0] >= 0) {
            sig_idx = np;
            pfds[np].fd = loop->sig_pipe[0];
            pfds[np].events = POLLIN;
            pfds[np].revents = 0;
            np++;
        }

        int timeout_ms = 0;
        if (!fed) {
            ev_tstamp dt = next_at - now_mono();
            if (dt > 0.0) {
                timeout_ms = (int)(dt * 1000.0);
                if (timeout_ms < 1)
                    timeout_ms = 1;
            }
        }

        int r = poll(pfds, (nfds_t)np, timeout_ms);
        if (r > 0) {
            if (sig_idx >= 0 && (pfds[sig_idx].revents & POLLIN)) {
                unsigned char tmp[32];
                while (read(loop->sig_pipe[0], tmp, sizeof(tmp)) > 0) {}
                for (int i = 0; i < loop->n_sigs && loop->running; i++) {
                    ev_signal *s = loop->sigs[i];
                    if (s->active && g_sig_pending[s->signum]) {
                        g_sig_pending[s->signum] = 0;
                        if (s->cb)
                            s->cb(loop, s, EV_SIGNAL);
                    }
                }
            }
            for (int i = 0; i < np && loop->running; i++) {
                if (i == sig_idx)
                    continue;
                if (pfds[i].revents) {
                    ev_io *w = p_ios[i];
                    if (w->active && w->cb) {
                        int rev = ((pfds[i].revents & POLLIN) ? EV_READ : 0) |
                                  ((pfds[i].revents & POLLOUT) ? EV_WRITE : 0);
                        w->cb(loop, w, rev ? rev : EV_READ);
                    }
                }
            }
        }
    }
    return 0;
}
