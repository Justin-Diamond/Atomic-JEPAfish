"""Bundle the offline Atom preview. Requires only Python 3.9 or newer."""
import argparse
import base64
import hashlib
import html
import json
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
ASSETS = HERE / "assets"
DEVICE = ROOT / "JEPAfishVoice"
OUTPUT = ROOT / "JEPAfish-Atom.html"


def b64(path, size=None):
    raw = path.read_bytes()
    if size is not None and len(raw) != size:
        raise ValueError(f"Expected {size} bytes in {path.name}, found {len(raw)}")
    return base64.b64encode(raw).decode("ascii")


def piece_masks():
    # Reuse the same pixel art as the 128 x 128 display.
    source = (DEVICE / "screen.hpp").read_text(encoding="utf8")
    bits = source.split("pieces[6][10] = {", 1)[1].split("};", 1)[0]
    masks = [[int(v.strip(), 0) for v in row.split(",")]
             for row in re.findall(r"\{([^{}]+)\}", bits)]
    if len(masks) != 6 or any(len(row) != 10 or max(row) >= 512 for row in masks):
        raise ValueError("Expected six 9 x 10 chess piece masks in screen.hpp")
    return masks


def bundle():
    data = {
        "wasm": b64(HERE / "wasm" / "JEPAfish-live.wasm"),
        "evaluator": b64(ROOT / "reference" / "JEPAfish-384.nnue", 604452),
        "predictor": b64(ROOT / "reference" / "JEPAfish-live.pred", 198400),
    }
    worker = (HERE / "worker.js").read_text(encoding="utf8")
    marker = "/* EMBED_ENGINE */ {}"
    if worker.count(marker) != 1:
        raise ValueError("Missing embedded worker marker")
    worker = worker.replace(marker, json.dumps(data))
    # Keep the vendored ES module unmodified and omit its export and map trailer.
    chess = (ASSETS / "chess.js").read_text(encoding="utf8")
    chess, sep, _ = chess.rpartition("\nexport {")
    if not sep or "</script" in chess.lower():
        raise ValueError("Unexpected chess.js bundle")
    notices = [
        ("JEPAfish", ROOT / "LICENSE"),
        ("chess-library", DEVICE / "LICENSE-chess.txt"),
        ("Inter", ASSETS / "site-nav-inter-LICENSE.txt"),
        ("chess.js 1.4.0", ASSETS / "chess.js-LICENSE.txt"),
    ]
    credits = "\n\n".join(title + "\n" + path.read_text(encoding="utf8").strip()
                          for title, path in notices)
    simulator = (HERE / "simulator.js").read_text(encoding="utf8")
    page = (HERE / "shell.html").read_text(encoding="utf8").replace("@@SIM@@", simulator)
    values = {
        "STYLE": (HERE / "simulator.css").read_text(encoding="utf8"),
        "LOGO": b64(ASSETS / "jepafish-320.webp"),
        "FONT": b64(ASSETS / "site-nav-inter.woff2"),
        "PIECES": json.dumps(piece_masks()),
        "LIBRARY": chess,
        "WORKER": json.dumps(worker).replace("</", r"<\/"),
        "CREDITS": html.escape(credits),
    }
    if set(re.findall(r"@@([A-Z]+)@@", page)) != values.keys():
        raise ValueError("Unexpected HTML template markers")
    for name, value in values.items():
        page = page.replace("@@" + name + "@@", value)
    return page.encode("utf8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="check the generated HTML without writing")
    args = parser.parse_args()
    content = bundle()
    if args.check:
        if not OUTPUT.is_file() or OUTPUT.read_bytes().replace(b"\r\n", b"\n") != content:
            raise SystemExit("Preview is missing or stale. Run python preview/build.py.")
    else:
        OUTPUT.write_bytes(content)
    print(OUTPUT.name, len(content), "bytes", hashlib.sha256(content).hexdigest())
