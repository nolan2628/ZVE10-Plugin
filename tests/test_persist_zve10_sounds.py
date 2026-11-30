#!/usr/bin/env python3
"""tools/persist_zve10_sounds.py 的离线单元测试（无需连接相机）。"""
from __future__ import annotations

import contextlib
import io
import os
import struct
import sys
import tempfile
import unittest
import wave

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
TOOLS_DIR = os.path.join(REPO_ROOT, "tools")
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

import persist_zve10_sounds as persist


def write_wav(
    path: str,
    seconds: float = 0.1,
    rate: int = 48000,
    channels: int = 1,
    bits: int = 16,
) -> None:
    with wave.open(path, "wb") as wav:
        wav.setnchannels(channels)
        wav.setsampwidth(bits // 8)
        wav.setframerate(rate)
        frames = int(rate * seconds)
        wav.writeframes(b"\x00" * (frames * channels * (bits // 8)))


class PersistSoundsTests(unittest.TestCase):
    def test_valid_mono_wav(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "ok.wav")
            write_wav(path, seconds=0.5)
            size, duration = persist.read_wav_info(path)
            self.assertGreater(size, 0)
            self.assertAlmostEqual(duration, 0.5, places=3)

    def test_valid_stereo_wav(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "stereo.wav")
            write_wav(path, seconds=0.25, channels=2)
            _, duration = persist.read_wav_info(path)
            self.assertAlmostEqual(duration, 0.25, places=3)

    def test_rejects_non_wav(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "bad.wav")
            with open(path, "wb") as fh:
                fh.write(b"this is not a RIFF file")
            with self.assertRaises(persist.WavValidationError):
                persist.read_wav_info(path)

    def test_rejects_non_pcm(self) -> None:
        fmt = struct.pack("<HHIIHH", 3, 1, 48000, 96000, 2, 16)  # IEEE float
        data = b"\x00\x00" * 100
        blob = (
            b"RIFF"
            + struct.pack("<I", 4 + 8 + len(fmt) + 8 + len(data))
            + b"WAVE"
            + b"fmt "
            + struct.pack("<I", len(fmt))
            + fmt
            + b"data"
            + struct.pack("<I", len(data))
            + data
        )
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "float.wav")
            with open(path, "wb") as fh:
                fh.write(blob)
            with self.assertRaises(persist.WavValidationError):
                persist.read_wav_info(path)

    def test_rejects_longer_than_5_seconds(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "long.wav")
            write_wav(path, seconds=6.0)
            with self.assertRaises(persist.WavValidationError):
                persist.read_wav_info(path)

    def test_rejects_larger_than_1_mib(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "big.wav")
            # 192 kHz / stereo / 16-bit / 1.5 s = 1,152,000 B > 1 MiB
            write_wav(path, seconds=1.5, rate=192000, channels=2)
            with self.assertRaises(persist.WavValidationError):
                persist.read_wav_info(path)

    def test_collect_wavs_expands_directory_case_insensitively(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            write_wav(os.path.join(tmp, "a.wav"))
            write_wav(os.path.join(tmp, "B.WAV"))
            with open(os.path.join(tmp, "note.txt"), "w", encoding="utf-8") as fh:
                fh.write("ignore me")
            found = persist.collect_wavs([tmp])
            self.assertEqual(sorted(os.path.basename(p) for p in found), ["B.WAV", "a.wav"])

    def test_dry_run_validates_without_camera(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "ok.wav")
            write_wav(path, seconds=0.2)
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                rc = persist.main([path, "--dry-run"])
            self.assertEqual(rc, 0)
            self.assertIn("dry-run", out.getvalue())

    def test_invalid_file_fails_before_camera_connect(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "bad.wav")
            with open(path, "wb") as fh:
                fh.write(b"bad")
            err = io.StringIO()
            with contextlib.redirect_stderr(err):
                rc = persist.main([path])
            self.assertEqual(rc, 1)
            self.assertIn("不是 RIFF/WAVE", err.getvalue())


if __name__ == "__main__":
    unittest.main()
