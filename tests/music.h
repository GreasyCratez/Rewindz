// music.h - a bar of made-up music for the tests: kick, snare, hats, bass and a wide chord. No samples.
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
struct Stereo { std::vector<float> l, r; };
inline Stereo music(double seconds, float sr = 48000, double bpm = 90, float level = 0.35f)
{
    const int n = (int)(seconds * sr);
    Stereo s; s.l.assign(n, 0); s.r.assign(n, 0);
    uint32_t q = 12345;
    auto rnd = [&] { q ^= q << 13; q ^= q >> 17; q ^= q << 5; return (float)(int32_t)q / 2147483648.0f; };
    const double beat = 60.0 / bpm * sr;
    double hp = 0, ph[8] = {}, kp = 0;
    static const double chord[4] = { 220.0, 261.63, 329.63, 392.0 }, bass[4] = { 55, 55, 65.4, 49 };
    for (int i = 0; i < n; ++i)
    {
        const double b = i / beat, e = b * 2, f8 = (e - std::floor(e)) * beat / 2 / sr, f1 = (b - std::floor(b)) * beat / sr;
        const int bt = (int)b % 4;
        float l = 0, r = 0;
        if (bt == 0 || bt == 2) { if (f1 < 1.0 / sr) kp = 0; kp += (48 + 140 * std::exp(-f1 * 40)) / sr; const float k = (float)(std::sin(6.2832 * kp) * std::exp(-f1 * 9)); l += k; r += k; }
        const float w = rnd(); hp += (w - hp) * 0.35; const float hi = w - (float)hp;
        if (bt == 1 || bt == 3) { const float k = (float)((0.6 * w + 0.5 * std::sin(6.2832 * 190 * f1)) * std::exp(-f1 * 14)); l += 0.7f * k; r += 0.7f * k; }
        const float h = hi * (float)std::exp(-f8 * 55) * 0.35f; l += h; r += 0.7f * h;
        const double bf = bass[((int)(b / 2)) % 4]; ph[4] += bf / sr;
        const double bs = std::sin(6.2832 * ph[4]) + 0.3 * std::sin(12.566 * ph[4]) + 0.12 * std::sin(18.85 * ph[4]);
        l += 0.35f * (float)bs; r += 0.35f * (float)bs;
        for (int k = 0; k < 4; ++k) { ph[k] += chord[k] / sr; double a = 0; for (int m = 1; m < 7; ++m) a += std::sin(6.2832 * m * ph[k] + k) / (m * 1.3); (k & 1 ? l : r) += 0.10f * (float)a; (k & 1 ? r : l) += 0.05f * (float)a; }
        s.l[i] = l * level; s.r[i] = r * level;
    }
    return s;
}
