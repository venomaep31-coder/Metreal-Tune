#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

// Stereo TD-PSOLA. Output is delayed by exactly `latency` samples.
class PitchShifter {
public:
    void prepare(int maxLatency) {
        int size = 1; while (size < maxLatency * 4) size <<= 1;
        mask = size - 1;
        for (int c = 0; c < 2; ++c) { in[c].assign((size_t)size, 0.0f); acc[c].assign((size_t)size, 0.0f); }
        wsum.assign((size_t)size, 0.0f);
        reset(maxLatency);
    }
    void reset(int newLatency) {
        latency = newLatency; n = 0; next = 0; mark = 0;
        for (int c = 0; c < 2; ++c) { std::fill(in[c].begin(), in[c].end(), 0.0f); std::fill(acc[c].begin(), acc[c].end(), 0.0f); }
        std::fill(wsum.begin(), wsum.end(), 0.0f);
    }
    // period in samples; voiced=false gives a transparent overlap-add
    void process(float l, float r, float period, bool voiced, float ratio, float rate, bool hq,
                 float& outL, float& outR, float& dryL, float& dryR) {
        in[0][(size_t)(n & mask)] = l; in[1][(size_t)(n & mask)] = r;
        const double T = std::min((double)period, latency * 0.6);
        const int half = std::max(16, (int)std::min(T, (latency - 0.5 * T - 4) / (1.0 + rate)));
        while (next - half + latency <= (double)n) {
            double src = next;
            if (voiced) {
                if (std::abs(next - mark) > 2 * T) mark = next;
                while (mark + 0.5 * T < next) mark = align(mark, T);
                while (mark - 0.5 * T > next) mark -= T;
                src = mark;
            }
            addGrain(next, src, half, voiced ? rate : 1.0f, hq);
            next += voiced ? T / ratio : (double)half;
        }
        const long long o = n - latency;
        const size_t i = (size_t)(o & mask);
        const float w = std::max(0.5f, wsum[i]);
        outL = o >= 0 ? acc[0][i] / w : 0.0f; outR = o >= 0 ? acc[1][i] / w : 0.0f;
        dryL = o >= 0 ? in[0][i] : 0.0f; dryR = o >= 0 ? in[1][i] : 0.0f;
        acc[0][i] = acc[1][i] = wsum[i] = 0.0f;
        ++n;
    }
private:
    // next pitch mark: the position about one period on whose waveform best matches the last one
    double align(double prev, double T) const {
        const int w = std::min((int)(T * 0.5), 400), range = std::max(1, (int)(T * 0.12));
        const long long a = (long long)prev, b = (long long)(prev + T);
        auto x = [&](long long j) { return (j >= 0 && j <= n) ? in[0][(size_t)(j & mask)] + in[1][(size_t)(j & mask)] : 0.0f; };
        float best = -2.0f; int shift = 0;
        for (int d = -range; d <= range; d += 2) {
            float xy = 0, yy = 1.0e-9f, xx = 1.0e-9f;
            for (int k = -w; k < w; k += 3) { const float u = x(a + k), v = x(b + d + k); xy += u * v; xx += u * u; yy += v * v; }
            const float c = xy / std::sqrt(xx * yy);
            if (c > best) { best = c; shift = d; }
        }
        return prev + T + (best > 0.5f && std::abs(shift) > 2 ? 0.5 * shift : 0.0);
    }
    void addGrain(double centre, double src, int half, float rate, bool hq) {
        const long long c = (long long)std::floor(centre);
        const long long outNow = n - latency;
        for (int k = -half; k < half; ++k) {
            if (c + k < outNow || c + k < 0) continue;
            const double p = src + (k - (centre - (double)c)) * rate;
            const long long q = (long long)std::floor(p);
            const float f = (float)(p - (double)q);
            const float w = 0.5f + 0.5f * std::cos(3.14159265f * (float)k / (float)half);
            const size_t i = (size_t)((c + k) & mask);
            wsum[i] += w;
            for (int ch = 0; ch < 2; ++ch) {
                auto s = [&](long long j) { return (j >= 0 && j <= n) ? in[ch][(size_t)(j & mask)] : 0.0f; };
                const float a = s(q), b = s(q + 1);
                float v = a + f * (b - a);
                if (hq) { const float z = s(q - 1), e = s(q + 2);
                    v = a + 0.5f * f * (b - z + f * (2 * z - 5 * a + 4 * b - e + f * (3 * (a - b) + e - z))); }
                acc[ch][i] += v * w;
            }
        }
    }
    std::vector<float> in[2], acc[2], wsum;
    long long n = 0; int mask = 0, latency = 0; double next = 0, mark = 0;
};
