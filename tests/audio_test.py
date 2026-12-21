"""Run the microphone driver against synthetic samples with Python 3 and C++17.

From the project root, run python tests/audio_test.py. Set CXX to a compiler
executable or pass a compiler command as arguments, e.g. python tests/audio_test.py clang++.
No board, audio device, Arduino installation or third-party Python packages are needed.
"""

import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory


HEADER = Path(__file__).resolve().parents[1] / "JEPAfishVoice" / "voice_input.hpp"

# Simulate the same asynchronous contract as the base. record() only queues a
# destination. The callback releases it after the simulated clock advances.
FAKE_BOARD = r"""
#pragma once
#include <stddef.h>
#include <stdint.h>

static bool routed, plugged, stalled, failRecord;
static uint32_t ticks;
inline uint32_t millis() { return ticks; }

namespace m5gfx::i2c {
struct i2c_temporary_switcher_t {
    i2c_temporary_switcher_t(int bus, int sda, int scl) {
        routed = bus == 1 && sda == 38 && scl == 39;
    }
    void restore() { routed = false; }
};
}

struct Microphone {
    struct Config {
        int pin_bck = 8, pin_ws = 6, pin_data_in = 7, i2s_port = 0;
        int sample_rate = 0, over_sampling = 0, magnification = 0, noise_filter_level = 0;
        bool stereo = true;
    } cfg;
    Config config() const { return cfg; }
    void config(Config c) { cfg = c; }
    using Callback = void (*)(void*, void*, size_t);
    Callback callback = nullptr;
    void* context = nullptr;
    void setBufferReleaseCallback(void* ctx, Callback fn) { context = ctx; callback = fn; }
    int16_t* pending = nullptr;
    size_t length = 0;
    bool active = false;
    uint16_t sequence = 0;
    bool isRunning() const { return active; }
    bool begin() {
        sequence = 0;
        active = cfg.sample_rate == 16000 && !cfg.stereo;
        return active;
    }
    void end() { pending = nullptr; active = false; }
    bool record(int16_t* dest, size_t count) {
        if (pending || !active || !callback || failRecord) return false;
        pending = dest;
        length = count;
        return true;
    }
    void release(bool shortBlock = false) {
        if (!pending || stalled) return;
        auto dest = pending;
        pending = nullptr;
        // Exercise both extremes of the signed sample range and rollover.
        for (size_t i = 0; i < length; ++i) dest[i] = int16_t(int(sequence++) - 32768);
        callback(context, dest, length - (shortBlock ? 1 : 0));
    }
};

struct SpeakerStub {
    struct Config { int pin_data_out = 5, pin_bck = 8, pin_ws = 6, i2s_port = 0; };
    Config config() const { return {}; }
    bool active = false, stuck = false;
    unsigned tones = 0;
    bool isRunning() const { return active; }
    bool begin() { active = true; return true; }
    void end() { active = false; }
    void setVolume(int) {}
    bool tone(int, int) { ++tones; return active; }
    bool isPlaying() const { return stuck; }
};

struct {
    struct Config { struct { bool atomic_spk, atomic_echo; } external_speaker; };
    Config config() const { return {}; }
    bool echoSelected = false;
    void begin(Config c) {
        echoSelected = !c.external_speaker.atomic_spk && c.external_speaker.atomic_echo;
    }
    struct {
        bool scanID(uint8_t address) const { return routed && address == 0x18 && plugged; }
    } In_I2C;
    Microphone Mic;
    SpeakerStub Speaker;
} M5;

inline void delay(unsigned ms) {
    ticks += ms;
    M5.Mic.release();
}
"""


TEST = r"""
#include "voice_input.hpp"
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { \
    std::fprintf(stderr, "Audio check failed at line %d: %s\n", __LINE__, #expr); \
    return 1; \
} } while (false)

int main() {
    namespace v = voice_input;
    int16_t out[1024];
    CHECK(!v::begin() && M5.echoSelected && !routed && !M5.Mic.active);
    CHECK(!v::start() && !v::beep());
    plugged = true;
    CHECK(v::start() && !routed && !v::beep() && M5.Speaker.tones == 0);

    // Cross the driver's block boundaries at many different offsets.
    uint16_t expected = 0;
    for (int i = 0; i < 250; ++i) {
        size_t n = 1 + (i * 157) % 1024;
        CHECK(v::read(out, n));
        for (size_t j = 0; j < n; ++j) CHECK(out[j] == int(expected++) - 32768);
    }
    v::stop();
    CHECK(!M5.Mic.active && !M5.Mic.callback && !v::read(out, 256));
    for (auto& block : v::detail::pcm) for (auto sample : block) CHECK(!sample);
    CHECK(v::beep() && M5.Speaker.tones == 1 && !M5.Speaker.active);
    M5.Speaker.stuck = true;
    CHECK(!v::beep() && !M5.Speaker.active);

    // Reject a partial block and an overrun instead of joining broken audio.
    CHECK(v::start());
    M5.Mic.release(true);
    CHECK(!v::read(out, 256) && !M5.Mic.active);
    CHECK(v::start());
    for (uint32_t i = 0; i < v::detail::blocks; ++i) M5.Mic.release();
    CHECK(!v::read(out, 256) && !M5.Mic.active);

    // A stalled microphone must time out even across millis() rollover.
    stalled = true;
    ticks = UINT32_MAX - 10;
    CHECK(v::start() && !v::read(out, 512) && !M5.Mic.active);
    CHECK(ticks >= 289 && ticks < 400);
    stalled = false;
    failRecord = true;
    CHECK(!v::start() && !M5.Mic.active);
    failRecord = false;
    CHECK(v::start() && v::read(out, 512) && out[0] == -32768 && out[511] == -32257);
    v::stop();
    return 0;
}
"""


def compiler_command(args):
    if args:
        return args
    if os.environ.get("CXX"):
        return [os.environ["CXX"]]
    for name in ("c++", "g++", "clang++", "cl"):
        compiler = shutil.which(name)
        if compiler:
            return [compiler]
    raise SystemExit("A C++17 compiler is required. Set CXX to its executable path.")


def run(args):
    compiler = compiler_command(args)
    compiler_path = Path(compiler[0])
    if compiler_path.is_file():
        compiler[0] = str(compiler_path.resolve())
    msvc = compiler_path.stem.lower() in ("cl", "clang-cl")
    with TemporaryDirectory(prefix="jepafish-audio-") as directory:
        tmp = Path(directory)
        # Keep the fake headers beside a fresh copy of the real driver.
        # This prevents an installed Arduino SDK from intercepting the test.
        shutil.copyfile(HEADER, tmp / HEADER.name)
        (tmp / "Arduino.h").write_text(FAKE_BOARD, encoding="utf8")
        (tmp / "M5Unified.h").touch()
        (tmp / "test.cpp").write_text(TEST, encoding="utf8")
        binary = "audio-test.exe" if os.name == "nt" else "audio-test"
        if msvc:
            options = ["/nologo", "/std:c++17", "/EHsc", "/I.", "test.cpp", "/Fe" + binary]
        else:
            options = ["-std=c++17", "-I.", "test.cpp", "-o", binary]
        subprocess.run([*compiler, *options], cwd=tmp, check=True)
        subprocess.run([str(tmp / binary)], cwd=tmp, check=True, timeout=10)
    print("Synthetic microphone tests passed, including buffering, timeout and speaker checks.")


if __name__ == "__main__":
    run(sys.argv[1:])
