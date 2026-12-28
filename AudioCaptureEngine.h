// Captures stereo input. push() runs on the audio thread: no allocation, never waits.
#pragma once
#include <algorithm>
#include <atomic>
#include <thread>
#include <vector>
class AudioCaptureEngine {
public:
    static constexpr int maxSeconds = 360;
    void prepare(double sr) { Guard g(busy); recording = false; if (sr != rate) { buf.clear(); frames = 0; rate = sr; } }
    void start() { Guard g(busy); if (buf.empty()) buf.resize(size_t(rate * maxSeconds) * 2); recording = true; }
    void stop() { recording = false; }
    void clear() { Guard g(busy); recording = false; frames = 0; }
    void push(const float* l, const float* r, int n) {
        if (!recording || busy.test_and_set(std::memory_order_acquire)) return;
        size_t at = frames, room = buf.size() / 2 - at, count = std::min(room, size_t(n));
        for (size_t i = 0; i < count; ++i) { buf[(at + i) * 2] = l[i]; buf[(at + i) * 2 + 1] = r[i]; }
        frames = at + count;
        if (count == room) recording = false;
        busy.clear(std::memory_order_release);
    }
    std::vector<float> copy() { Guard g(busy); return { buf.begin(), buf.begin() + frames * 2 }; }
    double seconds() const { return frames / rate; }
    double sampleRate() const { return rate; }
    bool isRecording() const { return recording; }
private:
    struct Guard {
        std::atomic_flag& f;
        explicit Guard(std::atomic_flag& x) : f(x) { while (f.test_and_set(std::memory_order_acquire)) std::this_thread::yield(); }
        ~Guard() { f.clear(std::memory_order_release); }
    };
    std::vector<float> buf; std::atomic<size_t> frames { 0 }; std::atomic<bool> recording { false };
    std::atomic_flag busy = ATOMIC_FLAG_INIT; double rate = 44100;
};
