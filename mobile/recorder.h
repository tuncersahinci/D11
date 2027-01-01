#pragma once
#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

// Takes the sound on its own thread and writes it as 16 bit mono on another.
class Recorder {
public:
    std::atomic<bool> on{false};
    std::atomic<long> frames{0};

    bool start(const std::string& path) {
        if (on || !(file = fopen(path.c_str(), "wb"))) return false;
        frames = 0; from = to.load(); on = true; writer = std::thread([this] { while (on) { drain(); std::this_thread::sleep_for(std::chrono::milliseconds(20)); } });
        return true;
    }
    void stop() { if (!on) return; on = false; writer.join(); drain(); fclose(file); file = nullptr; }
    void take(float x) {
        if (!on) return;
        unsigned t = to; if (t - from >= SIZE) return;
        ring[t % SIZE] = (int16_t)(x * 32767); to = t + 1; frames++;
    }

private:
    static constexpr unsigned SIZE = 1 << 17;
    std::vector<int16_t> ring = std::vector<int16_t>(SIZE); std::atomic<unsigned> from{0}, to{0}; std::thread writer; FILE* file = nullptr;
    void drain() { while (from != to) { unsigned a = from % SIZE, n = std::min(to - from, SIZE - a); fwrite(&ring[a], 2, n, file); from += n; } }
};
