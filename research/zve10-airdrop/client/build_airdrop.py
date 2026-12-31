#!/usr/bin/env python3
"""Compile static ARMv7 Linux zve10_airdrop.elf (BearSSL + OpenJPEG JP2 + TJpgDec + ad_proto.c)."""
from concurrent.futures import ThreadPoolExecutor
import glob
import os
import shutil
import subprocess
import sys
import tarfile
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
ZR_SRC = os.path.join(REPO_ROOT, "research", "zr-airdrop-src")
TP_DIR = os.path.join(REPO_ROOT, "research", "zve10-airdrop", "third_party")
BR_ROOT = os.path.join(TP_DIR, "bearssl")
OPJ_ROOT = os.path.join(TP_DIR, "openjpeg")
OPJ_SRC_DIR = os.path.join(OPJ_ROOT, "src", "lib", "openjp2")
TJPGD_DIR = os.path.join(REPO_ROOT, "third_party", "lvgl", "src", "libs", "tjpgd")
OUT_BIN = os.path.join(HERE, "zve10_airdrop.elf")

BEARSSL_URL = "https://www.bearssl.org/bearssl-0.6.tar.gz"
OPENJPEG_URL = "https://github.com/uclouvain/openjpeg/archive/refs/tags/v2.5.2.tar.gz"


def zig_tool():
    py = sys.executable
    try:
        subprocess.check_call([py, "-m", "ziglang", "version"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return [py, "-m", "ziglang", "cc"], [py, "-m", "ziglang", "ar"]
    except Exception:
        zig = shutil.which("zig")
        if zig:
            return [zig, "cc"], [zig, "ar"]
        sys.exit("Missing zig compiler: install `pip install ziglang` or `zig` in PATH")


def ensure_tarball(url: str, dest_dir: str, marker_rel: str):
    marker = os.path.join(dest_dir, marker_rel)
    if os.path.exists(marker):
        return
    os.makedirs(dest_dir, exist_ok=True)
    tgz = os.path.join(TP_DIR, os.path.basename(dest_dir) + ".tar.gz")
    print(f"Downloading {url}...")
    urllib.request.urlretrieve(url, tgz)
    with tarfile.open(tgz, "r:gz") as tf:
        for member in tf.getmembers():
            parts = member.name.split("/", 1)
            if len(parts) < 2 or not parts[1]:
                continue
            member.name = parts[1]
            tf.extract(member, dest_dir)
    os.remove(tgz)


def main():
    zig_cc, zig_ar = zig_tool()
    ensure_tarball(BEARSSL_URL, BR_ROOT, os.path.join("inc", "bearssl.h"))
    ensure_tarball(OPENJPEG_URL, OPJ_ROOT, os.path.join("src", "lib", "openjp2", "openjpeg.c"))

    if not os.path.exists(os.path.join(TJPGD_DIR, "tjpgd.c")):
        sys.exit(f"Missing LVGL submodule TJpgDec at {TJPGD_DIR}; run git submodule update --init third_party/lvgl")

    stub_inc = os.path.join(HERE, "stub_inc")
    os.makedirs(stub_inc, exist_ok=True)

    # 1. Stub zlib.h since we always use stored=1 dvzip (zero zlib dependency!)
    with open(os.path.join(stub_inc, "zlib.h"), "w", encoding="utf-8") as f:
        f.write(
            "#ifndef ZLIB_STUB_H\n#define ZLIB_STUB_H\n"
            "typedef unsigned long uLong; typedef unsigned long uLongf;\n"
            "#define Z_OK 0\n#define Z_DEFAULT_COMPRESSION -1\n"
            "static inline uLong compressBound(uLong n) { return n + 64; }\n"
            "static inline int compress2(unsigned char *d, uLongf *dl, const unsigned char *s, uLong sl, int lv)"
            " { (void)d;(void)dl;(void)s;(void)sl;(void)lv; return -1; }\n"
            "#endif\n"
        )

    # 2. OpenJPEG config headers (ARMv7 Cortex-A5 musl little-endian, static, single-thread)
    with open(os.path.join(stub_inc, "opj_config.h"), "w", encoding="utf-8") as f:
        f.write(
            "#ifndef OPJ_CONFIG_H_INCLUDED\n#define OPJ_CONFIG_H_INCLUDED\n"
            "#define OPJ_VERSION_MAJOR 2\n#define OPJ_VERSION_MINOR 5\n#define OPJ_VERSION_BUILD 2\n"
            "#endif\n"
        )
    with open(os.path.join(stub_inc, "opj_config_private.h"), "w", encoding="utf-8") as f:
        f.write(
            "#ifndef OPJ_CONFIG_PRIVATE_H_INCLUDED\n#define OPJ_CONFIG_PRIVATE_H_INCLUDED\n"
            "#define OPJ_PACKAGE_VERSION \"2.5.2\"\n"
            "#define OPJ_HAVE_FSEEKO 1\n"
            "#define OPJ_HAVE_POSIX_MEMALIGN 1\n"
            "#endif\n"
        )

    # 3. Standalone TJpgDec headers (enable JD_USE_SCALE=1 so larger previews downscale in IDCT!)
    with open(os.path.join(stub_inc, "tjpgdcnf.h"), "w", encoding="utf-8") as f:
        f.write(
            "#define JD_SZBUF 512\n"
            "#define JD_FORMAT 0\n"
            "#define JD_USE_SCALE 1\n"
            "#define JD_TBLCLIP 1\n"
            "#define JD_FASTDECODE 1\n"
        )
    with open(os.path.join(TJPGD_DIR, "tjpgd.h"), "r", encoding="utf-8") as f:
        tjpgd_h_clean = f.read().replace('#include "../../lv_conf_internal.h"', "#define LV_USE_TJPGD 1")
    with open(os.path.join(stub_inc, "tjpgd.h"), "w", encoding="utf-8") as f:
        f.write(tjpgd_h_clean)
    with open(os.path.join(TJPGD_DIR, "tjpgd.c"), "rb") as sf, open(os.path.join(stub_inc, "tjpgd.c"), "wb") as df:
        df.write(sf.read())

    # 4. Build static libbearssl_o2.a
    br_srcs = sorted(glob.glob(os.path.join(BR_ROOT, "src", "**", "*.c"), recursive=True))
    br_obj_dir = os.path.join(HERE, "br_objs_o2")
    os.makedirs(br_obj_dir, exist_ok=True)
    br_lib = os.path.join(HERE, "libbearssl_o2.a")

    if not os.path.exists(br_lib):
        print(f"Building BearSSL -O2 ({len(br_srcs)} files) in parallel...")
        objs = [os.path.join(br_obj_dir, f"b_{idx:03d}.o") for idx in range(len(br_srcs))]

        def _cc_br(pair):
            src, obj = pair
            if not os.path.exists(obj):
                subprocess.check_call([
                    *zig_cc,
                    "-target", "arm-linux-musleabi", "-mcpu=cortex_a5", "-O2",
                    "-ffunction-sections", "-fdata-sections",
                    "-I" + os.path.join(BR_ROOT, "inc"),
                    "-I" + os.path.join(BR_ROOT, "src"),
                    "-c", src, "-o", obj,
                ])

        with ThreadPoolExecutor(max_workers=8) as ex:
            list(ex.map(_cc_br, zip(br_srcs, objs)))
        subprocess.check_call([*zig_ar, "rcs", br_lib, *objs])
        print("Built", br_lib, os.path.getsize(br_lib), "bytes")

    # 5. Build static libopenjp2_o2.a
    opj_names = [
        "thread.c", "bio.c", "cio.c", "dwt.c", "event.c", "function_list.c",
        "ht_dec.c", "image.c", "invert.c", "j2k.c", "jp2.c", "mct.c", "mqc.c",
        "openjpeg.c", "opj_clock.c", "opj_malloc.c", "pi.c", "sparse_array.c",
        "t1.c", "t2.c", "tcd.c", "tgt.c",
    ]
    opj_obj_dir = os.path.join(HERE, "opj_objs_o2")
    os.makedirs(opj_obj_dir, exist_ok=True)
    opj_lib = os.path.join(HERE, "libopenjp2_o2.a")

    if not os.path.exists(opj_lib):
        print(f"Building OpenJPEG -O2 ({len(opj_names)} files) in parallel...")
        opj_srcs = [os.path.join(OPJ_SRC_DIR, n) for n in opj_names]
        opj_objs = [os.path.join(opj_obj_dir, f"opj_{idx:02d}.o") for idx in range(len(opj_names))]

        def _cc_opj(pair):
            src, obj = pair
            if not os.path.exists(obj):
                subprocess.check_call([
                    *zig_cc,
                    "-target", "arm-linux-musleabi", "-mcpu=cortex_a5", "-O2",
                    "-ffunction-sections", "-fdata-sections",
                    "-DOPJ_STATIC", "-DMUTEX_stub", "-Wno-unused-parameter",
                    f"-I{stub_inc}",
                    f"-I{OPJ_SRC_DIR}",
                    "-c", src, "-o", obj,
                ])

        with ThreadPoolExecutor(max_workers=8) as ex:
            list(ex.map(_cc_opj, zip(opj_srcs, opj_objs)))
        subprocess.check_call([*zig_ar, "rcs", opj_lib, *opj_objs])
        print("Built", opj_lib, os.path.getsize(opj_lib), "bytes")

    cmd = [
        *zig_cc,
        "-target", "arm-linux-musleabi", "-static", "-mcpu=cortex_a5",
        "-O3", "-funroll-loops", "-ffunction-sections", "-fdata-sections",
        "-Wl,--gc-sections", "-s",
        "-D_GNU_SOURCE", "-DOPJ_STATIC", "-DLV_USE_TJPGD=1",
        "-Wall", "-Wextra", "-Wno-unused-parameter",
        f"-I{stub_inc}",
        f"-I{os.path.join(BR_ROOT, 'inc')}",
        f"-I{OPJ_SRC_DIR}",
        f"-I{ZR_SRC}",
        f"-I{HERE}",
        os.path.join(HERE, "zve10_airdrop.c"),
        os.path.join(ZR_SRC, "ad_proto.c"),
        os.path.join(stub_inc, "tjpgd.c"),
        br_lib,
        opj_lib,
        "-lm",
        "-o", OUT_BIN,
    ]
    print("Linking zve10_airdrop.elf...")
    subprocess.check_call(cmd)
    print(f"SUCCESS: {OUT_BIN} ({os.path.getsize(OUT_BIN)} bytes)")


if __name__ == "__main__":
    main()
