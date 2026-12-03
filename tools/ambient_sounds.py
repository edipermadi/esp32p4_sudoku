#!/usr/bin/env python3
"""Fetch Blanket's ambient sounds and pack them for the Sounds screen.

    python3 tools/ambient_sounds.py [--out extras/sounds.bin] [--cache DIR] [--icons DIR] [--port /dev/ttyACM1]

The board plays the sounds from its flash: one image, extras/sounds.bin, written to the "sounds"
partition (partitions.csv) by `make sounds`, the release files and the web flasher, so a board
plays them as soon as it's flashed, with no card needed. This script downloads the 14 Ogg Vorbis
loops from Blanket (github.com/rafaelmardojai/blanket, data/resources/sounds; licences in its
SOUNDS_LICENSING.md: CC0, CC BY, CC BY-SA and public domain, credited on the Sounds screen and in
docs/features-settings.md), and with ffmpeg makes each one:

- mono, 24 kHz (the speaker's own rate);
- the same loudness (an RMS of -23 dBFS, the peaks kept under -1 dBFS), so a mix starts out even
  and the sliders do the rest;
- its last 0.2 s crossfaded into its start, so the loop wraps without a click;
- Opus at BITRATE (ffmpeg's libopus), about 4 MB for all 14 (as WAV: 36 MB, too big for flash), CELT
  only (-application lowdelay): cheaper to decode than the SILK + CELT hybrid "audio" picks, and as
  good for these noise-like sounds.

sounds.bin (src/ambient_core.c reads it): a 20-byte header, "SNDP", version 2, how many sounds, the image's
size, and the CRC-32 of everything after the header (zlib's; the board checks it at start-up and when it
installs the file from the card, src/ambient_install_core.c); then
per sound 32 bytes: its key (8 bytes, NUL-padded), where its packets start and how many bytes
they take (from the image's start), its length in samples at 24 kHz, the decoder's pre-skip
(samples at 24 kHz to drop after a reset; 2 bytes, then 2 spare), how many packets, and 4 spare
bytes. Each packet is a 2-byte
little-endian length and the Opus packet. The board decodes them in order and starts again from
the first (decoder reset, pre-skip dropped) once the sound's samples are out: the loop is
sample-exact.

It also fetches Blanket's icon for each sound (data/resources/icons/scalable/emblems, GNOME
symbolic SVGs) and, with ImageMagick, makes <name>.a8 of it in --icons: ICON x ICON bytes, each
pixel's alpha (LVGL's A8 format; the screen draws it in its own colour). Those go in the card's
sounds/ folder (with --port: sent over devctl); without them the screen shows built-in icons.
The icons are GPL-3.0 (as the rest of Blanket), unlike this repository and the sounds, so they
stay out of both the repository and the flash image: only a card has them.

Downloads are kept in --cache, so a second run needs no network.
"""
import argparse
import array
import math
import os
import struct
import subprocess
import sys
import urllib.request
import zlib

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
BITRATE = "48k"         # Opus: noise-like sounds (rain, the noises) get swishy much below this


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


def encode_opus(a):
    """a (mono, RATE) as Opus: (its packets, the pre-skip at RATE), with ffmpeg's libopus in an Ogg stream."""
    if sys.byteorder != "little":
        a = array.array("h", a)
        a.byteswap()
    ogg = subprocess.run(["ffmpeg", "-v", "error", "-f", "s16le", "-ar", str(RATE), "-ac", "1", "-i", "-",
                          "-c:a", "libopus", "-b:a", BITRATE, "-application", "lowdelay", "-frame_duration", "20",
                          "-f", "ogg", "-"], input=a.tobytes(), check=True, stdout=subprocess.PIPE).stdout
    packets, cur, p = [], b"", 0
    while p < len(ogg):                         # Ogg pages (RFC 3533): one stream, packets from segments
        if ogg[p:p + 4] != b"OggS":
            sys.exit("not an Ogg page at %d" % p)
        nseg = ogg[p + 26]
        lace = ogg[p + 27:p + 27 + nseg]
        q = p + 27 + nseg
        for n in lace:
            cur += ogg[q:q + n]
            q += n
            if n < 255:
                packets.append(cur)
                cur = b""
        p = q
    head = packets[0]
    if head[:8] != b"OpusHead":
        sys.exit("no OpusHead")
    preskip48 = struct.unpack("<H", head[10:12])[0]
    return packets[2:], preskip48 * RATE // 48000   # (OpusHead and OpusTags first)


HEADER = 20             # "SNDP", version, count, size, CRC


def pack(sounds, path):
    """The flash image: sounds is [(key, samples, preskip, packets)]."""
    data_at = HEADER + 32 * len(sounds)
    table, blobs = b"", b""
    for key, samples, preskip, packets in sounds:
        blob = b"".join(struct.pack("<H", len(k)) + k for k in packets)
        table += struct.pack("<8sIIIHHI4x", key.encode(), data_at + len(blobs), len(blob), samples, preskip, 0,
                             len(packets))
        blobs += blob
    body = table + blobs
    hdr = b"SNDP" + struct.pack("<IIII", 2, len(sounds), HEADER + len(body), zlib.crc32(body))
    with open(path, "wb") as f:
        f.write(hdr + body)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default="extras/sounds.bin", help="the flash image (default extras/sounds.bin)")
    ap.add_argument("--cache", default=os.path.expanduser("~/.cache/sudoku-sounds"),
                    help="where the downloads are kept")
    ap.add_argument("--icons", default=os.path.expanduser("~/.cache/sudoku-sounds/icons"),
                    help="where the icons (.a8) go")
    ap.add_argument("--port", help="also send the icons to the board's sounds/ folder over devctl")
    args = ap.parse_args()
    os.makedirs(args.cache, exist_ok=True)
    os.makedirs(args.icons, exist_ok=True)
    sounds, icons = [], []
    for name, src in SOUNDS:
        ogg = os.path.join(args.cache, src)
        fetch(BASE + src, ogg)
        a, gain = level(decode(ogg))
        a = loop(a)
        packets, preskip = encode_opus(a)
        sounds.append((name, len(a), preskip, packets))
        print("%-7s %6.1f s  %+5.1f dB  %4d KB Opus" % (name, len(a) / RATE, gain, sum(len(k) + 2 for k in packets) // 1024))
        stem = src[:-4]
        svg = os.path.join(args.cache, stem + ".svg")
        fetch(ICON_BASE % stem, svg)
        if make_icon(svg, os.path.join(args.icons, name + ".a8")):
            icons.append(name)
    pack(sounds, args.out)
    print("%s: %d sounds, %.2f MB (make sounds flashes it, or the board installs it from the card's root); "
          "%d icons in %s" %
          (args.out, len(sounds), os.path.getsize(args.out) / 1e6, len(icons), args.icons))
    if args.port:
        here = os.path.dirname(os.path.abspath(__file__))
        dev = [sys.executable, os.path.join(here, "devctl.py"), "--port", args.port]
        subprocess.run(dev + ["mkdir sounds"])                 # (an error if it's there: fine)
        for name in icons:
            subprocess.run(dev + ["put %s sounds/%s.a8" % (os.path.join(args.icons, name + ".a8"), name)], check=True)


if __name__ == "__main__":
    main()
