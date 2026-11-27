#!/usr/bin/env python3
"""Convert local original OGG effects into PCM WAV; no assets are redistributed."""
import argparse
import pathlib
import shutil
import subprocess
import wave

NAMES = ("sy_push", "sy_sel", "gm_bomb_em1", "gm_bomb_em2", "gm_bomb_pl", "gm_boost", "gm_capture", "gm_fire_em", "gm_generate", "gm_strike")
p = argparse.ArgumentParser(description=__doc__)
p.add_argument("original", type=pathlib.Path, help="directory containing data/ and rec/")
p.add_argument("--output", type=pathlib.Path, help="WAV directory, default ORIGINAL/wav")
p.add_argument("--ffmpeg", default="ffmpeg")
a = p.parse_args()
if not shutil.which(a.ffmpeg):
    p.error("FFmpeg is required for local OGG conversion; install it or pass --ffmpeg PATH")
out = a.output or a.original / "wav"
out.mkdir(parents=True, exist_ok=True)
for name in NAMES:
    src = a.original / "data" / (name + ".ogg")
    if not src.is_file():
        p.error(f"missing original asset: {src}")
    dst = out / (name + ".wav")
    subprocess.run([a.ffmpeg,"-hide_banner","-loglevel","error","-y","-i",str(src),"-ac","1","-ar","44100","-c:a","pcm_s16le",str(dst)],check=True)
    with wave.open(str(dst), "rb") as f:
        if (f.getnchannels(),f.getsampwidth(),f.getframerate()) != (1,2,44100) or f.getnframes()==0:
            raise RuntimeError(f"unexpected WAV format: {dst}")
    print(dst)
