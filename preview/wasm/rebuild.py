"""Optional, offline WebAssembly rebuild with Zig 0.14.1."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
MODULE = HERE / "JEPAfish-live.wasm"
EXPORTS = ("setup", "inputBuffer", "think", "predictors", "hashBytes")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--zig", default="zig", help="Zig 0.14.1 executable")
    parser.add_argument("--check", action="store_true", help="compare without replacing the bundled module")
    args = parser.parse_args()
    compiler = shutil.which(args.zig)
    if not compiler or subprocess.check_output([compiler, "version"], text=True).strip() != "0.14.1":
        parser.error("Zig 0.14.1 required for the pinned compiler and runtime object layout")

    with tempfile.TemporaryDirectory(dir=HERE) as work:
        tmp = Path(work)
        env = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(tmp / "global"),
                   ZIG_LOCAL_CACHE_DIR=str(tmp / "local"), TEMP=work, TMP=work, TMPDIR=work)
        for source in ("web.cpp", "nnue.hpp", "search.hpp", "vendor/chess.hpp"):
            (tmp / source).parent.mkdir(exist_ok=True)
            shutil.copyfile(HERE / source, tmp / source)
        subprocess.run([compiler, "c++", "-target", "wasm32-wasi", "-mexec-model=reactor",
                        "-std=c++17", "-O3", "-DNDEBUG", "-fno-exceptions",
                        "-DCHESS_NO_EXCEPTIONS", "-msimd128", "-s",
                        *["-Wl,--export=" + f for f in EXPORTS], "web.cpp", "-o", MODULE.name],
                       cwd=tmp, env=env, check=True)

        # Relink the same compiler/runtime objects with a 512 KiB stack and
        # a hard 8 MiB ceiling on WebAssembly linear memory.
        objects = []
        for obj in ("crt1-reactor.o", "web.o", "libc++.a", "libc++abi.a", "libc.a", "libcompiler_rt.a"):
            cache = "local" if obj == "web.o" else "global"
            files = sorted((tmp / cache / "o").glob("*/" + obj))
            if not files or len({digest(p) for p in files}) != 1:
                raise RuntimeError("Missing or ambiguous Zig object: " + obj)
            objects.append(files[0])
        subprocess.run([compiler, "wasm-ld", "-z", "stack-size=524288", "--max-memory=8388608",
                        "--stack-first", "--entry=_initialize", *["--export=" + f for f in EXPORTS],
                        "--strip-all", "--gc-sections", *objects, "-o", MODULE.name],
                       cwd=tmp, env=env, check=True)
        binary = tmp / MODULE.name
        print(MODULE.name, binary.stat().st_size, "bytes", digest(binary))
        if args.check:
            if digest(binary) != digest(MODULE):
                raise SystemExit("The rebuilt bytes differ from the checked-in module.")
            print("Matches the checked-in module.")
        else:
            binary.replace(MODULE)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


if __name__ == "__main__":
    main()
