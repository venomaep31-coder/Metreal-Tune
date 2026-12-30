#pragma once
#include <algorithm>
#include <cmath>

// In PSOLA the formants follow the rate at which each grain is read.
struct FormantProcessor {
    static float readRate(bool preserve, float shiftSemis, float pitchRatio) {
        const float r = std::pow(2.0f, shiftSemis / 12.0f) * (preserve ? 1.0f : pitchRatio);
        return std::min(1.5f, std::max(0.67f, r));
    }
};
