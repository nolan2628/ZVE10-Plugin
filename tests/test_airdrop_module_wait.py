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
#include <stdio.h>
#include <stdlib.h>
#define WNOHANG 1
#define SIGKILL 9
#ifndef WIFEXITED
#define WIFEXITED(s) (((s) & 127) == 0)
#endif
#ifndef WEXITSTATUS
#define WEXITSTATUS(s) (((s) >> 8) & 255)
#endif
typedef int pid_t;
static pid_t s_module_pid = -1;
static int forks, waits, sleeps, kills, mode;
static int mock_fork(void) { forks++; if (mode == 4) { errno = EAGAIN; return -1; } return 42; }
static int mock_waitpid(int p, int *st, int flags) {
    (void)flags;
    waits++;
    if (mode == 1) return 0; /* stuck, including after SIGKILL */
    if (mode == 3 && waits == 1) { errno = EINTR; return -1; }
    if (st) *st = mode == 2 ? (EIO << 8) : 0;
    return p;
}
static int mock_usleep(unsigned int n) { (void)n; sleeps++; return 0; }
static int mock_kill(int p, int sig) { assert(p == 42 && sig == SIGKILL); kills++; return 0; }
static long mock_syscall(long nr, unsigned long a, unsigned long b, unsigned long c) {
    (void)nr; (void)a; (void)b; (void)c; abort();
}
#define fork mock_fork
#define waitpid mock_waitpid
#define usleep mock_usleep
#define kill mock_kill
#define syscall mock_syscall
#define _exit exit
#define zvp_logf(...) ((void)0)
'''
suffix = r'''
static void reset(int m) { s_module_pid = -1; forks = waits = sleeps = kills = 0; mode = m; }
int main(void) {
    reset(0); assert(ad_module_call(1, 0, 0, 0) == 0); assert(s_module_pid == -1);
    reset(2); assert(ad_module_call(1, 0, 0, 0) == -EIO);
    reset(3); assert(ad_module_call(1, 0, 0, 0) == 0); assert(waits == 2);
    reset(4); assert(ad_module_call(1, 0, 0, 0) == -EAGAIN); assert(waits == 0);
    reset(1); assert(ad_module_call(1, 0, 0, 0) == -ETIMEDOUT);
    assert(kills == 1 && sleeps == 150 && s_module_pid == 42);
    assert(ad_module_call(1, 0, 0, 0) == -EBUSY); assert(forks == 1);
    mode = 0; assert(ad_module_call(1, 0, 0, 0) == 0); assert(forks == 2);
    puts("AirDrop module wait: 7 scenarios passed");
}
'''
with tempfile.TemporaryDirectory(prefix="airdrop-host-test-") as tmp:
    src = Path(tmp) / "test.c"
    exe = Path(tmp) / ("test.exe" if os.name == "nt" else "test")
    src.write_text(prefix + function + suffix, encoding="utf-8")
    subprocess.run([os.environ.get("CC", "cc"), "-Wall", "-Wextra", "-Werror", str(src), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True, timeout=10)
