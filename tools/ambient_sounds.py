#!/usr/bin/env python3
"""Fetch Blanket's ambient sounds and convert them for the Sounds screen.

    python3 tools/ambient_sounds.py [--out DIR] [--cache DIR] [--port /dev/ttyACM1]

The board plays plain WAV files from the microSD card's sounds/ folder (src/ambient_core.c):
16-bit mono PCM at 24 kHz, the speaker's own rate, so it never has to decode anything. This
script downloads the 14 Ogg Vorbis loops from Blanket (github.com/rafaelmardojai/blanket,
data/resources/sounds; licences in its SOUNDS_LICENSING.md, credited on the Sounds screen
and in docs/features-settings.md), and with ffmpeg turns each into sounds/<name>.wav:

- mono, 24 kHz;
- brought to the same loudness (an RMS of -23 dBFS, the peaks kept under -1 dBFS), so a mix
  starts out even and the sliders do the rest;
- its last 0.2 s crossfaded into its start, so the loop wraps without a click.

It also fetches Blanket's icon for each sound (data/resources/icons/scalable/emblems, GNOME
symbolic SVGs) and, with ImageMagick, makes sounds/<name>.a8 of it: ICON x ICON bytes, each
pixel's alpha (LVGL's A8 format; the screen draws it in its own colour). Without ImageMagick the
icons are skipped and the screen shows its built-in ones. The icons, like the sounds, are
Blanket's (GPL-3.0, as the rest of Blanket), so they stay out of this repository and the firmware:
only the card has them.

The files land in --out (default build/sounds: copy that folder to the card's root, over the
USB drive or a card reader). With --port they are also sent to the board over devctl (about
40 MB: several minutes). Downloads are kept in --cache, so a second run needs no network.
"""
import argparse
import array
import math
import os
import struct
import subprocess
import sys
import urllib.request

BASE = "https://raw.githubusercontent.com/rafaelmardojai/blanket/master/data/resources/sounds/"
ICON_BASE = ("https://raw.githubusercontent.com/rafaelmardojai/blanket/master/data/resources/icons/"
             "scalable/emblems/blanket-%s-symbolic.svg")
ICON = 40               # an icon's side, px (ui_ambient.c AMBIENT_ICON)
# the board's names (ambient_core.c's AMBIENT[] keys) and Blanket's files, in the screen's order
SOUNDS = [
    ("rain", "rain.ogg"), ("storm", "storm.ogg"), ("wind", "wind.ogg"), ("waves", "waves.ogg"),
    ("stream", "stream.ogg"), ("birds", "birds.ogg"), ("night", "summer-night.ogg"),
    ("train", "train.ogg"), ("boat", "boat.ogg"), ("city", "city.ogg"),
    ("cafe", "coffee-shop.ogg"), ("fire", "fireplace.ogg"), ("pink", "pink-noise.ogg"),
    ("white", "white-noise.ogg"),
]
RATE = 24000            # the speaker's rate (sfx.c SFX_RATE)
TARGET_RMS_DB = -23.0   # loudness every sound is brought to
PEAK_DB = -1.0          # and no peak above this
XFADE_S = 0.2           # the loop's crossfade


def fetch(url, path):
    """Downloads url to path, unless it's there already."""
    if os.path.exists(path):
        return
    print("downloading", url)
    tmp = path + ".part"
    with urllib.request.urlopen(url) as r, open(tmp, "wb") as f:
        f.write(r.read())
    os.replace(tmp, path)


def decode(path):
    """The file as 16-bit mono samples at RATE (ffmpeg)."""
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-ac", "1", "-ar", str(RATE),
                          "-f", "s16le", "-acodec", "pcm_s16le", "-"],
                         check=True, stdout=subprocess.PIPE).stdout
    a = array.array("h")
    a.frombytes(raw)
    if sys.byteorder != "little":
        a.byteswap()
    return a


def level(a):
    """The samples brought to TARGET_RMS_DB, peaks under PEAK_DB."""
    rms = math.sqrt(sum(x * x for x in a) / max(1, len(a))) / 32768.0
    peak = max(1, max(abs(x) for x in a)) / 32768.0
    gain = 10 ** (TARGET_RMS_DB / 20) / max(rms, 1e-6)
    gain = min(gain, 10 ** (PEAK_DB / 20) / peak)
    return array.array("h", (max(-32768, min(32767, round(x * gain))) for x in a)), 20 * math.log10(gain)


def loop(a):
    """The last XFADE_S crossfaded into the start: the result loops without a click.

    The output is a[X:N-X] preceded by the crossfade of a[N-X:N] (fading out) with a[0:X] (fading in):
    playing it on and on, its end (a[N-X-1]) runs on into a[N-X], and the crossfade's end into a[X]."""
    x = int(XFADE_S * RATE)
    n = len(a)
    if n < 4 * x:
        return a
    head = array.array("h")
    for i in range(x):
        t = (i + 0.5) / x
        wi, wo = math.sin(t * math.pi / 2), math.cos(t * math.pi / 2)   # equal power
        head.append(max(-32768, min(32767, round(a[n - x + i] * wo + a[i] * wi))))
    return head + a[x:n - x]


def make_icon(svg, out):
    """svg as ICON x ICON alpha bytes in out, the most opaque pixel at 255 (ImageMagick); False without it."""
    try:
        raw = subprocess.run(["magick", "-background", "none", "-density", "384", svg, "-resize",
                              "%dx%d" % (ICON, ICON), "-gravity", "center", "-extent", "%dx%d" % (ICON, ICON),
                              "-alpha", "extract", "-depth", "8", "gray:-"],
                             check=True, stdout=subprocess.PIPE).stdout
    except (OSError, subprocess.CalledProcessError) as e:
        print("no icon (ImageMagick's magick: %s)" % e)
        return False
    if len(raw) != ICON * ICON:
        print("no icon: %d bytes from %s" % (len(raw), svg))
        return False
    top = max(raw) or 1
    with open(out, "wb") as f:
        f.write(bytes(min(255, b * 255 // top) for b in raw))
    return True


def write_wav(path, a):
    """a as a 16-bit mono WAV file at RATE."""
    if sys.byteorder != "little":
        a = array.array("h", a)
        a.byteswap()
    data = a.tobytes()
    with open(path, "wb") as f:
        f.write(b"RIFF" + struct.pack("<I", 36 + len(data)) + b"WAVE")
        f.write(b"fmt " + struct.pack("<IHHIIHH", 16, 1, 1, RATE, RATE * 2, 2, 16))
        f.write(b"data" + struct.pack("<I", len(data)) + data)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default="build/sounds", help="where the WAV files go (default build/sounds)")
    ap.add_argument("--cache", default=os.path.expanduser("~/.cache/sudoku-sounds"),
                    help="where the downloads are kept")
    ap.add_argument("--port", help="also send them to the board's sounds/ folder over devctl")
    ap.add_argument("--icons-only", action="store_true", help="with --port: send only the icons")
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)
    os.makedirs(args.cache, exist_ok=True)
    total = 0
    icons = []
    for name, src in SOUNDS:
        ogg = os.path.join(args.cache, src)
        fetch(BASE + src, ogg)
        a, gain = level(decode(ogg))
        a = loop(a)
        out = os.path.join(args.out, name + ".wav")
        write_wav(out, a)
        total += os.path.getsize(out)
        print("%-7s %6.1f s  %+5.1f dB -> %s" % (name, len(a) / RATE, gain, out))
        stem = src[:-4]
        svg = os.path.join(args.cache, stem + ".svg")
        fetch(ICON_BASE % stem, svg)
        if make_icon(svg, os.path.join(args.out, name + ".a8")):
            icons.append(name)
    print("%d files, %.1f MB: copy %s to the card's root (it holds sounds/)" % (len(SOUNDS), total / 1e6, args.out))
    if args.port:
        here = os.path.dirname(os.path.abspath(__file__))
        dev = [sys.executable, os.path.join(here, "devctl.py"), "--port", args.port]
        subprocess.run(dev + ["mkdir sounds"])                 # (an error if it's there: fine)
        for name in icons:                                     # (small: first)
            subprocess.run(dev + ["put %s sounds/%s.a8" % (os.path.join(args.out, name + ".a8"), name)], check=True)
        if not args.icons_only:
            for name, _ in SOUNDS:
                subprocess.run(dev + ["put %s sounds/%s.wav" % (os.path.join(args.out, name + ".wav"), name)],
                               check=True)


if __name__ == "__main__":
    main()
