"""Compile the production module-wait function against deterministic OS doubles.

No camera, fork, module loading, or ARM build occurs in these host tests.
Run: uv run python tests/test_airdrop_module_wait.py
"""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "src/zvp_airdrop.c").read_text(encoding="utf-8")
function = source[source.index("static int ad_module_call("):source.index("static int ad_gpio_set(")]
prefix = r'''
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#define WNOHANG 1
#define SIGKILL 9
#define POLLIN 1
#ifndef WIFEXITED
#define WIFEXITED(s) (((s) & 127) == 0)
#endif
#ifndef WEXITSTATUS
#define WEXITSTATUS(s) (((s) >> 8) & 255)
#endif
#ifdef _WIN32
typedef int mock_pid_t;
#define pid_t mock_pid_t
#endif
struct pollfd { int fd; short events; short revents; };
static pid_t s_module_pid = -1;
static int forks, waits, sleeps, kills, polls, closes, mode;
static unsigned char pipe_val;
static int mock_pipe(int fds[2]) { fds[0] = 10; fds[1] = 11; return 0; }
static int mock_close(int fd) { (void)fd; closes++; return 0; }
static int mock_poll(struct pollfd *p, unsigned long n, int to) {
    (void)n; (void)to;
    polls++;
    if (mode == 1) { sleeps++; return 0; } /* stuck child */
    if (mode == 5 && polls == 1) { sleeps++; return 0; } /* ECHILD before pipe byte */
    if (mode == 7) { p[0].revents = POLLIN; return 1; } /* pipe EOF without byte */
    p[0].revents = POLLIN;
    return 1;
}
static ssize_t mock_read(int fd, void *buf, size_t cnt) {
    (void)fd; (void)cnt;
    if (mode == 7) return 0;
    *(unsigned char *)buf = pipe_val;
    return 1;
}
static ssize_t mock_write(int fd, const void *buf, size_t cnt) {
    (void)fd; (void)buf; return (ssize_t)cnt;
}
static int mock_fork(void) { forks++; if (mode == 4) { errno = EAGAIN; return -1; } return 42; }
static int mock_waitpid(int p, int *st, int flags) {
    (void)flags;
    waits++;
    if (mode == 1) return 0; /* stuck, including after SIGKILL */
    if (mode == 3 && waits == 1) { errno = EINTR; return -1; }
    if (mode == 5 || mode == 6 || mode == 7) { errno = ECHILD; return -1; } /* reaped by im.elf SIGCHLD */
    if (st) *st = mode == 2 ? (EIO << 8) : 0;
    return p;
}
static int mock_usleep(unsigned int n) { (void)n; sleeps++; return 0; }
static int mock_kill(int p, int sig) { assert(p == 42 && sig == SIGKILL); kills++; return 0; }
static long mock_syscall(long nr, unsigned long a, unsigned long b, unsigned long c) {
    (void)nr; (void)a; (void)b; (void)c; abort();
}
#define pipe mock_pipe
#define close mock_close
#define poll mock_poll
#define read mock_read
#define write mock_write
#define fork mock_fork
#define waitpid mock_waitpid
#define usleep mock_usleep
#define kill mock_kill
#define syscall mock_syscall
#define _exit exit
#define zvp_logf(...) ((void)0)
'''
suffix = r'''
static void reset(int m, unsigned char v) {
    s_module_pid = -1; forks = waits = sleeps = kills = polls = closes = 0; mode = m; pipe_val = v;
}
int main(void) {
    reset(0, 0); assert(ad_module_call(1, 0, 0, 0) == 0); assert(s_module_pid == -1);
    reset(2, EIO); assert(ad_module_call(1, 0, 0, 0) == -EIO); assert(s_module_pid == -1);
    reset(3, 0); assert(ad_module_call(1, 0, 0, 0) == 0); assert(waits == 2);
    reset(4, 0); assert(ad_module_call(1, 0, 0, 0) == -EAGAIN); assert(waits == 0);
    reset(5, 0); assert(ad_module_call(1, 0, 0, 0) == 0); assert(s_module_pid == -1 && polls == 2);
    reset(6, EEXIST); assert(ad_module_call(1, 0, 0, 0) == -EEXIST); assert(s_module_pid == -1);
    reset(7, 0); assert(ad_module_call(1, 0, 0, 0) == -EIO); assert(s_module_pid == -1);
    reset(1, 0); assert(ad_module_call(1, 0, 0, 0) == -ETIMEDOUT);
    assert(kills == 1 && sleeps == 150 && s_module_pid == 42);
    assert(ad_module_call(1, 0, 0, 0) == -EBUSY); assert(forks == 1);
    mode = 0; pipe_val = 0; assert(ad_module_call(1, 0, 0, 0) == 0); assert(forks == 2);
    puts("AirDrop module wait: 10 scenarios passed");
}
'''
with tempfile.TemporaryDirectory(prefix="airdrop-host-test-") as tmp:
    src = Path(tmp) / "test.c"
    exe = Path(tmp) / ("test.exe" if os.name == "nt" else "test")
    src.write_text(prefix + function + suffix, encoding="utf-8")
    subprocess.run([os.environ.get("CC", "cc"), "-Wall", "-Wextra", "-Werror", str(src), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True, timeout=10)
