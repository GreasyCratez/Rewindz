// rw_dsp.h - the small parts Rewindz is built from. SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
//
// Everything here works on two channels and on chunks of at most kChunk samples. Nothing allocates.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace rw {

constexpr int kChunk = 32;
constexpr float kPi = 3.14159265358979f, kTwoPi = 6.28318530717959f, kTiny = 1e-18f;

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline double clampd(double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float dbGain(float db) { return std::exp(db * 0.115129255f); }
inline float smooth01(float x) { x = clampf(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
inline float softTanh(float x) { x = clampf(x, -3.0f, 3.0f); const float q = x * x; return x * (27.0f + q) / (27.0f + 9.0f * q); }
inline float coefMs(float ms, float sr, float n = 1.0f) { return 1.0f - std::exp(-n / (std::max(0.01f, ms) * 0.001f * sr)); }
inline float coefHz(float hz, float sr) { return 1.0f - std::exp(-kTwoPi * std::min(hz, 0.45f * sr) / sr); }
inline float flush(float x) { return (std::fabs(x) < 1e-20f || !std::isfinite(x)) ? 0.0f : x; }

// Four floats at once, the way both NEON and SSE like them (a compiler extension, no intrinsics).
typedef float F4 __attribute__((vector_size(16)));
inline F4 all4(float x) { return F4{ x, x, x, x }; }

struct Rng {
    uint32_t s = 0x9E3779B9u;
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float)(next() >> 8) * (1.0f / 16777216.0f); }              // 0..1
    float bi() { return (float)(int32_t)next() * (1.0f / 2147483648.0f); }           // -1..1
};
inline uint32_t hash32(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ (x >> 16); }

// a slow random line: new targets at `hz`, joined by smooth curves. -1..1
struct Wander {
    float a = 0, b = 0, t = 1;
    float step(Rng& r, float hz, float dt)
    {
        t += hz * dt;
        if (t >= 1.0f) { t -= std::floor(t); a = b; b = r.bi(); }
        return a + (b - a) * smooth01(t);
    }
};

// Two-channel state variable filter (A. Simper's trapezoidal form): safe to sweep.
struct Svf {
    float s1[2] = {}, s2[2] = {}, a1 = 1, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0;
    void clear() { s1[0] = s1[1] = s2[0] = s2[1] = 0; }
    void core(float g, float k) { a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2; }
    static float warp(float hz, float sr) { return std::tan(kPi * clampf(hz, 8.0f, 0.46f * sr) / sr); }
    void low(float hz, float q, float sr) { core(warp(hz, sr), 1.0f / q); m0 = 0; m1 = 0; m2 = 1; }
    void high(float hz, float q, float sr) { const float k = 1.0f / q; core(warp(hz, sr), k); m0 = 1; m1 = -k; m2 = -1; }
    void band(float hz, float q, float sr) { const float k = 1.0f / q; core(warp(hz, sr), k); m0 = 0; m1 = k; m2 = 0; }
    void bell(float hz, float q, float db, float sr)
    {
        const float A = std::exp(db * 0.0575646273f), k = 1.0f / (q * A);
        core(warp(hz, sr), k); m0 = 1; m1 = k * (A * A - 1.0f); m2 = 0;
    }
    void highShelf(float hz, float db, float sr)
    {
        const float A = std::exp(db * 0.0575646273f), k = 1.41421356f;
        core(warp(hz, sr) * std::sqrt(A), k); m0 = A * A; m1 = k * (1.0f - A) * A; m2 = 1.0f - A * A;
    }
    inline float tick(int c, float x)
    {
        const float v3 = x - s2[c], v1 = a1 * s1[c] + a2 * v3, v2 = s2[c] + a2 * s1[c] + a3 * v3;
        s1[c] = 2.0f * v1 - s1[c]; s2[c] = 2.0f * v2 - s2[c];
        return m0 * x + m1 * v1 + m2 * v2;
    }
    void run(float* L, float* R, int n)
    {
        F4 p = { s1[0], s1[1], 0, 0 }, q = { s2[0], s2[1], 0, 0 };
        const F4 A1 = all4(a1), A2 = all4(a2), A3 = all4(a3), M0 = all4(m0), M1 = all4(m1), M2 = all4(m2);
        for (int i = 0; i < n; ++i)
        {
            const F4 x = { L[i], R[i], 0, 0 }, v3 = x - q, v1 = A1 * p + A2 * v3, v2 = q + A2 * p + A3 * v3;
            p = v1 + v1 - p; q = v2 + v2 - q;
            const F4 y = M0 * x + M1 * v1 + M2 * v2;
            L[i] = y[0]; R[i] = y[1];
        }
        s1[0] = p[0]; s1[1] = p[1]; s2[0] = q[0]; s2[1] = q[1];
        for (int c = 0; c < 2; ++c) { s1[c] = flush(s1[c]); s2[c] = flush(s2[c]); }
    }
};

// First-order shelf and its exact inverse: what the record amplifier adds, the playback amplifier takes away again.
struct Emphasis {
    float b0 = 1, b1 = 0, a1 = 0, z[2] = {}, y[2] = {}, u[2] = {}, v[2] = {};
    void set(float hz, float gain, float sr)                           // gain above hz, 1 below
    {
        const float w = std::tan(kPi * std::min(hz, 0.4f * sr) / sr);   // H = (1 + g s) / (1 + s), s normalised to w / gain^.5
        const float p = w * std::sqrt(gain), q = w / std::sqrt(gain);    // pole and zero, so the middle stays put
        const float d = 1.0f / (1.0f + p);
        b0 = (p / q) * (1.0f + q) * d; b1 = (p / q) * (q - 1.0f) * d; a1 = (p - 1.0f) * d;
    }
    void clear() { for (int c = 0; c < 2; ++c) z[c] = y[c] = u[c] = v[c] = 0; }
    inline float pre(int c, float x) { const float o = b0 * x + b1 * z[c] - a1 * y[c]; z[c] = x; y[c] = o; return o; }
    inline float de(int c, float x) { const float o = (x + a1 * u[c] - b1 * v[c]) / b0; u[c] = x; v[c] = o; return o; }
};

// Halfband resampler by two, linear phase; up and down together delay by kHbDelay samples.
constexpr int kHb = 6, kHbDelay = 2 * kHb - 1;
struct Halfband {
    float c[kHb], x[2][64] = {}, e[2][64] = {}, o[2][64] = {};
    Halfband()
    {
        float sum = 0;
        for (int k = 0; k < kHb; ++k)
        {
            const float t = (float)k + 0.5f, w = 0.5f + 0.5f * std::cos(kPi * t / ((float)kHb + 0.35f));
            c[k] = std::sin(kPi * t) / (kPi * t) * std::pow(w, 0.72f);
            sum += 2.0f * c[k];
        }
        for (float& q : c) q /= sum;
    }
    void clear() { std::memset(x, 0, sizeof x); std::memset(e, 0, sizeof e); std::memset(o, 0, sizeof o); }
    void fill(float v) { for (int c2 = 0; c2 < 2; ++c2) for (int i = 0; i < 64; ++i) e[c2][i] = o[c2][i] = v; }
    void up(int ch, const float* in, float* even, float* odd, int n)
    {
        float* h = x[ch];
        std::memcpy(h + 2 * kHb, in, sizeof(float) * (size_t)n);
        const float* p = h + kHb;                                       // p[i] = the input kHb samples ago
        for (int i = 0; i < n; ++i)
        {
            float s = 0;
            for (int k = 0; k < kHb; ++k) s += c[k] * (p[i - k] + p[i + 1 + k]);
            even[i] = p[i]; odd[i] = s;
        }
        std::memmove(h, h + n, sizeof(float) * 2 * kHb);
    }
    void down(int ch, const float* even, const float* odd, float* out, int n)
    {
        float *he = e[ch], *ho = o[ch];
        std::memcpy(he + 2 * kHb, even, sizeof(float) * (size_t)n);
        std::memcpy(ho + 2 * kHb, odd, sizeof(float) * (size_t)n);
        const float *pe = he + kHb + 1, *po = ho + kHb + 1;
        for (int i = 0; i < n; ++i)
        {
            float s = 0;
            for (int k = 0; k < kHb; ++k) s += c[k] * (po[i - 1 - k] + po[i + k]);
            out[i] = 0.5f * (pe[i] + s);
        }
        std::memmove(he, he + n, sizeof(float) * 2 * kHb);
        std::memmove(ho, ho + n, sizeof(float) * 2 * kHb);
    }
};

// ---- magnetic tape ---------------------------------------------------------------------------------------------------
// The tape remembers: magnetising it takes a push, and it lags behind on the way back. Four "play" operators (a pointer
// dragged along by a slot of some width) added together draw such a loop, with small loops inside it, and cost four
// min / max each. The bias current shakes the pointers loose: with too little of it the slots are wide (gritty, thin when
// quiet, bright), with too much they close, and the treble goes with them. After the loop comes the ceiling of the oxide.
struct TapeSet { float w0 = 0.8f, w[4] = {}, r[4] = {}, asym = 0, in = 1, out = 1; };

struct Oxide {
    float p[2][4] = {}, dx[2] = {}, dy[2] = {};
    void clear() { std::memset(p, 0, sizeof p); dx[0] = dx[1] = dy[0] = dy[1] = 0; }
    static void ceiling(float* x, int n)
    {
        for (int i = 0; i < n; ++i) { const float v = clampf(x[i], -3.0f, 3.0f), q = v * v; x[i] = v * (27.0f + q) / (27.0f + 9.0f * q); }
    }
    // even / odd: the two halves of the doubled sample rate
    void run(int c, const TapeSet& a, const TapeSet& b, float* even, float* odd, int n)
    {
        F4 q = { p[c][0], p[c][1], p[c][2], p[c][3] };
        const F4 r = { b.r[0], b.r[1], b.r[2], b.r[3] }, w = { b.w[0], b.w[1], b.w[2], b.w[3] };
        const float dt = 1.0f / (float)n;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float)(i + 1) * dt, g = lerpf(a.in, b.in, t), w0 = lerpf(a.w0, b.w0, t);
            float* const io[2] = { even + i, odd + i };
            for (float* s : io)
            {
                const float x = *s * g + b.asym;
                const F4 lo = all4(x) - r, hi = all4(x) + r;
                q = q < lo ? lo : q;
                q = q > hi ? hi : q;
                const F4 y = w * q;
                *s = w0 * x + ((y[0] + y[1]) + (y[2] + y[3]));
            }
        }
        for (int k = 0; k < 4; ++k) p[c][k] = q[k];
        ceiling(even, n); ceiling(odd, n);
        for (int i = 0; i < n; ++i) { const float g = lerpf(a.out, b.out, (float)(i + 1) * dt); even[i] *= g; odd[i] *= g; }
    }
    void rest(const TapeSet& s)                                        // as if nothing had been recorded for a while: no thump at the start
    {
        float y = s.w0 * s.asym;
        for (int k = 0; k < 4; ++k) { p[0][k] = p[1][k] = s.asym; y += s.w[k] * s.asym; }
        ceiling(&y, 1);
        dx[0] = dx[1] = y * s.out; dy[0] = dy[1] = 0;
    }
    void dc(int c, float* x, int n)
    {
        for (int i = 0; i < n; ++i) { const float o = x[i] - dx[c] + 0.9985f * dy[c]; dx[c] = x[i]; dy[c] = o; x[i] = o; }
        dy[c] = flush(dy[c]);
    }
};

// ---- the room: two diffusers and eight lines ---------------------------------------------------------------------------
class Room {
    static constexpr int kLine = 8192, kDiff = 1024;
    float rv[8][kLine], df[4][kDiff], rz[8] = {}, hz[8] = {}, size = 1;
    int w = 0;
    Wander wa[2];
    float mod[2] = {};
    Rng rng;
public:
    void clear() { std::memset(rv, 0, sizeof rv); std::memset(df, 0, sizeof df); std::memset(rz, 0, sizeof rz); std::memset(hz, 0, sizeof hz); w = 0; size = -1; }
    // adds amount * room of (L, R) to (outL, outR)
    void run(const float* L, const float* R, float* outL, float* outR, int n, float amount, float sizeTo, float tone, float wob, float sr)
    {
        static const float len[8] = { 0.0231f, 0.0277f, 0.0319f, 0.0367f, 0.0413f, 0.0479f, 0.0541f, 0.0607f };
        static const float dl[4] = { 0.0047f, 0.0113f, 0.0053f, 0.0101f };
        const float szTo = 0.45f + 1.25f * sizeTo, dt = (float)n / sr;
        if (size < 0) size = szTo;
        size += clampf(szTo - size, -0.02f * dt, 0.02f * dt);
        const float t60 = 0.3f * std::pow(38.0f, sizeTo);
        float d0[8], dd[8], g[8];
        const float m0 = mod[0], m1 = mod[1];
        mod[0] = wa[0].step(rng, 0.6f, dt) * (2.0f + 22.0f * wob); mod[1] = wa[1].step(rng, 0.47f, dt) * (2.0f + 22.0f * wob);
        for (int k = 0; k < 8; ++k)
        {
            const float base = len[k] * size * sr, a = (k & 1) ? m1 : m0, b = (k & 1) ? mod[1] : mod[0], s = (k & 2) ? -1.0f : 1.0f;
            d0[k] = clampf(base + s * a + 26.0f, 16.0f, (float)kLine - 40.0f);
            dd[k] = (clampf(base + s * b + 26.0f, 16.0f, (float)kLine - 40.0f) - d0[k]) / (float)n;
            g[k] = std::pow(10.0f, -3.0f * len[k] * size / t60);
        }
        const float lp = coefHz(700.0f + 9500.0f * tone * tone, sr), hp = coefHz(130.0f, sr);
        int q[4];
        for (int k = 0; k < 4; ++k) q[k] = std::min(kDiff - 1, (int)(dl[k] * sr));
        for (int i = 0; i < n; ++i)
        {
            float in[2] = { L[i] * 0.5f, R[i] * 0.5f };
            for (int k = 0; k < 4; ++k)
            {
                float& x = in[k >> 1];
                const float v = df[k][(w - q[k]) & (kDiff - 1)], y = v - 0.62f * x;
                df[k][w & (kDiff - 1)] = x + 0.62f * y + kTiny;
                x = y;
            }
            float y[8], sum = 0;
            for (int k = 0; k < 8; ++k)
            {
                const float d = d0[k] + dd[k] * (float)i;
                const int j = (int)d;
                const float f = d - (float)j, a = rv[k][(w - j) & (kLine - 1)], b = rv[k][(w - j - 1) & (kLine - 1)];
                rz[k] += (a + (b - a) * f - rz[k]) * lp;
                hz[k] += (rz[k] - hz[k]) * hp;
                y[k] = (rz[k] - hz[k]) * g[k];
                sum += y[k];
            }
            sum *= 0.25f;
            for (int k = 0; k < 8; ++k) rv[k][w & (kLine - 1)] = kTiny + y[k] - sum + in[k & 1] * ((k & 2) ? -1.0f : 1.0f);
            const float a = y[0] - y[2] + y[4] - y[6], b = y[1] - y[3] + y[5] - y[7];
            outL[i] += amount * (0.8f * a + 0.6f * (y[1] + y[3] - y[5] - y[7]));
            outR[i] += amount * (0.8f * b + 0.6f * (y[0] + y[2] - y[4] - y[6]));
            ++w;
        }
        for (int k = 0; k < 8; ++k) { rz[k] = flush(rz[k]); hz[k] = flush(hz[k]); }
    }
};

}  // namespace rw
