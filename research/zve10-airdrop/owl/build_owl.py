#!/usr/bin/env python3
"""Compile static ARMv7 Linux OWL (AWDL daemon) for Sony ZV-E10."""
import glob
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
ZR_SRC = os.path.join(REPO_ROOT, "research", "zr-airdrop-src")
OUT_BIN = os.path.join(HERE, "owl.elf")


def zig_cc_cmd():
    py = sys.executable
    try:
        subprocess.check_call([py, "-m", "ziglang", "version"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return [py, "-m", "ziglang", "cc"]
    except Exception:
        zig = shutil.which("zig")
        if zig:
            return [zig, "cc"]
        sys.exit("Missing zig compiler: install `pip install ziglang` or `zig` in PATH")


def main():
    owl_src = sorted(glob.glob(os.path.join(ZR_SRC, "owl", "src", "*.c")))
    rt_src = [os.path.join(ZR_SRC, "owl", "radiotap", "radiotap.c")]
    daemon_src = [
        os.path.join(ZR_SRC, "owl", "daemon", "owl.c"),
        os.path.join(ZR_SRC, "owl", "daemon", "core.c"),
        os.path.join(ZR_SRC, "owl_io_linux.c"),
        os.path.join(HERE, "owl_netutils_zve10.c"),
        os.path.join(ZR_SRC, "ev_poll.c"),
    ]

    # Create tiny shim headers directory (only ev.h and pcap/pcap.h, so musl provides standard libc/linux headers!)
    shim_inc = os.path.join(HERE, "shim_inc")
    os.makedirs(os.path.join(shim_inc, "pcap"), exist_ok=True)
    for rel in ["ev.h", os.path.join("pcap", "pcap.h")]:
        src_h = os.path.join(ZR_SRC, "include", rel)
        dst_h = os.path.join(shim_inc, rel)
        with open(src_h, "rb") as sf, open(dst_h, "wb") as df:
            df.write(sf.read())

    cmd = [
        *zig_cc_cmd(),
        "-target", "arm-linux-musleabi", "-static", "-mcpu=cortex_a5",
        "-O2", "-s", "-D_GNU_SOURCE", "-Wno-unused-parameter",
        "-include", os.path.join(HERE, "compat.h"),
        f"-I{shim_inc}",
        f"-I{os.path.join(ZR_SRC, 'owl', 'src')}",
        f"-I{os.path.join(ZR_SRC, 'owl', 'daemon')}",
        f"-I{os.path.join(ZR_SRC, 'owl', 'radiotap')}",
        *owl_src, *rt_src, *daemon_src,
        "-lm",
        "-o", OUT_BIN,
    ]
    print("Building owl.elf with", len(owl_src) + len(rt_src) + len(daemon_src), "source files...")
    subprocess.check_call(cmd)
    print(f"SUCCESS: {OUT_BIN} ({os.path.getsize(OUT_BIN)} bytes)")


if __name__ == "__main__":
    main()
