#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define EV_READ  0x01
#define EV_WRITE 0x02
#define EV_TIMER 0x00000100
#define EV_SIGNAL 0x00000400
#define EVBREAK_ONE 1
#define EVBREAK_ALL 2
#define EV_DEFAULT ev_default_loop(0)

struct ev_loop;
typedef double ev_tstamp;

typedef struct ev_io {
    int active;
    int fd;
    int events;
    int pending_revents;
    void *data;
    void (*cb)(struct ev_loop *loop, struct ev_io *w, int revents);
} ev_io;

typedef struct ev_timer {
    int active;
    ev_tstamp at;
    ev_tstamp repeat;
    void *data;
    void (*cb)(struct ev_loop *loop, struct ev_timer *w, int revents);
} ev_timer;

typedef struct ev_signal {
    int active;
    int signum;
    void *data;
    void (*cb)(struct ev_loop *loop, struct ev_signal *w, int revents);
} ev_signal;

struct ev_loop *ev_default_loop(unsigned int flags);
int ev_run(struct ev_loop *loop, int flags);
void ev_break(struct ev_loop *loop, int how);
void ev_io_init(ev_io *w, void (*cb)(struct ev_loop *, ev_io *, int), int fd, int events);
void ev_io_start(struct ev_loop *loop, ev_io *w);
void ev_io_stop(struct ev_loop *loop, ev_io *w);
void ev_feed_event(struct ev_loop *loop, void *w, int revents);
void ev_timer_init(ev_timer *w, void (*cb)(struct ev_loop *, ev_timer *, int), ev_tstamp after, ev_tstamp repeat);
void ev_timer_set(ev_timer *w, ev_tstamp after, ev_tstamp repeat);
void ev_timer_start(struct ev_loop *loop, ev_timer *w);
void ev_timer_stop(struct ev_loop *loop, ev_timer *w);
void ev_timer_again(struct ev_loop *loop, ev_timer *w);
void ev_signal_init(ev_signal *w, void (*cb)(struct ev_loop *, ev_signal *, int), int signum);
void ev_signal_start(struct ev_loop *loop, ev_signal *w);
void ev_signal_stop(struct ev_loop *loop, ev_signal *w);
#ifdef __cplusplus
}
#endif
