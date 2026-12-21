"""Run the desktop firmware tests without devices, network or the Arduino SDK."""
from pathlib import Path
import json
import os
import subprocess
import sys
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
tests = root / "tests"
core = root / "JEPAfishVoice"
compiler = sys.argv[1:] or [os.environ.get("CXX", "c++")]

def run(*args, **options):
    return subprocess.run([str(arg) for arg in args], check=True, **options)

if __name__ == "__main__":
    run(sys.executable, "-B", tests / "audio_test.py", *compiler)
    with TemporaryDirectory() as temp:
        flags = ["-std=c++17", "-O2", "-ffp-contract=off", "-I", core]
        obj = Path(temp) / "core.o"
        run(*compiler, *flags, "-c", core / "jepafish.cpp", "-o", obj)
        for test in ["hash", "controller_test", "grammar_test", "host"]:
            binary = Path(temp) / (test + (".exe" if os.name == "nt" else ""))
            extra = ["-DPOCKET_VOICE_WITH_ENGINE"] if test == "grammar_test" else []
            run(*compiler, *flags, *extra, tests / (test + ".cpp"), obj, "-o", binary)
            if test != "host":
                run(binary, timeout=90)
                continue
            cases = json.loads((tests / "positions.json").read_bytes())
            result = run(binary, input="\n".join(cases) + "\n", text=True, timeout=90,
                         stdout=subprocess.PIPE)
            info, *lines = result.stdout.splitlines()
            print(info)
            if not cases or len(cases) != len(lines):
                raise RuntimeError("Missing search results")
            for (fen, expected), line in zip(cases.items(), lines):
                if line.split()[:6] != expected:
                    raise RuntimeError(f"{fen}\nExpected {expected}\nReceived {line}")
            print(f"{len(cases)} fixed-node reference searches matched.")
