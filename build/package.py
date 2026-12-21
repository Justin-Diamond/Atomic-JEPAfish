"""Build the local kit ZIP from an explicit list of source files and verified outputs."""
from pathlib import Path
import hashlib
import json
import subprocess
import sys
import zipfile

root = Path(__file__).resolve().parents[1]
build = root / "build"
firmware = build / "voice-output"
dist = root / "dist"
files = (build / "kit-files.txt").read_text(encoding="utf8").splitlines()
if not __debug__:
    raise SystemExit("Use standard Python with assertions enabled")
if len(files) != len(set(files)) or "build/kit-files.txt" not in files:
    raise ValueError("Unexpected source manifest")
subprocess.run([sys.executable, "-B", str(root / "preview/build.py")], check=True)
image_name = "JEPAfishVoice-8MiB.bin"
image = (firmware / image_name).read_bytes()
checks = json.loads((firmware / "verification.json").read_bytes())
def sha(data):
    return hashlib.sha256(data).hexdigest()

assert len(image) == checks["image_bytes"] == 8*1024*1024
assert sha(image) == checks["image_sha256"]
assert sha(image[0x10000:0x10000+checks["app_bytes"]]) == checks["app_sha256"]
assert sha(image[0x500000:0x500000+checks["speech_bytes"]]) == checks["speech_sha256"]
for name in ("JEPAfish-384.nnue", "JEPAfish-live.pred"):
    assert (root / "reference" / name).read_bytes() in image[0x10000:0x500000]
dist.mkdir(exist_ok=True)
out = dist / "Atomic-JEPAfish-V1B.zip"
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=8) as package:
    for name in files + ["JEPAfish-Atom.html"]:
        source = (root / name).resolve()
        if not name or not source.is_relative_to(root) or source.relative_to(root).as_posix()!=name:
            raise ValueError(f"Invalid path {name}")
        package.write(source, name)
    for name in (image_name, "verification.json"):
        package.write(firmware / name, name)
with zipfile.ZipFile(out) as package:
    assert package.testzip() is None
    assert len(package.namelist()) == len(set(package.namelist()))
    assert package.read(image_name) == image
(dist / "SHA256SUMS.txt").write_text(
    f"{sha(out.read_bytes())}  {out.name}\n{sha(image)}  {image_name}\n"
    f"{sha((root/'JEPAfish-Atom.html').read_bytes())}  JEPAfish-Atom.html\n", encoding="ascii")
print("Kit verified", out.name, out.stat().st_size, "bytes")
