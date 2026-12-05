#!/usr/bin/env python3
"""
The screenshots of the variant pages (docs/variants/): each variant's example puzzle opened
on the board, from Puzzles > Imported > variant-examples, saved as
docs/screenshots/variants/<page>.png.

    python3 tools/variant_shots.py --port /dev/ttyACM1              all of them
    python3 tools/variant_shots.py --port /dev/ttyACM1 kropki 18    just these (page names or numbers)

First, once: import docs/variant-examples.sdx on the board (devctl "import docs/variant-examples.sdx").
Each puzzle is brought up with devctl "open imported <id> <n>" (the collection's id from "colls"),
the way a tap on it in the list would, all in one session. Nothing is played: a puzzle only opened isn't saved as a
game. A rules card that pops up (the first time a variant is opened) is closed with OK.

With a devctl session running for the port (devctl.py --port P --serve), the commands go through it and the board
isn't reset; without one, the port is opened here (one reset).
"""
import argparse
import contextlib
import io
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import devctl  # noqa: E402  (tools/devctl.py: the serial connection, commands and screenshots)

# the pages, in the order of docs/variant-examples.sdx (variant-examples #1, #2, ...)
PAGES = ["classic", "x-sudoku", "mini-6x6", "hyper", "jigsaw", "killer", "anti-knight", "even-odd",
         "consecutive", "thermo", "sandwich", "kids-4x4", "anti-king", "non-consecutive", "disjoint-groups",
         "asterisk", "kropki", "xv", "greater-than", "quadruple", "arrow", "renban", "german-whispers",
         "skyscraper", "little-killer", "palindrome", "region-sum-lines", "x-sums",
         "zipper-lines", "frame", "between-lines", "entropic-lines", "modular-lines", "center-dot",
         "outside-sudoku", "rossini", "diagonal-non-consecutive", "dutch-whispers", "parity-lines", "slow-thermo",
         "fortress", "argyle", "nabner", "numbered-rooms", "sum-skyscrapers",
         "lockout-lines", "sumless-killer", "double-arrow", "diagonal-consecutive", "10-lines", "girandola",
         "159-sudoku", "product-killer", "extra-regions", "anti-diagonal", "pill-arrows", "odd-even-skyscrapers",
         "chess-sudoku", "magic-square", "average-lines", "dutch-flatmates", "mathrax",
         "point-symmetry", "before-nine", "quadro", "anti-queen-9s", "next-to-nine", "clone-sudoku",
         "search-nine", "battlefield", "sequence-lines", "battenburg", "mini-8x8",
         "jigsaw-7x7", "jigsaw-6x6", "jigsaw-8x8",
         "weak-palindrome", "calcudoku-killer", "jigsaw-5x5", "prime-sudoku", "count-circles",
         "kropki-lines", "difference-dots", "high-low", "toroidal-sudoku", "local-min-max",
         "miracle", "same-difference-lines", "product-dots", "anti-xv", "jigsaw-x", "ratio-dots",
         "percent-sudoku", "clockface", "doublers"]


def read_png(path):
    """width, height and the RGB rows of a PNG as devctl writes it (8-bit RGB, no filters)"""
    data = open(path, "rb").read()
    w, h = struct.unpack(">II", data[16:24])
    idat, pos = b"", 8
    while pos < len(data):
        n, kind = struct.unpack(">I4s", data[pos:pos + 8])
        if kind == b"IDAT":
            idat += data[pos + 8:pos + 8 + n]
        pos += 12 + n
    raw = zlib.decompress(idat)
    return w, h, [raw[y * (w * 3 + 1) + 1:(y + 1) * (w * 3 + 1)] for y in range(h)]


def ok_button_y(path):
    """the y of a dialog's blue OK button down the middle of the screen (x = 360), or None"""
    w, h, rows = read_png(path)
    x = w // 2 * 3
    ys = [y for y in range(h) if rows[y][x + 2] > 200 and rows[y][x] < 90 and rows[y][x + 1] < 150]
    return (ys[0] + ys[-1]) // 2 if ys else None


class Link:
    """devctl commands on the board, each run's printout returned: through the port's session if one runs (no
    reset), else on the port opened here (the board resets once, when it opens)"""
    def __init__(self, port, baud, verbose):
        self.port, self.board = port, None
        if devctl.session_call(port, {"ping": True}) is None:
            self.board = devctl.Board(port, baud, True, verbose)
            self.parser = devctl.make_parser()

    def run(self, cmd):
        buf = io.StringIO()
        argv = ["--port", self.port, cmd]
        with contextlib.redirect_stdout(buf):
            if self.board:
                try:
                    code = devctl.execute(self.board, self.parser.parse_args(argv))
                except SystemExit as e:
                    code = e.code
            else:
                code = devctl.session_call(self.port, {"argv": argv, "cwd": os.getcwd()})
        if code not in (0, None):
            sys.exit("%s: %s" % (cmd, buf.getvalue().strip() or "failed"))
        return buf.getvalue()

    def close(self):
        if self.board:
            self.board.ser.close()                              # (closing the port resets the board: Home)
            return
        for _ in range(3):                                      # a session: back to Home as a reset would leave it
            if self.run("screen").strip().startswith("home"):   # (genbench refuses while a game is open)
                break
            self.run("tap 70 35; wait 700")                     # (the game's "< List", the list's "< Home")


def collection_id(link, name):
    """the id of the imported collection called name (devctl "colls")"""
    for row in link.run("colls").splitlines()[1:]:
        kind, cid, _, coll = row.split(None, 3)
        if kind == "imported" and coll == name:
            return int(cid)
    sys.exit("no imported collection called %s: import docs/variant-examples.sdx first" % name)


def shoot(args, link, cid, k, out):
    """puzzle k of the collection brought up on the game screen (devctl "open"), its rules card closed, saved"""
    name = link.run("open imported %d %d" % (cid, k)).strip()
    if not name.endswith("#%d" % k):
        sys.exit("opened %r, not %s #%d" % (name, args.collection, k))
    link.run("wait 1200")
    for _ in range(3):                                          # the variant's rules, the first time
        if not link.run("screen").strip().endswith("+dialog"):
            break
        tmp = os.path.abspath(out + ".dialog.png")
        link.run("shot %s" % tmp)
        oy = ok_button_y(tmp)
        if oy is None:
            sys.exit("a dialog without an OK button over the game: see " + tmp)
        os.remove(tmp)
        link.run("tap 360 %d; wait 700" % oy)               # (again if it hasn't closed yet)
    where = link.run("screen").strip()
    if where != "game":
        sys.exit("not on the game screen: " + where)
    link.run("shot %s" % os.path.abspath(out))
    print("%s #%d -> %s" % (args.collection, k, out), flush=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", default="/dev/ttyACM0")
    ap.add_argument("--baud", type=int, default=921600)
    ap.add_argument("--out", default=os.path.join("docs", "screenshots", "variants"), help="folder for the PNGs")
    ap.add_argument("--collection", default="variant-examples", help="the imported collection's name")
    ap.add_argument("-v", "--verbose", action="store_true")
    ap.add_argument("variants", nargs="*", help="page names (kropki) or numbers 1-%d; none: all" % len(PAGES))
    args = ap.parse_args()
    todo = []
    for v in args.variants or [str(i + 1) for i in range(len(PAGES))]:
        k = int(v) if v.isdigit() else (PAGES.index(v) + 1 if v in PAGES else 0)
        if not 1 <= k <= len(PAGES):
            sys.exit("unknown variant: %s (one of: %s, or 1-%d)" % (v, ", ".join(PAGES), len(PAGES)))
        todo.append(k)
    os.makedirs(args.out, exist_ok=True)
    link = Link(args.port, args.baud, args.verbose)
    link.run("wait 1500")                                       # (the first screen settles)
    cid = collection_id(link, args.collection)
    for k in todo:
        shoot(args, link, cid, k, os.path.join(args.out, PAGES[k - 1] + ".png"))
    link.close()


if __name__ == "__main__":
    main()
