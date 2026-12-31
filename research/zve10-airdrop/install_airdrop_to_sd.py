#!/usr/bin/env python3
"""
Push the 4 AirDrop runtime assets to the camera over USB and trigger
libzve10plugin.so's built-in libInfraFsys.so sync so they are written
permanently onto the camera's SD card at /ZVP/AIRDROP/ (zero card reader needed!).
"""
import argparse
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
DEFAULT_SD_DIR = os.path.join(REPO_ROOT, "sd-card-ready", "ZVP", "AIRDROP")

sys.path.insert(0, os.path.join(REPO_ROOT, "third_party", "camtool"))
sys.path.insert(0, os.path.join(REPO_ROOT, "third_party", "pmca"))
import cam

FILES = [
    "bcm4339_nexmon.bin",
    "zve10_ad_probe.elf",
    "owl.elf",
    "zve10_airdrop.elf",
]


def main():
    ap = argparse.ArgumentParser(description="Stage AirDrop runtime assets to ZV-E10 SD card over USB")
    ap.add_argument("--dir", default=DEFAULT_SD_DIR, help="Directory containing the 4 AirDrop runtime assets")
    args = ap.parse_args()

    cam.ensure_mount()
    cam.sh("mkdir -p /tmp/zve10_ad_tosd && rm -f /tmp/zve10_ad_tosd/.ready /tmp/zve10_ad_tosd/.done", timeout=10.0)
    for name in FILES:
        lp = os.path.join(args.dir, name)
        with open(lp, "rb") as f:
            blob = f.read()
        r, _ = cam.write(f"/tmp/jiritsu/sd_{name}", blob)
        print(f"UPLOAD {name:22s} ({len(blob):6d} B) -> resp={r}")
        if r != 1:
            sys.exit(f"Upload failed: {name}")
    mv_cmds = "\n".join(f"mv /tmp/jiritsu/sd_{n} /tmp/zve10_ad_tosd/{n}" for n in FILES)
    rc, out = cam.sh(f"{mv_cmds}\necho 1 > /tmp/zve10_ad_tosd/.ready\necho TRIGGERED", timeout=10.0)
    print(f"Staged & triggered SD sync rc={rc} {out.strip()}")

    for i in range(15):
        time.sleep(1.5)
        _, o = cam.sh("cat /tmp/zve10_ad_tosd/.done 2>/dev/null || echo WAITING", timeout=10.0)
        o = o.strip()
        if "SYNC_OK" in o:
            print(f"[t={(i+1)*1.5:.1f}s] {o}")
            # Remove stale /tmp/zve10_ad binaries so camera ALWAYS loads fresh SD copies!
            cam.sh(
                "rm -f /tmp/zve10_ad/bcm4339_nexmon.bin /tmp/zve10_ad/zve10_ad_probe.elf "
                "/tmp/zve10_ad/owl.elf /tmp/zve10_ad/zve10_airdrop.elf",
                timeout=10.0,
            )
            return
        print(f"[t={(i+1)*1.5:.1f}s] {o}")
    sys.exit("Timed out waiting for SD sync (.done)")


if __name__ == "__main__":
    main()
