#pragma once

// AtomS3R + Atomic Voice Base (K147-V1B). M5Unified 0.3.1 calls the base
// "atomic_echo". It configures the ES8311, speaker amp and I2S port.
// https://docs.m5stack.com/en/core/AtomS3R-AI_Chatbot
// https://github.com/m5stack/M5Unified/blob/master/examples/Advanced/Mic_FFT/Mic_FFT.ino
// Call begin() once in place of M5.begin(). Call start/read/stop from one
// task. Do not poll the IMU concurrently with codec setup or shutdown.
#include <Arduino.h>
#include <M5Unified.h>
#include <atomic>
#include <cstring>

namespace voice_input {
inline constexpr uint32_t sampleRate = 16000;

namespace detail {
constexpr int sda = 38, scl = 39;
constexpr int micIn = 7, speakerOut = 5, bclk = 8, lrclk = 6;
constexpr uint8_t codec = 0x18;
constexpr size_t samples = 256;
constexpr uint32_t blocks = 8;  // 128 ms of PCM, including the block in flight.
inline int16_t pcm[blocks][samples];
inline std::atomic<uint32_t> produced{0}, consumed{0};
inline std::atomic<bool> listening{false}, failed{false};
inline size_t offset = 0;
inline bool configured = false;

inline bool attached() {
    // Same temporary I2C routing as M5Unified's Atomic Echo callbacks.
    // The default callbacks alone do not report a missing codec.
    m5gfx::i2c::i2c_temporary_switcher_t route(1, sda, scl);
    const bool found = M5.In_I2C.scanID(codec);
    route.restore();
    return found;
}

// M5.Mic.record queues capture. Only a released block contains valid data.
// Queue its successor from the capture task so inference cannot introduce
// gaps. Fail the command on overrun rather than joining mismatched audio.
inline void release(void*, void* data, size_t count) {
    if (!listening.load()) return;
    const uint32_t current = produced.load();
    if (data != pcm[current % blocks] || count != samples) {
        failed.store(true);
        return;
    }
    const uint32_t next = current + 1;
    produced.store(next);
    if (next - consumed.load() >= blocks ||
        !M5.Mic.record(pcm[next % blocks], samples)) failed.store(true);
}
} // namespace detail

// Does not start capture. Button and motion controls work without the base.
inline bool begin() {
    auto cfg = M5.config();
    cfg.external_speaker.atomic_spk = false;
    cfg.external_speaker.atomic_echo = true;
    M5.begin(cfg);
    auto mic = M5.Mic.config();
    const auto speaker = M5.Speaker.config();
    if (mic.pin_data_in != detail::micIn || speaker.pin_data_out != detail::speakerOut ||
        mic.pin_bck != detail::bclk || speaker.pin_bck != detail::bclk ||
        mic.pin_ws != detail::lrclk || speaker.pin_ws != detail::lrclk ||
        mic.i2s_port != speaker.i2s_port) return false;
    mic.sample_rate = sampleRate;
    mic.over_sampling = 1;
    mic.stereo = false;
    mic.magnification = 1;
    mic.noise_filter_level = 0;
    M5.Mic.config(mic);
    detail::configured = true;
    return detail::attached();
}

inline void stop() {
    if (detail::listening.exchange(false)) {
        // end() waits for the capture task before releasing its buffers.
        M5.Mic.end();
        M5.Mic.setBufferReleaseCallback(nullptr, nullptr);
        std::memset(detail::pcm, 0, sizeof(detail::pcm));
    }
}

// Begin only after an explicit user request. On a cold start the ES8311 may
// deliver silence for the first second. Drain frames during that interval.
inline bool start() {
    using namespace detail;
    if (listening.load() && !failed.load()) return true;
    stop();
    if (!configured || !attached()) return false;
    if (M5.Speaker.isRunning()) M5.Speaker.end();
    offset = 0;
    produced.store(0);
    consumed.store(0);
    failed.store(false);
    M5.Mic.setBufferReleaseCallback(nullptr, release);
    listening.store(true);
    if (M5.Mic.begin() && M5.Mic.record(pcm[0], samples)) return true;
    stop();
    return false;
}

// Exactly count signed 16-bit mono samples on success. A short frame or
// timeout stops recording. Discard the whole command when this returns false.
inline bool read(int16_t* dst, size_t count) {
    using namespace detail;
    if (!listening.load()) return false;
    if (!dst || !count) { stop(); return false; }
    while (count) {
        const uint32_t index = consumed.load();
        const uint32_t since = millis();
        while (index == produced.load() && !failed.load()) {
            if (!M5.Mic.isRunning() || uint32_t(millis() - since) >= 300) {
                stop();
                return false;
            }
            delay(1);
        }
        if (failed.load()) { stop(); return false; }
        const size_t take = count < samples - offset ? count : samples - offset;
        std::memcpy(dst, pcm[index % blocks] + offset, take * sizeof(*dst));
        offset += take;
        count -= take;
        dst += take;
        if (offset == samples) {
            offset = 0;
            consumed.store(index + 1);
        }
    }
    return true;
}

// Optional confirmation tone. The microphone and speaker share I2S. Stop
// first so neither the microphone nor the recognizer receives the tone.
inline bool beep() {
    if (detail::listening.load() || !detail::configured || !detail::attached()) return false;
    M5.Speaker.setVolume(55);
    if (!M5.Speaker.begin()) return false;
    bool ok = M5.Speaker.tone(880, 65);
    const uint32_t since = millis();
    while (ok && M5.Speaker.isPlaying()) {
        if (uint32_t(millis() - since) > 250) { ok = false; break; }
        delay(1);
    }
    if (ok) delay(45); // Allow the last DAC descriptors to drain.
    M5.Speaker.end();
    return ok;
}
} // namespace voice_input
