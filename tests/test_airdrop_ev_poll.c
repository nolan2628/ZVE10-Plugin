/* Run on Linux: cc -D_GNU_SOURCE -Iresearch/zr-airdrop-src/include
 * tests/test_airdrop_ev_poll.c -o /tmp/test-ad-ev && /tmp/test-ad-ev */
#include <assert.h>
#include <poll.h>
#include <stdio.h>
static int checked_timeout;
static int expect_no_sleep;
static int test_poll(struct pollfd *fds, nfds_t n, int timeout)
{
    if (expect_no_sleep) {
        assert(timeout == 0);
        checked_timeout++;
    }
    return poll(fds, n, 0);
}
#define poll test_poll
#include "../research/zr-airdrop-src/ev_poll.c"
#undef poll

static int calls;
static ev_io reader;
static void got_io(struct ev_loop *loop, ev_io *w, int events)
{
    (void)w; (void)events;
    assert(calls == 1); /* RX must run between repeated zero-delay timers. */
    ev_break(loop, EVBREAK_ALL);
}
static void repeat_now(struct ev_loop *loop, ev_timer *timer, int events)
{
    (void)events;
    assert(++calls < 100); /* Bound failure on the old starving loop. */
    ev_timer_set(timer, 0, 0);
    ev_timer_start(loop, timer);
}
static void feed_io(struct ev_loop *loop, ev_timer *timer, int events)
{
    (void)timer; (void)events;
    calls++;
    ev_feed_event(loop, &reader, EV_READ);
    expect_no_sleep = 1;
}
int main(void)
{
    alarm(5);
    struct ev_loop loop = { .sig_pipe = {-1, -1} };
    int fd[2];
    assert(pipe(fd) == 0);
    assert(write(fd[1], "x", 1) == 1);
    ev_io_init(&reader, got_io, fd[0], EV_READ);
    ev_io_start(&loop, &reader);
    ev_timer timer;
    ev_timer_init(&timer, repeat_now, 0, 0);
    ev_timer_start(&loop, &timer);
    ev_run(&loop, 0);
    ev_timer_stop(&loop, &timer);
    ev_io_stop(&loop, &reader);
    close(fd[0]); close(fd[1]);

    /* No ready fd: a timer feeds work after the pending-event pass. */
    calls = 0;
    ev_io_init(&reader, got_io, -1, EV_READ);
    ev_io_start(&loop, &reader);
    ev_timer_init(&timer, feed_io, 0, 0);
    ev_timer_start(&loop, &timer);
    ev_run(&loop, 0);
    assert(checked_timeout > 0);
    puts("AirDrop event-loop regressions passed");
    return 0;
}
