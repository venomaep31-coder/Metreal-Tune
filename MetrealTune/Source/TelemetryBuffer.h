#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

struct Frame { float in = -1, out = -1; };   // MIDI notes, -1 = unvoiced

class TelemetryBuffer {   // single producer (audio), single consumer (GUI)
public:
    void push(Frame f) { const auto s = fifo.write(1); if (s.blockSize1 > 0) data[(size_t)s.startIndex1] = f; }
    bool pop(Frame& f) { const auto s = fifo.read(1); if (s.blockSize1 == 0) return false; f = data[(size_t)s.startIndex1]; return true; }
private:
    juce::AbstractFifo fifo { 256 };
    std::array<Frame, 256> data{};
};
