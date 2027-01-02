#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// YIN on a ~24 kHz decimated mono signal. No heap use.
class PitchDetector {
public:
    void prepare(double sr) {
        dec = std::max(1, (int)std::lround(sr / 24000.0)); rate = sr / dec;
        coef = 1.0f - (float)std::exp(-2.0 * 3.14159265 * 3000.0 / sr);
        buf.fill(0); lp1 = lp2 = 0; pos = count = hop = 0; freq = pending = 0; conf = 0; agree = 0;
    }
    // sensitivity 0..1: higher accepts weaker periodicity
    void push(float x, float fmin, float fmax, float sensitivity) {
        lp1 += coef * (x - lp1); lp2 += coef * (lp1 - lp2);
        if (++count < dec) return;
        count = 0; buf[(size_t)pos] = lp2; pos = (pos + 1) % N;
        if (++hop >= 160) { hop = 0; analyse(fmin, fmax, sensitivity); }
    }
    float getFrequency() const { return freq; }   // 0 = unvoiced
    float getConfidence() const { return conf; }
private:
    static constexpr int W = 600, MaxTau = 420, N = W + MaxTau;
    void analyse(float fmin, float fmax, float sens) {
        for (int i = 0; i < N; ++i) x[(size_t)i] = buf[(size_t)((pos + i) % N)];
        float energy = 0; for (int i = N - W; i < N; ++i) energy += x[(size_t)i] * x[(size_t)i];
        const int lo = std::max(2, (int)(rate / fmax)), hi = std::min(MaxTau - 1, (int)(rate / fmin));
        if (energy / W < 1.0e-5f) { freq = 0; conf = 0; return; }   // silence gate, about -50 dB
        float sum = 0;
        for (int t = 1; t <= hi + 1; ++t) {
            float s = 0;
            for (int i = 0; i < W; ++i) { float v = x[(size_t)(N - W + i)] - x[(size_t)(N - W + i - t)]; s += v * v; }
            sum += s; d[(size_t)t] = sum > 0 ? s * (float)t / sum : 1.0f;
        }
        const float thresh = 0.08f + 0.22f * sens;
        int best = 0;
        for (int t = lo; t <= hi; ++t)
            if (d[(size_t)t] < thresh) { while (t < hi && d[(size_t)t + 1] < d[(size_t)t]) ++t; best = t; break; }
        if (best == 0) { if (++misses > 3) { freq = 0; conf = 0; } return; }
        misses = 0;
        float a = d[(size_t)best - 1], b = d[(size_t)best], c = d[(size_t)best + 1], den = a - 2 * b + c;
        float tau = (float)best + (std::abs(den) > 1e-9f ? 0.5f * (a - c) / den : 0.0f);
        float f = (float)(rate / tau); conf = 1.0f - b;
        // a jump of more than 3.5 semitones needs 3 agreeing frames
        if (freq > 0 && std::abs(12.0f * std::log2(f / freq)) > 3.5f) {
            agree = (pending > 0 && std::abs(12.0f * std::log2(f / pending)) < 1.0f) ? agree + 1 : 1;
            pending = f; if (agree < 3) return;
        }
        agree = 0; pending = 0;
        if (freq <= 0) h1 = h2 = f;
        freq = std::max(std::min(f, h1), std::min(std::max(f, h1), h2)); h2 = h1; h1 = f;
    }
    std::array<float, N> buf{}, x{};
    std::array<float, MaxTau + 2> d{};
    double rate = 24000; int dec = 2, pos = 0, count = 0, hop = 0, agree = 0, misses = 0;
    float h1 = 0, h2 = 0, coef = 0.3f, lp1 = 0, lp2 = 0, freq = 0, pending = 0, conf = 0;
};
