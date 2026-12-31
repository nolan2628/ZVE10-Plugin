#!/usr/bin/env python3
"""
Build Sony ZV-E10 BCM4339A0 (6.37.39.113) Nexmon Monitor + Injection firmware.
Produces: bcm4339_nexmon.bin (100% RAM-only loadable via bcmdhd.ko firmware_path=...).
"""
import argparse
import hashlib
import os
import shutil
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.abspath(os.path.join(ROOT, "..", "..", ".."))
DEFAULT_STOCK_FW = os.path.join(REPO_ROOT, "research", "fw202", "bcm4339.bin")

OUT_FW = os.path.join(ROOT, "bcm4339_nexmon.bin")
SRC_C = os.path.join(ROOT, "nexmon_4339_sony.c")
LDS = os.path.join(ROOT, "patch.ld")
OBJ_O = os.path.join(ROOT, "nexmon_4339_sony.o")
ELF_OUT = os.path.join(ROOT, "patch.elf")
BIN_OUT = os.path.join(ROOT, "patch.bin")

RAM_BASE = 0x180000
PATCH_BASE = 0x209C00
NEW_HEAP_START = 0x20B000

# Verified Sony 6.37.39.113 addresses
ADDR_WL_MONITOR_CALL = 0x18CCA4       # was: bl 0x270f0 (f69a fa24)
ADDR_SDIO_XMIT_BR    = 0x182A9A       # was: b.w 0x183788 (f000 be75)
ADDR_SDIO_XMIT_TBL   = 0x180BCC       # was: 0x00183789
ADDR_HEAP_START_LIT  = 0x1EB34C       # was: 0x00209a84
ADDR_CRC_BNE_HANG    = 0x1EC5FE       # was: d12e (bne.n 0x1ec65e)


def find_binutils_tool(name: str) -> str:
    env_dir = os.environ.get("ARM_NONE_EABI_BIN")
    if env_dir:
        cand = os.path.join(env_dir, name + (".exe" if os.name == "nt" else ""))
        if os.path.exists(cand):
            return cand
    found = shutil.which(name)
    if found:
        return found
    sys.exit(f"Missing `{name}` in PATH (or set ARM_NONE_EABI_BIN)")


def encode_thumb2_branch(src_addr: int, dst_addr: int, link: bool) -> bytes:
    """Encode 32-bit Thumb-2 BL (link=True) or B.W (link=False)."""
    delta = dst_addr - (src_addr + 4)
    if delta & 1:
        raise ValueError(f"Unaligned branch target: {hex(dst_addr)}")
    if not (-16777216 <= delta <= 16777214):
        raise ValueError(f"Branch out of range: {hex(src_addr)} -> {hex(dst_addr)}")
    S = 1 if delta < 0 else 0
    imm = delta & 0x1FFFFFF
    I1 = (imm >> 23) & 1
    I2 = (imm >> 22) & 1
    J1 = (1 ^ I1) ^ S
    J2 = (1 ^ I2) ^ S
    imm10 = (imm >> 12) & 0x3FF
    imm11 = (imm >> 1) & 0x7FF
    hw1 = 0xF000 | (S << 10) | imm10
    hw2 = (0xD000 if link else 0x9000) | (J1 << 13) | (J2 << 11) | imm11
    return struct.pack("<HH", hw1, hw2)


def run(cmd):
    print("+", " ".join(cmd))
    subprocess.check_call(cmd)


def main():
    ap = argparse.ArgumentParser(description="Patch Sony ZV-E10 BCM4339A0 firmware for Nexmon Monitor + TX")
    ap.add_argument("--stock-fw", default=os.environ.get("ZVE10_STOCK_BCM4339", DEFAULT_STOCK_FW),
                    help="Path to stock camera /usr/bin/bcm4339.bin (6.37.39.113)")
    args = ap.parse_args()
    if not os.path.exists(args.stock_fw):
        sys.exit(f"Stock firmware not found at {args.stock_fw}; pull /usr/bin/bcm4339.bin from ZV-E10 or pass --stock-fw")

    gcc = find_binutils_tool("arm-none-eabi-gcc")
    objcopy = find_binutils_tool("arm-none-eabi-objcopy")
    objdump = find_binutils_tool("arm-none-eabi-objdump")
    nm = find_binutils_tool("arm-none-eabi-nm")

    run([
        gcc, "-mthumb", "-march=armv7-r", "-Os", "-ffreestanding", "-nostdlib",
        "-fno-builtin", "-fno-common", "-Wall", "-Wextra",
        "-c", SRC_C, "-o", OBJ_O,
    ])
    run([
        gcc, "-mthumb", "-march=armv7-r", "-nostdlib",
        "-Wl,--gc-sections", "-Wl,-u,wl_monitor_hook", "-Wl,-u,handle_sdio_xmit_request_hook",
        "-T", LDS, OBJ_O, "-o", ELF_OUT,
    ])
    run([objcopy, "-O", "binary", ELF_OUT, BIN_OUT])

    with open(BIN_OUT, "rb") as f:
        patch_bytes = f.read()
    print(f"Compiled patch.bin: {len(patch_bytes)} bytes (ends at {hex(PATCH_BASE + len(patch_bytes))})")
    if PATCH_BASE + len(patch_bytes) > NEW_HEAP_START:
        sys.exit("ERROR: Patch exceeds NEW_HEAP_START!")

    syms = {}
    nm_out = subprocess.check_output([nm, ELF_OUT], text=True)
    for line in nm_out.splitlines():
        parts = line.split()
        if len(parts) == 3:
            syms[parts[2]] = int(parts[0], 16)
    print("Resolved patch symbols:", {k: hex(v) for k, v in syms.items()})

    wl_mon_addr = syms["wl_monitor_hook"] & ~1
    sdio_tx_addr = syms["handle_sdio_xmit_request_hook"] & ~1

    with open(args.stock_fw, "rb") as f:
        fw = bytearray(f.read())
    orig_sha = hashlib.sha256(fw).hexdigest()
    print(f"Stock FW: {len(fw)} bytes, SHA256={orig_sha}")

    def check_and_patch(addr: int, expected: bytes, replacement: bytes, label: str):
        off = addr - RAM_BASE
        cur = bytes(fw[off : off + len(expected)])
        if cur != expected:
            raise RuntimeError(
                f"Mismatch at {hex(addr)} ({label}): got {cur.hex()}, expected {expected.hex()}"
            )
        fw[off : off + len(replacement)] = replacement
        print(f"Patched {label:28s} @ {hex(addr)}: {expected.hex()} -> {replacement.hex()}")

    check_and_patch(
        ADDR_WL_MONITOR_CALL,
        bytes.fromhex("9af624fa"),
        encode_thumb2_branch(ADDR_WL_MONITOR_CALL, wl_mon_addr, link=True),
        "wlc_monitor -> wl_monitor_hook",
    )
    check_and_patch(
        ADDR_SDIO_XMIT_BR,
        bytes.fromhex("00f075be"),
        encode_thumb2_branch(ADDR_SDIO_XMIT_BR, sdio_tx_addr, link=False),
        "sdio_hdr_parse -> xmit_hook",
    )
    check_and_patch(
        ADDR_SDIO_XMIT_TBL,
        struct.pack("<I", 0x00183789),
        struct.pack("<I", sdio_tx_addr | 1),
        "rom_esc_tbl -> xmit_hook|1",
    )
    check_and_patch(
        ADDR_HEAP_START_LIT,
        struct.pack("<I", 0x00209A84),
        struct.pack("<I", NEW_HEAP_START),
        "hndrte_arena_init start",
    )
    check_and_patch(
        ADDR_CRC_BNE_HANG,
        bytes.fromhex("2ed1"),
        bytes.fromhex("00bf"),
        "boot CRC hang bypass",
    )

    pad_len = (PATCH_BASE - RAM_BASE) - len(fw)
    assert pad_len >= 0
    fw.extend(b"\x00" * pad_len)
    fw.extend(patch_bytes)
    while len(fw) % 4:
        fw.append(0)

    with open(OUT_FW, "wb") as f:
        f.write(fw)

    out_sha = hashlib.sha256(fw).hexdigest()
    print(f"\nWrote {OUT_FW}: {len(fw)} bytes (ends {hex(RAM_BASE + len(fw))}), SHA256={out_sha}")

    for label, s, e in [
        ("Hook 1: wlc_monitor", 0x18CC9C, 0x18CCB0),
        ("Hook 2: sdio_header_parsing", 0x182A8E, 0x182AA4),
        ("Hook 3: boot CRC check", 0x1EC5F2, 0x1EC604),
        ("Patch body", PATCH_BASE, PATCH_BASE + len(patch_bytes)),
    ]:
        print(f"\n=== VERIFY {label} ===")
        out = subprocess.check_output([
            objdump, "-D", "-b", "binary", "-m", "arm", "-M", "force-thumb",
            f"--adjust-vma={hex(RAM_BASE)}", f"--start-address={hex(s)}", f"--stop-address={hex(e)}", OUT_FW,
        ], text=True)
        for ln in out.splitlines():
            if ln.strip() and not ln.startswith(OUT_FW) and "file format" not in ln and "Disassembly" not in ln:
                print(ln)


if __name__ == "__main__":
    main()
