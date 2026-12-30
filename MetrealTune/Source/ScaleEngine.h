#pragma once
#include <cmath>

struct ScaleEngine {
    // Nearest enabled MIDI note to `midi`; mask bit n = pitch class n. Returns -1 if none.
    static int nearest(float midi, unsigned mask) {
        int best = -1; float dist = 100;
        const int c = (int)std::lround(midi);
        for (int n = c - 12; n <= c + 12; ++n)
            if ((mask >> ((n % 12 + 12) % 12)) & 1u) {
                float e = std::abs((float)n - midi);
                if (e < dist) { dist = e; best = n; }
            }
        return best;
    }
    // type: 0 chromatic, 1 major, 2 natural minor
    static unsigned mask(int type, int root) {
        const unsigned base = type == 1 ? 0xAB5u : type == 2 ? 0x5ADu : 0xFFFu;
        return ((base << root) | (base >> (12 - root))) & 0xFFFu;
    }
};
