#!/usr/bin/env python3
"""把自定义 WAV 快门音效写入相机内部持久目录 /tmp/zvp_sounds。

相机 `/tmp` 是 nflasha10 持久分区，重启不丢；插件扫描顺序为
SD `SOUNDS` 目录 -> `/tmp/zvp_sounds`，同名文件以 SD 卡优先。
因此把音效同时写入内部目录后，即使格式化 SD 卡也不会丢失。

用法:
    uv run python tools/persist_zve10_sounds.py my-sound.wav
    uv run python tools/persist_zve10_sounds.py ./my-sounds/
    uv run python tools/persist_zve10_sounds.py ./my-sounds/ --dry-run

要求相机通过 USB 连接并处于「大容量存储 (Mass Storage)」模式。
默认直接通过 cam.py put 写入目标文件（固件 2.02 已验证）；如遇 2.03
禁用 0xFF01 FileControl，可加 `--staging` 走 probe 的 /tmp/jiritsu
中转 + 原子 mv + 字节数回读校验流程。
"""
from __future__ import annotations

import argparse
import os
import posixpath
import struct
import sys

TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

import probe_zve10_runtime as probe  # noqa: E402

REMOTE_DIR = "/tmp/zvp_sounds"
MAX_BYTES = 1024 * 1024
MAX_SECONDS = 5
MIN_RATE = 8000
MAX_RATE = 192000
VALID_BITS = (8, 16, 24, 32)
VALID_CHANNELS = (1, 2)


class WavValidationError(ValueError):
    """本地 WAV 不符合插件音效要求。"""


def read_wav_info(path: str) -> tuple[int, float]:
    """校验并返回 (文件字节数, 时长秒)。

    只接受未压缩 PCM、单/双声道、8/16/24/32-bit、8k–192kHz、
    ≤ 1 MiB 且 ≤ 5 秒的 WAV。
    """
    size = os.path.getsize(path)
    if size > MAX_BYTES:
        raise WavValidationError(f"文件 {size} B 超过 1 MiB 限制")

    with open(path, "rb") as fh:
        blob = fh.read()

    if len(blob) < 12 or blob[:4] != b"RIFF" or blob[8:12] != b"WAVE":
        raise WavValidationError("不是 RIFF/WAVE 文件")

    pos = 12
    fmt = None
    data_bytes = None
    data_offset = None
    while pos + 8 <= len(blob):
        chunk_id = blob[pos : pos + 4]
        chunk_size = struct.unpack("<I", blob[pos + 4 : pos + 8])[0]
        body = pos + 8
        if chunk_id == b"fmt " and chunk_size >= 16 and body + 16 <= len(blob):
            fmt = struct.unpack("<HHIIHH", blob[body : body + 16])
        elif chunk_id == b"data":
            data_bytes = chunk_size
            data_offset = body
            break
        pos = body + chunk_size + (chunk_size & 1)

    if fmt is None or data_bytes is None or data_offset is None:
        raise WavValidationError("缺少 fmt 或 data 块")

    audio_format, channels, rate, _byte_rate, _block_align, bits = fmt
    if audio_format != 1:
        raise WavValidationError(f"不是未压缩 PCM（audio_format={audio_format}）")
    if channels not in VALID_CHANNELS:
        raise WavValidationError(f"仅支持单声道/立体声（channels={channels}）")
    if bits not in VALID_BITS:
        raise WavValidationError(f"不支持 {bits}-bit 采样")
    if not (MIN_RATE <= rate <= MAX_RATE):
        raise WavValidationError(f"采样率 {rate} Hz 超出 {MIN_RATE}–{MAX_RATE} Hz")
    if data_bytes <= 0:
        raise WavValidationError("data 块为空")
    if data_offset + data_bytes > len(blob):
        raise WavValidationError("data 块长度超过文件实际大小")

    bytes_per_frame = channels * bits // 8
    duration = data_bytes / float(rate * bytes_per_frame)
    if duration > MAX_SECONDS:
        raise WavValidationError(f"时长 {duration:.2f}s 超过 {MAX_SECONDS}s")
    return size, duration


def collect_wavs(paths: list[str]) -> list[str]:
    """展开文件/目录参数，目录中只收集 .wav/.WAV。"""
    files: list[str] = []
    for path in paths:
        if os.path.isdir(path):
            for name in sorted(os.listdir(path)):
                if name.lower().endswith(".wav"):
                    files.append(os.path.join(path, name))
        else:
            files.append(path)
    return files


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description=(
            "把 WAV 快门音效写入相机内部持久目录 /tmp/zvp_sounds "
            "（格式化 SD 卡后仍保留）"
        )
    )
    parser.add_argument("paths", nargs="+", help="WAV 文件或包含 WAV 的目录")
    parser.add_argument(
        "--cam-py",
        default=None,
        help="显式指定 camtool cam.py 路径（默认自动查找子模块）",
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="只做本地格式/大小/时长校验，不连接相机",
    )
    parser.add_argument(
        "--staging",
        action="store_true",
        help="走 /tmp/jiritsu 中转 + 原子 mv 的兼容路径（2.03 建议开启）",
    )
    return parser


def ensure_remote_dir() -> None:
    """确保相机内部目标目录存在。"""
    res = probe.run_cam(["sh", f"mkdir -p {REMOTE_DIR}"], timeout=45.0)
    if res.returncode != 0:
        raise RuntimeError(
            f"创建 {REMOTE_DIR} 失败:\n{res.stdout}\n{res.stderr}".strip()
        )


def push_one(path: str, remote: str, staging: bool) -> None:
    """写入单个文件：默认直接 put，必要时走 Jiritsu 中转。"""
    if staging:
        probe.stage_push_file(path, remote, file_mode="0644")
        return
    res = probe.run_cam(["put", path, remote], timeout=180.0)
    if res.returncode != 0:
        raise RuntimeError(f"cam.py put 失败:\n{res.stdout}\n{res.stderr}".strip())


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)

    files = collect_wavs(args.paths)
    if not files:
        print("未找到任何 .wav 文件", file=sys.stderr)
        return 1

    checked: list[str] = []
    for path in files:
        if not os.path.isfile(path):
            print(f"[失败] 文件不存在: {path}", file=sys.stderr)
            return 1
        try:
            size, duration = read_wav_info(path)
        except WavValidationError as exc:
            print(f"[失败] {path}: {exc}", file=sys.stderr)
            return 1
        print(f"[校验] {os.path.basename(path)}  {size} B  {duration:.3f}s")
        checked.append(path)

    if args.dry_run:
        print(f"dry-run 完成：{len(checked)} 个文件校验通过，未连接相机。")
        return 0

    if args.cam_py:
        os.environ["ZVP_CAM_PY"] = os.path.abspath(args.cam_py)

    try:
        ensure_remote_dir()
    except Exception as exc:  # noqa: BLE001 - 汇总相机/USB 异常
        print(f"[失败] 无法准备 {REMOTE_DIR}: {type(exc).__name__}: {exc}", file=sys.stderr)
        return 1

    for path in checked:
        remote = posixpath.join(REMOTE_DIR, os.path.basename(path))
        print(f"[写入] {path} -> {remote}")
        try:
            push_one(path, remote, args.staging)
        except Exception as exc:  # noqa: BLE001 - 汇总相机/USB 异常
            print(f"[失败] {remote}: {type(exc).__name__}: {exc}", file=sys.stderr)
            return 1
        print("[完成] 已写入")

    try:
        res = probe.run_cam(["sh", f"ls -l {REMOTE_DIR}"], timeout=60.0)
        if res.returncode == 0 and res.stdout.strip():
            print(res.stdout.strip())
        else:
            print("[提示] 写入已完成，但目录列表读取失败；可用 cam.py sh 再确认。", file=sys.stderr)
    except Exception:  # noqa: BLE001 - 列表失败不影响写入结果
        print("[提示] 写入已完成，但目录列表读取失败；可用 cam.py sh 再确认。", file=sys.stderr)

    print(f"全部完成：{len(checked)} 个音效已持久化到 {REMOTE_DIR}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
