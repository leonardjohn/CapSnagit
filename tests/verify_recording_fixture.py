#!/usr/bin/env python3
"""Validate and fully decode synthetic MP4 fixtures produced by Qt Multimedia."""
import argparse
import json
from pathlib import Path
import subprocess
import sys


def run(command):
    try:
        return subprocess.run(command, check=True, capture_output=True, text=True, timeout=20)
    except (OSError, subprocess.SubprocessError) as exc:
        raise SystemExit(f"FAIL: media verification command failed: {exc}") from exc


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--ffprobe", required=True)
    parser.add_argument("--ffmpeg", required=True)
    parser.add_argument("--input", required=True, type=Path)
    parser.add_argument("--expect-audio", action="store_true")
    args = parser.parse_args()

    media = args.input
    if not media.is_absolute() or not media.is_file() or media.is_symlink():
        raise SystemExit("FAIL: expected an absolute, regular synthetic MP4 fixture")
    if media.stat().st_size < 128 or media.stat().st_size > 64 * 1024 * 1024:
        raise SystemExit("FAIL: synthetic MP4 fixture has an invalid size")

    probe = run([
        args.ffprobe, "-v", "error", "-show_entries",
        "format=duration:stream=codec_type,codec_name,width,height,sample_rate,channels",
        "-of", "json", str(media),
    ])
    try:
        metadata = json.loads(probe.stdout)
        streams = metadata["streams"]
        duration = float(metadata["format"]["duration"])
    except (KeyError, TypeError, ValueError, json.JSONDecodeError) as exc:
        raise SystemExit(f"FAIL: ffprobe returned incomplete metadata: {exc}") from exc

    video = [stream for stream in streams if stream.get("codec_type") == "video"]
    audio = [stream for stream in streams if stream.get("codec_type") == "audio"]
    if len(video) != 1 or len(audio) != (1 if args.expect_audio else 0):
        raise SystemExit("FAIL: unexpected MP4 video/audio track count")
    v = video[0]
    if v.get("codec_name") != "h264" or (v.get("width"), v.get("height")) != (160, 90):
        raise SystemExit("FAIL: MP4 video codec or dimensions differ from the fixture contract")
    if not 0.6 <= duration <= 1.5:
        raise SystemExit(f"FAIL: unexpected MP4 duration: {duration}")
    if args.expect_audio:
        a = audio[0]
        if a.get("codec_name") != "aac" or int(a.get("sample_rate", 0)) != 48000 or int(a.get("channels", 0)) != 1:
            raise SystemExit("FAIL: MP4 audio codec, sample rate or channel count differs from the fixture contract")

    # Metadata parsing alone can accept a damaged media payload. Decode every track.
    run([args.ffmpeg, "-v", "error", "-i", str(media), "-f", "null", "-"])
    print(
        "PASS: ffprobe metadata and FFmpeg full decode; "
        f"video=h264 160x90, audio={'aac 48kHz mono' if args.expect_audio else 'absent'}, "
        f"duration={duration:.3f}s"
    )


if __name__ == "__main__":
    main()
