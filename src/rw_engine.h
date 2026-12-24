// rw_engine.h - the sound of Rewindz. SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
//
// Signal flow, per chunk of at most 32 samples, two channels:
//
//   input -> auto level -> (Bent: overmodulation) -> record emphasis -> oxide (hysteresis + ceiling, twice the sample rate) -> emphasis undone
//         -> + Layers (the tape as it was one length ago) -> TAPE (a ring of about eleven seconds)
//   TAPE  -> play head, moved by the transport and shaken by wow, flutter, scrape, melt, sag, chew, tear
//         -> + second deck, + ghost and side B from elsewhere on the tape
//         -> dropouts, magnet, tracking -> + hiss, hum, crackle, snow, buzz, mechanics
//         -> the machine's response (low end, head bump, mids, azimuth, treble) -> noise reduction -> copies -> converter -> speaker
//         -> tape echo -> room -> low cut, width -> level keeper -> soft stop -> mix with the dry sound -> output
//
// The dry sound is delayed as much as the play head normally is, so Mix does not comb when the tape runs true.
// Nothing here allocates, locks or calls the host. Randomness is seeded in restart(), so a render repeats exactly.

#pragma once

#include "rw_dsp.h"
#include "rw_params.h"
#include "rw_transport.h"

#include <atomic>

namespace rw {

struct Machine {                       // order = MACHINES in tools/panel.py
    float hp, lp, q;                   // Hz, Hz, resonance of the treble corner (1 = flat)
    float bumpHz, bumpDb, midHz, midDb, midQ;
    float sat, asym, emph;             // dB of extra drive, unevenness, treble pre-emphasis (gain)
    float hiss, wow, flut, hum, buzz, mech, width, agc, pcm, trim;
};

inline const Machine* machines()
{
    static const Machine m[kMachines] = {
        //  hp    lp     q     bump        mid              sat  asym  emph  hiss  wow  flut  hum  buzz mech width agc  pcm  trim
        {  28, 19000, 1.00f,  62, 1.6f, 1800, 0.0f, 0.7f, 0.0f, .02f, 1.5f, -70, .35f, .35f, .00f, 0.0f, .2f, 1.0f, .00f, .00f, 0 },   // Studio Reel
        {  35, 15000, 1.05f,  78, 2.6f, 2400, 0.8f, 0.7f, 1.0f, .04f, 1.9f, -61, .75f, .70f, .06f, 0.0f, .5f, 0.9f, .00f, .00f, 0 },   // Home Reel
        {  32, 15500, 1.10f,  70, 2.0f, 3200, 1.0f, 0.7f, 1.0f, .03f, 2.4f, -61, .55f, .60f, .00f, 0.0f, .3f, 0.9f, .00f, .00f, 0 },   // Chrome Deck
        {  38, 12500, 1.15f,  84, 3.0f, 1500, 1.0f, 0.6f, 2.0f, .06f, 2.7f, -55, .80f, .80f, .00f, 0.0f, .4f, 0.8f, .00f, .00f, 0 },   // Ferric Deck
        {  45, 13500, 1.15f,  95, 3.0f, 2200, 2.2f, 0.7f, 3.5f, .08f, 2.8f, -54, .90f, .90f, .05f, 0.0f, .4f, 0.9f, .00f, .00f, 0 },   // Four Track
        {  95,  9500, 1.30f, 145, 5.0f, 2800, 4.0f, 0.8f, 5.0f, .14f, 2.6f, -51, 1.0f, 1.1f, .10f, 0.0f, .6f, 0.7f, .15f, .00f, 1.0f },   // Boombox
        {  70, 10500, 1.20f, 110, 2.0f, 3500, 3.0f, 0.8f, 3.0f, .08f, 2.7f, -51, 1.1f, 1.6f, .00f, 0.0f, .8f, 0.8f, .00f, .00f, 0.8f },   // Pocket Player
        {  50,  8500, 1.15f,  82, 4.5f,  900, 1.5f, 0.6f, 4.0f, .10f, 2.4f, -50, 1.3f, 1.2f, .12f, 0.0f, .9f, 0.7f, .00f, .00f, 0 },   // Eight Track
        { 320,  3600, 1.60f, 380, 2.0f, 2100, 6.0f, 1.0f, 8.0f, .20f, 2.0f, -45, 1.5f, 1.6f, .05f, 0.0f, 1.2f, 0.0f, .60f, .00f, 3.5f },  // Micro Recorder
        { 300,  3000, 1.50f, 420, 3.0f, 1300, 7.0f, 0.9f, 9.0f, .22f, 1.8f, -46, 1.3f, 1.3f, .30f, 0.0f, 1.2f, 0.0f, .50f, .00f, 2.5f },  // Answer Phone
        {  22, 18500, 1.00f,  50, 0.6f, 3000, 0.0f, 0.7f, 0.5f, .02f, 2.6f, -72, .12f, .10f, .05f, 0.5f, .3f, 1.0f, .00f, .00f, 0 },   // VHS Hi-Fi
        {  60,  9800, 1.25f, 105, 3.0f, 2600, 2.0f, 0.7f, 3.0f, .10f, 2.4f, -50, 1.0f, 1.0f, .12f, .25f, .5f, 0.0f, .15f, .00f, 0 },   // VHS SP
        {  80,  7000, 1.30f, 125, 3.0f, 2200, 2.5f, 0.7f, 3.5f, .12f, 2.3f, -47, 1.2f, 1.3f, .15f, .30f, .5f, 0.0f, .20f, .00f, 1.0f },   // VHS LP
        { 105,  5000, 1.40f, 150, 3.5f, 1800, 3.5f, 0.7f, 4.5f, .14f, 2.1f, -43, 1.5f, 1.7f, .18f, .35f, .6f, 0.0f, .25f, .00f, 1.5f },   // VHS EP
        { 150,  8500, 1.30f, 190, 1.0f, 3600, 6.0f, 0.9f, 5.0f, .14f, 2.2f, -46, 1.0f, 1.2f, .05f, .30f, 1.0f, 0.2f, .80f, .00f, 2.5f },  // Camcorder
        {  40, 13000, 1.10f,  60, 0.5f, 3000, 1.0f, 0.7f, 2.0f, .05f, 1.6f, -58, .20f, .25f, .00f, .20f, .5f, 1.0f, .20f, .13f, 0 },   // 8 mm PCM
        { 220,  4200, 1.70f, 260, 2.0f, 1700, 6.0f, 1.0f, 10.f, .25f, 1.9f, -42, 1.8f, 2.0f, .10f, .30f, 1.3f, 0.0f, .60f, .12f, 2.5f },  // Toy Camera
        { 110,  5600, 1.30f, 160, 3.0f, 1400, 4.0f, 0.7f, 6.0f, .18f, 1.8f, -44, 1.5f, 2.0f, .40f, .00f, 1.6f, 0.0f, .00f, .00f, 1.5f },  // Projector
    };
    return m;
}
constexpr int kMachineFloats = (int)(sizeof(Machine) / sizeof(float));

struct Stock { float lp, sat, bias, hiss, drops, scrape, emph; };
inline const Stock& stock(int i)
{
    static const Stock s[kStocks] = {
        { 1.00f, 0.0f, 0.00f, 0.0f, 1.0f, 1.0f, 1.00f },      // Ferric
        { 1.10f, 0.5f, 0.10f, -4.f, 0.8f, 0.8f, 0.80f },      // Chrome
        { 1.22f, -3.f, 0.05f, -3.f, 0.5f, 0.7f, 0.72f },      // Metal
        { 0.78f, 2.5f, -.35f, 5.0f, 2.0f, 1.8f, 1.15f },      // Bargain
        { 0.60f, 1.5f, 0.25f, 3.0f, 3.2f, 4.0f, 1.10f },      // Baked
    };
    return s[i];
}

struct Speaker { float hp, lp, f1, d1, q1, f2, d2, q2, sat, trim; };
inline const Speaker& speaker(int i)
{
    static const Speaker s[kSpeakers] = {
        {   20, 19000,  500, 0.0f, 1.0f, 2000, 0.0f, 1.0f, 1.0f, 0 },
        {  140,  7500,  260, 4.0f, 1.1f, 2700, 5.0f, 1.2f, 1.4f, 1.5f },     // TV Set
        {  520,  5200, 1500, 7.0f, 1.8f, 3600, 6.0f, 2.0f, 2.2f, 1.6f },     // Viewfinder
        {   90,  9500,  150, 6.0f, 1.0f, 3300, 4.0f, 1.1f, 1.6f, 0 },     // Boombox
        {   75,  5200,  115, 7.0f, 1.4f,  950, -5.f, 0.8f, 1.2f, 0 },     // Car Door
        {  330,  3300,  800, 3.0f, 1.0f, 2000, 6.0f, 1.3f, 2.4f, 3.0f },     // Telephone
        {  420,  4300, 1150, 9.0f, 2.2f, 2900, 4.0f, 2.2f, 3.0f, 1.8f },     // Baby Phone
        {   45,   850,  130, 4.0f, 1.0f,  420, -2.f, 0.9f, 1.0f, 0 },     // Next Room
    };
    return s[i];
}

// Everything the engine remembers, apart from the long buffers: restart() replaces it as a whole.
struct EngineState {
    // A filter that recalculates itself only when it has to.
    struct Tuned {
        Svf f;
        float a = -1, b = -1, c = -999;
        bool moved(float x, float y, float z)
        {
            if (std::fabs(x - a) <= 0.0008f * a && std::fabs(y - b) <= 0.002f && std::fabs(z - c) <= 0.004f) return false;
            a = x; b = y; c = z; return true;
        }
        void low(float hz, float q, float sr) { if (moved(hz, q, 0)) f.low(hz, q, sr); }
        void high(float hz, float q, float sr) { if (moved(hz, q, 0)) f.high(hz, q, sr); }
        void band(float hz, float q, float sr) { if (moved(hz, q, 0)) f.band(hz, q, sr); }
        void bell(float hz, float q, float db, float sr) { if (moved(hz, q, db)) f.bell(hz, q, db, sr); }
        void shelf(float hz, float db, float sr) { if (moved(hz, 0, db)) f.highShelf(hz, db, sr); }
    };

    bool snap = true;                  // the next chunk jumps to its settings instead of gliding
    float v[Count] = {};               // the settings, gliding
    int cleanAt = 0;                   // how much of the old tape has been wiped
    Machine mc = machines()[11];
    Oxide oxide;
    TapeSet ts;
    Emphasis emph;
    Rng rng{ 0x2545F491u }, bentRng{ 0x1234567u };
    Tuned fHp, fBump, fMid, fLp1, fLp2, fTone, fGhost, fSide, fAa, fAa2, sHp, sLp, s1, s2, fCut, fNoise, fMech, fEchoLo, fEchoHi, fSnow;
    int dryW = 0, echoW = 0, combW = 0;
    float env = 0, slow = 0, mean = 0, gate = 0, hold = 0, agcGain = 1, keep = 1, inPow = 0, wetPow = 0;
    float wowPh = 0.13f, flPh[4] = {}, sidePh = 0.4f, field = 0, humPh = 0, magPh = 0, sweepPh = 0;
    int64_t fieldNo = 0;
    Wander wn[14];
    float modNow[4] = {};              // L, R of the main head; L, R of the second deck
    float dropLp[2] = {}, dropLeft = 0, dropLen = 1, dropAmt = 0, dropSide = 0, dropNow[2] = {};
    float chewLeft = 0, chewNow = 0, meltNow = 0, sagNow = 0, sagV = 0, servoX = 0, servoV = 0, fall = 0, fallTo = 0, magNow = 0;
    float azOld[2] = {}, nrLp[2] = {}, nrEnv[2] = {}, held[2] = {}, pcmPrev[2] = {}, pcmOut[2] = {}, pcmPh = 0, copyDc[2] = {}, copyG = 1, scLp[2] = {};
    float crk = 0, crkBp = 0, knock = 0, knockPh = 0, whirr = 0, buzzV = 0, echoTime = -1, trackPos = 0.5f, trackAmp = 0;
    double side = 0, shuffleA = 0, shuffleB = 0;
    float shuffleX = 1, headGain = 1, powerX = -1, gainNow = 1, peakL = 0, peakR = 0, bufLoud = 1;
    double reelPos = 0, beatFree = 0;

    float scrapeA = 0, scrapeB = 0, widthX = 1;
    bool roomOn = false;
    float chewLag = 0, servoBase = 0;
    bool twiceOn = false;
    double shuffleTo = 0;
    int bentField = 0;
    bool ghostOn = false, sideOn = false;
    bool dropLpOn = false;
    float bar[kChunk] = {}, trackNoise = 0, fallLp = 0, fallHp = 0;
    float lastOpen[4] = {}, grain = 0, fieldPrev = 0, crackPan = 0, knockT = 1;
    int grainLeft = 0;
    bool mechOn = false;
    float azBuf[8] = {}, azD = 0;
    int azW = 0;
    float leakLp = 0;
    int spkNow = 0;
    float spkX = 1;
    float echoMod = 60;
};

class Engine : private EngineState {
public:
    // for the screen
    std::atomic<float> meterL{ 0 }, meterR{ 0 }, reel{ 0 }, seconds{ 0 };
    std::atomic<int> moveNow{ 0 }, stepNow{ 0 };

    void prepare(float sampleRate)
    {
        sr = clampf(sampleRate, 8000.0f, 192000.0f);
        restart();
    }

    // Cheap enough for the audio thread: the long buffers are wiped a little at a time afterwards (clean()).
    void restart()
    {
        static_cast<EngineState&>(*this) = EngineState();
        hb.clear(); hbDown.clear();
        std::memset(dry, 0, sizeof dry); std::memset(combBuf, 0, sizeof combBuf);
        deck.w = 0; deck.base = 64; deck.beat = 0; deck.restart();
        room.clear();
    }

    Engine() { std::memset(deck.tape, 0, sizeof deck.tape); std::memset(echoBuf, 0, sizeof echoBuf); restart(); }

    void set(const float* plain) { std::memcpy(want, plain, sizeof want); }

    // bpm > 0 always; song: the MPC plays and says where it is
    void process(const float* inL, const float* inR, float* outL, float* outR, int n, double bpm, bool song, double ppq)
    {
        tempo = clampd(bpm, 20.0, 400.0);
        if (song) { if (std::fabs(deck.beat - ppq) > 0.002) deck.beat = ppq; }
        for (int at = 0; at < n;)
        {
            const int m = std::min(kChunk, n - at);
            chunk(inL + at, inR + at, outL + at, outR + at, m);
            at += m;
        }
        meterL.store(peakL, std::memory_order_relaxed); meterR.store(peakR, std::memory_order_relaxed);
        reel.store((float)reelPos, std::memory_order_relaxed);
        seconds.store((float)(deck.beat * 60.0 / tempo), std::memory_order_relaxed);
        moveNow.store((int)deck.move, std::memory_order_relaxed);
        stepNow.store(deck.step + 1, std::memory_order_relaxed);
    }

    Transport deck;

private:
    static constexpr int kDry = 4096, kEcho = 1 << 17, kComb = 2048;
    float sr = 48000;
    double tempo = 120;
    float want[Count] = {};
    Halfband hb, hbDown;
    Room room;
    float dry[2 * kDry], echoBuf[2 * kEcho], combBuf[2 * kComb];

    int pick(int p) const { return (int)std::lround(want[p]); }
    float pc(int p) const { return v[p] * 0.01f; }
    static double cycleBeats(int i) { static const double b[6] = { 0.25, 0.5, 1, 2, 4, 8 }; return b[i]; }

    // Wipes what an earlier song left on the tape, newest first. Until it is done nothing looks far back.
    bool clean()
    {
        if (cleanAt >= Transport::kSize) return true;
        constexpr int kPart = 4096;
        for (int k = 0; k < kPart; ++k)
        {
            const int j = Transport::kSize - 1 - cleanAt - k;
            if (j > (int)deck.w) deck.tape[2 * j] = deck.tape[2 * j + 1] = 0;
        }
        for (int k = 0; k < kPart / 4; ++k)
        {
            const int j = kEcho - 1 - cleanAt / 4 - k;
            if (j > (int)deck.w) echoBuf[2 * j] = echoBuf[2 * j + 1] = 0;
        }
        cleanAt += kPart;
        return cleanAt >= Transport::kSize;
    }

    // the values that move from chunk to chunk
    void glide(int n)
    {
        const float a = snap ? 1.0f : 1.0f - std::exp(-(float)n / (0.018f * sr));
        for (int i = 0; i < kLive0; ++i) v[i] += (want[i] - v[i]) * a;
        const float* to = reinterpret_cast<const float*>(&machines()[pick(kmachine)]);
        float* m = reinterpret_cast<float*>(&mc);
        const float b = snap ? 1.0f : 1.0f - std::exp(-(float)n / (0.03f * sr));
        for (int i = 0; i < kMachineFloats; ++i) m[i] += (to[i] - m[i]) * b;
    }

    // one head reads the tape: lag d0 at the first sample, d1 after the last, shaken by mod[c]
    void read(double d0, double d1, const float* const mod[2], float out[2][kChunk], int n) const
    {
        const double fl = std::floor(d0);
        const int64_t at = deck.w - (int64_t)fl;
        const float f0 = (float)(d0 - fl) + 8192.0f, slope = (float)((d1 - d0) / n);
        const int step = std::fabs(slope - 1.0f) > 1.3f ? (std::fabs(slope - 1.0f) > 2.6f ? 4 : 2) : 1;      // winding: average over the gap
        const float gap = (slope - 1.0f) / (float)step, share = 1.0f / (float)step;
        const float* t = deck.tape;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                float sum = 0;
                for (int s = 0; s < step; ++s)
                {
                    const float r = f0 + slope * (float)i + mod[c][i] + gap * (float)s;
                    const int k = (int)r;
                    const float f = r - (float)k;
                    const int j = (int)((at + i - k + 8192) & Transport::kMask);
                    const float a = t[2 * ((j + 1) & Transport::kMask) + c], b = t[2 * j + c], d = t[2 * ((j - 1) & Transport::kMask) + c], e = t[2 * ((j - 2) & Transport::kMask) + c];
                    const float c1 = 0.5f * (d - a), c2 = a - 2.5f * b + 2.0f * d - 0.5f * e, c3 = 0.5f * (e - a) + 1.5f * (b - d);
                    sum += ((c3 * f + c2) * f + c1) * f + b;
                }
                out[c][i] = sum * share;
            }
    }
    float glance(double lag, int c) const                                  // a cheap look somewhere else on the tape
    {
        const double fl = std::floor(lag);
        const float f = (float)(lag - fl);
        const int64_t k = deck.w - (int64_t)fl;
        return lerpf(deck.tape[2 * (int)(k & Transport::kMask) + c], deck.tape[2 * (int)((k - 1) & Transport::kMask) + c], f);
    }

    void chunk(const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        const float dt = (float)n / sr, inv = 1.0f / (float)n;
        const bool wiped = clean();
        glide(n);
        const bool bend = pick(kb_bend) != 0;
        const float wear = pc(kwear), worn = std::min(wear, 1.0f), copies = v[kcopies] - 1.0f;
        const Stock& st = stock(pick(kstock));

        // ---- listening to the input ------------------------------------------------------------------------------------
        float peak = 0, pw = 0;
        float x[2][kChunk];
        for (int i = 0; i < n; ++i)
        {
            const float l = std::isfinite(inL[i]) ? clampf(inL[i], -8.0f, 8.0f) : 0.0f, r = std::isfinite(inR[i]) ? clampf(inR[i], -8.0f, 8.0f) : 0.0f;
            x[0][i] = l; x[1][i] = r;
            peak = std::max(peak, std::max(std::fabs(l), std::fabs(r)));
            pw += l * l + r * r;
            dry[2 * dryW] = l; dry[2 * dryW + 1] = r;
            dryW = (dryW + 1) & (kDry - 1);
        }
        env += (peak - env) * (peak > env ? coefMs(2.0f, sr, (float)n) : coefMs(110.0f, sr, (float)n));
        slow += (peak - slow) * coefMs(peak > slow ? 30.0f : 900.0f, sr, (float)n);
        const float loudIn = pw * inv;                                     // power, both sides together
        const bool playing = peak > 0.0009f;
        if (playing) hold = 0.45f; else hold = std::max(0.0f, hold - dt);
        gate += ((hold > 0 ? 1.0f : 0.0f) - gate) * coefMs(hold > 0 ? 6.0f : 380.0f, sr, (float)n);
        const int when = pick(kwhen);
        const float open = when == 2 ? 1.0f : when == 0 ? gate : 1.0f - 0.94f * smooth01(slow * 9.0f);

        // ---- auto level: the little recorder that rides its own volume ---------------------------------------------------
        const float agc = clampf(pc(kagc) + mc.agc * worn, 0.0f, 1.0f);
        if (playing) mean += (env - mean) * coefMs(env > mean ? 500.0f : 3000.0f, sr, (float)n);
        const float agcTo = agc > 0.001f ? clampf(std::pow((mean + 0.004f) / (env + 0.004f), agc), 0.18f, 7.0f) : 1.0f;
        const float ag0 = agcGain;
        agcGain += (agcTo - agcGain) * coefMs(agcTo < agcGain ? 5.0f : 240.0f, sr, (float)n);
        if (std::fabs(ag0 - 1.0f) > 1e-5f || std::fabs(agcGain - 1.0f) > 1e-5f)
            for (int i = 0; i < n; ++i) { const float g = lerpf(ag0, agcGain, (float)(i + 1) * inv); x[0][i] *= g; x[1][i] *= g; }
        else agcGain = 1.0f;

        if (bend && v[kb_over] > 0.05f)                                    // Bent: the FM carrier is pushed past its channel and folds back
        {
            const float o = pc(kb_over), g = 1.0f + 13.0f * o * o + 2.0f * o, back = 1.0f / (1.0f + 1.7f * o);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i)
                {
                    float y = x[c][i] * g + 1.0f;
                    y = y - 4.0f * std::floor(y * 0.25f);
                    y = (y > 2.0f ? 4.0f - y : y) - 1.0f;
                    x[c][i] = lerpf(x[c][i], y * back, std::min(1.0f, o * 4.0f));
                }
        }

        // ---- record: emphasis, oxide, emphasis undone ---------------------------------------------------------------------
        {
            const float bias = clampf(pc(kbias) + st.bias * worn, -1.0f, 1.0f), under = std::max(0.0f, -bias), over = std::max(0.0f, bias);
            const TapeSet was = ts;
            const float g = dbGain(v[kdrive] + (mc.sat + st.sat) * lerpf(0.35f, 1.0f, worn) + copies * 0.7f + 2.0f * over);
            const float wide = 0.45f + 2.1f * under - 0.25f * over, much = 0.30f + 0.52f * under - 0.20f * over;
            static const float r[4] = { 0.03f, 0.09f, 0.20f, 0.42f }, w[4] = { 0.34f, 0.28f, 0.22f, 0.16f };
            ts.w0 = 1.0f - much;
            for (int k = 0; k < 4; ++k) { ts.r[k] = r[k] * wide; ts.w[k] = w[k] * much; }
            ts.asym = mc.asym * (0.5f + 0.5f * worn);
            ts.in = g;
            const float ref = 0.26f;                                       // a sound this loud keeps its level
            ts.out = ref / softTanh(ref * g * (1.0f - 0.22f * much));
            const TapeSet& from = snap ? ts : was;
            if (snap) { oxide.rest(ts); hbDown.fill(oxide.dx[0]); }
            const float eg = 1.0f + (mc.emph * st.emph - 1.0f) * (1.0f - 0.45f * over + 0.3f * under);
            emph.set(3300.0f, clampf(eg, 1.0f, 4.0f), sr);
            float even[kChunk], odd[kChunk];
            for (int c = 0; c < 2; ++c)
            {
                for (int i = 0; i < n; ++i) x[c][i] = emph.pre(c, x[c][i]);
                hb.up(c, x[c], even, odd, n);
                oxide.run(c, from, ts, even, odd, n);
                hbDown.down(c, even, odd, x[c], n);
                oxide.dc(c, x[c], n);
                for (int i = 0; i < n; ++i) x[c][i] = emph.de(c, x[c][i]);
            }
        }

        // ---- onto the tape, over what is left of the last layer ------------------------------------------------------------------
        {
            const float lay = v[klayers] * 0.01f;
            float* t = deck.tape;
            if (lay > 0.002f && wiped)
            {
                static const double beats[5] = { 1, 2, 4, 8, 16 };
                double len = beats[pick(klayerlen)] * 60.0 / tempo * sr;
                while (len > Transport::kMaxLag) len *= 0.5;
                const int back = (int)len;
                const float lp = coefHz(6500.0f, sr);
                for (int i = 0; i < n; ++i)
                {
                    const int j = (int)((deck.w + i) & Transport::kMask), o = (int)((deck.w + i - back) & Transport::kMask);
                    for (int c = 0; c < 2; ++c)
                    {
                        scLp[c] += (t[2 * o + c] - scLp[c]) * lp;
                        const float y = scLp[c] * lay;
                        const float s = x[c][i] + y;                       // two layers share the same oxide
                        t[2 * j + c] = std::fabs(s) > 0.7f ? std::copysign(0.7f + 0.45f * softTanh((std::fabs(s) - 0.7f) / 0.45f), s) : s;
                    }
                }
            }
            else
                for (int i = 0; i < n; ++i) { const int j = (int)((deck.w + i) & Transport::kMask); t[2 * j] = x[0][i]; t[2 * j + 1] = x[1][i]; }
        }

        // ---- the motor --------------------------------------------------------------------------------------------------------------
        MoveSet ms;
        moves(ms);
        const float twice = pc(kdouble);
        float mod0[4], amp;
        std::memcpy(mod0, modNow, sizeof mod0);
        motor(dt, wear, copies, twice, amp);
        if (snap) std::memcpy(mod0, modNow, sizeof mod0);
        {
            const double to = 14.0 + amp;                                  // where the head has to stand so that it never runs out of tape
            const double d = snap ? to - deck.base : clampd(to - deck.base, -0.004 * n, 0.004 * n);
            deck.base += d; deck.lag += d;
        }
        const float loud0 = bufLoud;
        const Transport::Path p = deck.advance(ms, sr, tempo, n);
        bufLoud = deck.loudness();
        reelPos += (double)deck.speed * dt * 9.0;
        if (reelPos > 4800.0) reelPos -= 4800.0; else if (reelPos < 0.0) reelPos += 4800.0;

        // how far each head is from where it should be, sample by sample
        float m[4][kChunk];
        const float scr = (0.05f + 1.1f * pc(kscrape) * pc(kscrape) * st.scrape) * wear * (pc(kscrape) > 0.001f ? 1.0f : 0.0f) * sr / 48000.0f;
        const float sLp1 = coefHz(420.0f, sr), sHp1 = coefHz(45.0f, sr);
        const float tear = pc(ktear) * sr * 0.0016f * (0.55f + 0.45f * wn[9].a);
        const float fieldHz = pick(kmains) ? 50.0f : 59.94f, fInc = fieldHz / sr;
        float fieldAt[kChunk];
        for (int i = 0; i < n; ++i)
        {
            const float t = (float)(i + 1) * inv;
            field += fInc;
            if (field >= 1.0f) { field -= 1.0f; ++fieldNo; newField(); }
            fieldAt[i] = field;
            scrapeA += (rng.bi() - scrapeA) * sLp1; scrapeB += (scrapeA - scrapeB) * sHp1;
            float add = (scrapeA - scrapeB) * scr * 9.0f;
            if (tear > 0.001f) { const float q = 1.0f - field; add += tear * q * q * q * q * smooth01(field * 40.0f); }
            for (int c = 0; c < 4; ++c) m[c][i] = lerpf(mod0[c], modNow[c], t) + add;
        }

        // ---- the play head ----------------------------------------------------------------------------------------------------------------
        float y[2][kChunk], z[2][kChunk];
        const float* const main[2] = { m[0], m[1] };
        read(p.a0, p.a1, main, y, n);
        if (p.fade0 > 0 || p.fade1 > 0)
        {
            read(p.b0, p.b1, main, z, n);
            for (int i = 0; i < n; ++i)
            {
                const float g = smooth01(lerpf(p.fade0, p.fade1, (float)i * inv));
                for (int c = 0; c < 2; ++c) y[c][i] = lerpf(y[c][i], z[c][i], g);
            }
        }
        if (bend) shuffle(p, main, y, n);
        if (loud0 < 0.9999f || bufLoud < 0.9999f)
            for (int i = 0; i < n; ++i) { const float g = lerpf(loud0, bufLoud, (float)(i + 1) * inv); y[0][i] *= g; y[1][i] *= g; }

        if (twice > 0.002f)                                                // the second deck, a moment away and never quite in step
        {
            const float* const second[2] = { m[2], m[3] };
            const float g = twice, norm = 1.0f / std::sqrt(1.0f + 0.9f * g * g);
            read(p.a0, p.a1, second, z, n);
            if (p.fade0 > 0 || p.fade1 > 0)
            {
                float q[2][kChunk];
                read(p.b0, p.b1, second, q, n);
                for (int i = 0; i < n; ++i) { const float f = smooth01(lerpf(p.fade0, p.fade1, (float)i * inv)); z[0][i] = lerpf(z[0][i], q[0][i], f); z[1][i] = lerpf(z[1][i], q[1][i], f); }
            }
            for (int i = 0; i < n; ++i) { const float s = lerpf(loud0, bufLoud, (float)(i + 1) * inv) * g; y[0][i] = (y[0][i] + s * z[0][i]) * norm; y[1][i] = (y[1][i] + s * z[1][i]) * norm; }
        }
        if (wiped) elsewhere(y, n);
        damage(y, n, dt, wear, st, fieldAt, fieldHz, bend);
        noises(y, n, dt, wear, copies, st, open, fieldAt);
        deck.w += n;

        // ---- the machine ----------------------------------------------------------------------------------------------------------------------
        {
            const float speedLp = clampf((float)std::fabs(deck.speed), 0.25f, 1.6f);
            float lp = mc.lp * st.lp;
            lp = wear < 1.0f ? lerpf(std::min(20000.0f, lp * 1.9f), lp, wear) : lp * (1.0f - 0.42f * (wear - 1.0f));
            lp /= 1.0f + 0.13f * copies * worn;
            lp *= std::exp2(0.55f * pc(ktone));
            lp = clampf(lp * (0.75f + 0.25f * speedLp), 400.0f, std::min(20500.0f, 0.45f * sr));
            const float hp = clampf(mc.hp * (0.35f + 0.65f * worn) * (1.0f + 0.06f * copies), 14.0f, 900.0f);
            const float q = 1.0f + (mc.q - 1.0f) * worn + 0.045f * copies;
            fHp.high(hp, 0.72f, sr); fHp.f.run(y[0], y[1], n);
            fBump.bell(mc.bumpHz, 0.95f, (mc.bumpDb * lerpf(0.5f, 1.0f, worn) + 0.35f * copies) * v[kbump] * 0.01f, sr); fBump.f.run(y[0], y[1], n);
            fMid.bell(mc.midHz, mc.midQ, mc.midDb * std::min(wear, 1.35f) + 0.55f * copies, sr); fMid.f.run(y[0], y[1], n);
            if (std::fabs(v[ktone]) > 0.2f)
            {
                const float db = 8.5f * pc(ktone);
                fTone.shelf(1100.0f, db, sr); fTone.f.run(y[0], y[1], n);
                const float g = dbGain(-0.45f * db);
                for (int i = 0; i < n; ++i) { y[0][i] *= g; y[1][i] *= g; }
            }
            fLp1.low(lp, 0.541f * std::sqrt(q), sr); fLp1.f.run(y[0], y[1], n);
            fLp2.low(lp, 1.307f * q * 0.92f, sr); fLp2.f.run(y[0], y[1], n);
            azimuth(y, n, worn, dt);
            nr(y, n);
            if (copies > 0.01f)                                            // each dub adds its own round of squash
            {
                const float g = 1.0f + 0.22f * copies, back = 0.3f / softTanh(0.3f * g);
                for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) y[c][i] = softTanh(y[c][i] * g + 0.02f * copies) * back;
                for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) { copyDc[c] += (y[c][i] - copyDc[c]) * 0.0012f; y[c][i] -= copyDc[c]; }
            }
            const float pcm = clampf(pc(kpcm) + mc.pcm * worn, 0.0f, 1.0f);
            if (pcm > 0.004f) converter(y, n, pcm);
        }
        if (bend) wires(y, n, fieldAt);
        box(y, n);
        const float mt = dbGain(mc.trim);
        for (int i = 0; i < n; ++i) { y[0][i] *= mt; y[1][i] *= mt; }

        // ---- space ----------------------------------------------------------------------------------------------------------------------------------
        if (wiped) echo(y, n, dt);
        if (v[kroom] > 0.05f || roomOn)
        {
            roomOn = v[kroom] > 0.05f;
            const float a = pc(kroom);
            float dl[kChunk], dr[kChunk];
            std::memcpy(dl, y[0], sizeof(float) * (size_t)n); std::memcpy(dr, y[1], sizeof(float) * (size_t)n);
            const float direct = 1.0f - 0.45f * a * a;
            for (int i = 0; i < n; ++i) { y[0][i] *= direct; y[1][i] *= direct; }
            room.run(dl, dr, y[0], y[1], n, 1.25f * a, pc(krsize), pc(krtone), pc(krwobble), sr);
        }

        // ---- output ---------------------------------------------------------------------------------------------------------------------------------
        if (v[klowcut] > 0.3f) { fCut.high(20.0f * std::pow(45.0f, pc(klowcut)), 0.72f, sr); fCut.f.run(y[0], y[1], n); }
        const int sm = pick(kstereo);
        float wd = v[kwidth] * 0.01f;
        if (sm == 1) wd *= lerpf(1.0f, mc.width, worn); else if (sm == 2) wd = 0;
        widthX = snap ? wd : widthX + (wd - widthX) * coefMs(15.0f, sr, (float)n);
        if (std::fabs(widthX - 1.0f) > 1e-4f)
        {
            const float sg = widthX, mg = widthX > 1.0f ? 1.0f / std::sqrt(0.5f + 0.5f * widthX) : 1.0f;
            for (int i = 0; i < n; ++i) { const float a = 0.5f * (y[0][i] + y[1][i]) * mg, b = 0.5f * (y[0][i] - y[1][i]) * sg * mg; y[0][i] = a + b; y[1][i] = a - b; }
        }
        // the level keeper: turns the wet sound down when it is louder than what came in, slowly; never up
        {
            float pq = 0;
            for (int i = 0; i < n; ++i) pq += y[0][i] * y[0][i] + y[1][i] * y[1][i];
            const float k = coefMs(300.0f, sr, (float)n);
            if (playing) { inPow += (loudIn - inPow) * k; wetPow += (pq * inv - wetPow) * k; }
            const float ratio = wetPow > 1e-9f ? std::sqrt((inPow * 1.06f + 1e-9f) / wetPow) : 1.0f;
            const float to = clampf(ratio, 0.12f, 1.0f), k0 = keep;
            if (playing) keep += (to - keep) * coefMs(to < keep ? 60.0f : 400.0f, sr, (float)n);
            for (int i = 0; i < n; ++i) { const float g = lerpf(k0, keep, (float)(i + 1) * inv); y[0][i] *= g; y[1][i] *= g; }
        }
        const float mix = pc(kmix), g0 = gainNow, pw0 = powerX < 0 ? (float)pick(kpower) : powerX;
        gainNow = dbGain(v[koutput]);
        const float gs = snap ? gainNow : g0;
        powerX = clampf(pw0 + (pick(kpower) ? 1.0f : -1.0f) * dt / 0.010f, 0.0f, 1.0f);
        const int back = (int)std::lround(deck.base) + kHbDelay;
        float pl = 0, pr = 0;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float)(i + 1) * inv, g = lerpf(gs, gainNow, t);
            const int j = (dryW - n + i - back) & (kDry - 1);
            float l = (dry[2 * j] * (1.0f - mix) + stopAt(y[0][i]) * mix) * g, r = (dry[2 * j + 1] * (1.0f - mix) + stopAt(y[1][i]) * mix) * g;
            if (powerX < 1.0f || pw0 < 1.0f)
            {
                const float e = lerpf(pw0, powerX, t);
                if (e <= 0.0f) { l = inL[i]; r = inR[i]; }                 // off: the input, bit for bit
                else { l = lerpf(x0(inL[i]), l, e); r = lerpf(x0(inR[i]), r, e); }
            }
            outL[i] = l; outR[i] = r;
            pl = std::max(pl, std::fabs(l)); pr = std::max(pr, std::fabs(r));
        }
        const float fallM = std::exp(-dt / 0.22f);
        peakL = std::max(pl, peakL * fallM); peakR = std::max(pr, peakR * fallM);
        snap = false;
    }
    static float x0(float a) { return std::isfinite(a) ? a : 0.0f; }
    static float stopAt(float a)                                           // straight up to -2.5 dB, then it leans
    {
        const float m = std::fabs(a);
        return m <= 0.75f ? a : std::copysign(0.75f + 0.23f * softTanh((m - 0.75f) / 0.23f), a);
    }

    void moves(MoveSet& s) const
    {
        static const double pauses[7] = { 0, 0, 1.0 / 16, 1.0 / 8, 0.25, 0.5, 1 }, lands[5] = { 0, 0.25, 0.5, 1, 4 }, evs[5] = { 0.5, 1, 2, 4, 8 }, sls[5] = { 0.125, 0.25, 0.5, 1, 2 };
        static const float slows[5] = { 0.75f, 0.6666667f, 0.5f, 0.3333333f, 0.25f };
        const double beat = 60.0 / tempo * sr;
        s.stopSec = want[kstoptime] * 0.001f; s.startSec = want[kstarttime] * 0.001f; s.wind = v[kshuttle]; s.slow = slows[pick(kslowspeed)];
        s.ratio = std::fabs(v[kvari]) < 0.004f ? 1.0f : std::exp2(v[kvari] / 12.0f);
        s.back = pick(kback);
        const int ps = pick(kpausesize);
        s.pauseLen = ps < 2 ? (ps + 1) * sr / (pick(kmains) ? 50.0 : 59.94) : pauses[ps] * beat;
        s.cycleBeats = cycleBeats(pick(kcycle)); s.landBeats = lands[pick(kland)];
        for (int k = 1; k < 7; ++k) s.keys[k] = pick(kkstop + k - 1) != 0;
        s.timer = pick(ktimer) != 0; s.steps = std::max(1, pick(ksteps)); s.stepBeats = sls[pick(ksteplen)]; s.gate = want[kstepgate] * 0.01f;
        for (int k = 0; k < 16; ++k) s.step[k] = pick(kstep01 + k);
        s.chance = pc(kauto); if (s.chance < 0.005f) s.chance = 0;
        s.everyBeats = evs[pick(kautoevery)]; s.autoBeats = cycleBeats(pick(kautolen)); s.which = pick(kautoset);
    }

    // Everything that moves the tape past the head at the wrong speed: writes modNow (samples of extra lag), amp = how far it reaches forward.
    void motor(float dt, float wear, float copies, float twice, float& amp)
    {
        const float wowRate = v[kwowrate], flRate = v[kflutrate], wo = pc(kwow), fl = pc(kflutter), dubs = 1.0f + 0.16f * copies;
        auto turn = [&](float& ph, float hz) { ph += hz * dt; ph -= std::floor(ph); return std::sin(kTwoPi * ph); };
        // wow: a bent reel (a sine with a lean) on top of an uncertain hand
        const float wowDev = 0.055f * std::pow(wo, 1.8f) * mc.wow * wear * dubs;
        const float wowAmp = std::min(wowDev / (kTwoPi * wowRate), 0.018f) * sr;
        const float s1w = turn(wowPh, wowRate * (1.0f + 0.12f * wn[0].step(rng, 0.23f, dt)));
        const float wow = 0.66f * s1w + 0.20f * std::sin(kTwoPi * 2.0f * wowPh + 0.7f) + 0.42f * wn[1].step(rng, 0.9f * wowRate, dt);
        const float flDev = 0.030f * fl * fl * mc.flut * wear * dubs;
        const float flAmp = std::min(flDev / (kTwoPi * flRate), 0.0030f) * sr;
        const float f1 = turn(flPh[0], flRate), f2 = turn(flPh[1], flRate * 1.531f), f3 = turn(flPh[2], flRate * 2.27f);
        const float flut = (0.58f * f1 + 0.30f * f2 + 0.16f * f3) * (0.75f + 0.45f * wn[2].step(rng, 2.6f, dt)) + 0.25f * wn[3].step(rng, flRate * 1.3f, dt);
        // each side drifts a little on its own: the image breathes
        const float sp = pc(kspread), sideAmp = (0.35f * wowAmp + 0.8f * flAmp + 0.00035f * sr * wear) * sp;
        const float sd = 0.6f * wn[4].step(rng, 0.55f, dt) + 0.4f * turn(sidePh, 0.31f + 0.11f * flRate);
        amp = 1.3f * wowAmp + 1.35f * flAmp + sideAmp + 0.0024f * sr * std::min(1.0f, pc(kscrape)) * 0.1f;

        // melt: a tape left in the sun. Only ever slack, never ahead of itself.
        const float me = pc(kmelt), meltTo = me > 0.001f ? me * me * 0.21f * sr * (0.5f + 0.5f * wn[5].step(rng, 0.22f + 0.5f * me, dt)) * (0.8f + 0.2f * wn[6].step(rng, 1.7f, dt)) : 0.0f;
        slew(meltNow, meltTo, dt, 0.16f, 0.12f);
        // sag: every loud moment costs the motor speed
        const float sg = pc(ksag), sagTo = sg * sg * 0.055f * sr * clampf(slow * 1.6f, 0.0f, 1.0f) + sg * 0.012f * sr * clampf(env * 1.5f, 0.0f, 1.0f);
        slew(sagNow, sagTo, dt, v[ksagtime] * 0.00055f, 0.35f);
        // chew: the tape has been eaten here once
        const float ch = pc(kchew);
        if (chewLeft > 0) chewLeft -= dt;
        else if (ch > 0.004f && rng.uni() < dt * (0.12f + 2.3f * ch * ch) * (0.5f + 0.5f * wear)) { chewLeft = 0.09f + rng.uni() * (0.15f + 0.6f * ch); }
        const float chTo = chewLeft > 0 ? 0.45f + 0.55f * ch : 0.0f;
        chewNow += (chTo - chewNow) * std::min(1.0f, dt / (chTo > chewNow ? 0.012f : 0.045f));
        const float jerk = chewNow * chewNow * (0.5f + 0.5f * wn[7].step(rng, 17.0f, dt)) * 0.0045f * sr + chewNow * (0.5f + 0.5f * wn[8].step(rng, 5.0f, dt)) * 0.006f * sr;
        slew(chewLag, chewNow > 0.003f ? jerk : 0.0f, dt, 0.006f, 0.45f);
        wn[9].step(rng, 1.9f, dt);                                          // tear and tracking breathe with this one

        float extra = meltNow + sagNow + chewLag;
        if (pick(kb_bend) && v[kb_servo] > 0.05f)                         // Bent: the speed control hunts for its own speed
        {
            const float k = pc(kb_servo), hz = 1.4f + 5.5f * k, om = kTwoPi * hz;
            if (bentRng.uni() < dt * (0.8f + 3.0f * k)) servoV += (bentRng.bi() > 0 ? 1.0f : -1.0f) * om * k * k * 0.018f * sr;
            const float damp = 1.6f - 1.45f * k;
            servoV += (-om * om * servoX - damp * servoV) * dt; servoX += servoV * dt;
            servoX = clampf(servoX, -0.022f * sr, 0.022f * sr); servoV = clampf(servoV, -0.5f * sr, 0.5f * sr);
            servoBase += (0.022f * sr - servoBase) * std::min(1.0f, dt / 0.35f);
            extra += servoBase + servoX;
        }
        else if (servoBase > 0.01f || std::fabs(servoX) > 0.01f)
        {
            const float k = std::exp(-dt / 0.05f); servoBase *= k; servoX *= k; servoV = 0; extra += servoBase + servoX;
        }
        const float common = wow * wowAmp + flut * flAmp + extra;
        modNow[0] = common + sd * sideAmp; modNow[1] = common - sd * sideAmp;
        if (twice > 0.002f || twiceOn)
        {
            twiceOn = twice > 0.002f;
            const float lagS = v[klag] * 0.001f * sr, sw = pc(ksweep), reach = std::max(0.85f * std::min(lagS, 0.02f * sr), 0.0017f * sr) * sw;
            const float a = turn(sweepPh, v[ksweeprate]), b = std::sin(kTwoPi * sweepPh + 1.35f);
            const float other = 0.6f * wn[10].step(rng, 0.7f, dt) + 0.4f * f2;
            const float mine = 0.75f * common + other * (0.4f * wowAmp + 0.7f * flAmp) + lagS;
            modNow[2] = mine + reach * a; modNow[3] = mine + reach * lerpf(a, b, 0.55f);
            amp += std::max(0.0f, reach - lagS);
        }
        else { modNow[2] = modNow[0]; modNow[3] = modNow[1]; }
    }
    void slew(float& x, float to, float dt, float sec, float most) const     // follow, but never faster than `most` of the tape speed
    {
        const float d = (to - x) * std::min(1.0f, dt / std::max(0.004f, sec)), m = most * dt * sr;
        x += clampf(d, -m, m);
    }

    void newField()
    {
        const float tr = pc(ktracking);
        if (rng.uni() < 0.05f) trackPos = rng.uni();                        // the noise bar rolls, and sometimes it hops
        trackPos += 0.011f + 0.012f * wn[9].a; trackPos -= std::floor(trackPos);
        trackAmp = tr > 0.002f ? clampf(0.55f + 0.75f * wn[9].a + 0.3f * rng.bi(), 0.08f, 1.0f) : 0.0f;
        // a badly tracked deck gives up its good sound and falls back to the thin mono one for a while
        if (rng.uni() < 0.10f) fallTo = tr > 0.35f && rng.uni() < (tr - 0.30f) * 0.95f ? 1.0f : 0.0f;
        if (pick(kb_bend) && ++bentField >= 0) nextField();
    }

    // Bent: fields out of order. Each field may come from up to six fields ago.
    void nextField()
    {
        const int len = pick(kb_field) == 1 ? 4 : 1;
        if (bentField % len) return;
        const float s = pc(kb_shuffle);
        const double f = sr / (pick(kmains) ? 50.0 : 59.94) * len;
        shuffleTo = s > 0.001f && bentRng.uni() < 0.15f + 0.85f * s ? f * (double)(1 + (int)(bentRng.uni() * (1.0f + 5.9f * s))) : 0.0;
    }
    void shuffle(const Transport::Path& p, const float* const mod[2], float y[2][kChunk], int n)
    {
        if (shuffleX >= 1.0f && shuffleTo != shuffleB) { shuffleA = shuffleB; shuffleB = shuffleTo; shuffleX = 0.0f; }
        if (shuffleX >= 1.0f && shuffleB == 0.0) return;
        float a[2][kChunk], b[2][kChunk];
        const float x1 = std::min(1.0f, shuffleX + (float)n / (0.0018f * sr));
        if (shuffleB > 0) read(p.a0 + shuffleB, p.a1 + shuffleB, mod, b, n); else std::memcpy(b, y, sizeof b);
        if (shuffleX < 1.0f) { if (shuffleA > 0) read(p.a0 + shuffleA, p.a1 + shuffleA, mod, a, n); else std::memcpy(a, y, sizeof a); }
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i) y[c][i] = shuffleX < 1.0f ? lerpf(a[c][i], b[c][i], lerpf(shuffleX, x1, (float)i / (float)n)) : b[c][i];
        shuffleX = x1;
    }

    // sounds from elsewhere on the tape: the recording underneath, and the other side running backwards
    void elsewhere(float y[2][kChunk], int n)
    {
        const float gh = pc(kghost), sb = pc(ksideb);
        if (gh > 0.002f || ghostOn)
        {
            ghostOn = gh > 0.002f;
            float a[2][kChunk];
            const double l0 = std::min(0.93 * sr, Transport::kMaxLag * 0.4), l1 = l0 * 1.93;
            for (int i = 0; i < n; ++i) for (int c = 0; c < 2; ++c) a[c][i] = glance(l0 - i, c) + 0.6f * glance(l1 - i, 1 - c);
            fGhost.low(900.0f + 1500.0f * gh, 0.6f, sr); fGhost.f.run(a[0], a[1], n);
            const float g = 0.72f * gh * std::sqrt(gh);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) y[c][i] += a[c][i] * g;
        }
        const double len = 2.1 * sr;                                        // one pass of the backwards head
        if (sb > 0.002f || sideOn)
        {
            sideOn = sb > 0.002f;
            float a[2][kChunk];
            for (int i = 0; i < n; ++i)
            {
                const double q = side + i;
                double u = q / len; u -= std::floor(u);
                double w = u + 0.5; w -= std::floor(w);
                const float gu = (float)(u * (1.0 - u)) * 4.0f, gw = (float)(w * (1.0 - w)) * 4.0f;
                const double lu = 400.0 + 2.0 * u * len - i, lw = 400.0 + 2.0 * w * len - i;
                for (int c = 0; c < 2; ++c) a[c][i] = gu * glance(lu, 1 - c) + gw * glance(lw, 1 - c);
            }
            fSide.low(700.0f + 2300.0f * sb, 0.65f, sr); fSide.f.run(a[0], a[1], n);
            const float g = 0.62f * sb * std::sqrt(sb);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) y[c][i] += a[c][i] * g;
        }
        side += n; if (side > len * 64.0) side -= len * 64.0;
    }

    // what the tape lost: dropouts, the magnet, tracking errors
    void damage(float y[2][kChunk], int n, float dt, float wear, const Stock& st, const float* fieldAt, float fieldHz, bool bend)
    {
        // dropouts: a crease or a missing flake lifts the tape off the head, and the treble goes first
        const float dr = pc(kdrops), len = pc(kdroplen);
        if (dropLeft > 0) dropLeft -= dt;
        else if (dr > 0.002f && rng.uni() < dt * (0.15f + 9.0f * dr * dr) * wear * st.drops)
        {
            const float r = rng.uni();
            dropLen = (0.018f + 0.60f * len * std::sqrt(len)) * (0.4f + 1.4f * r * r);
            dropLeft = dropLen; dropAmt = 0.55f + 0.45f * rng.uni();
            const float w = rng.bi(); dropSide = std::fabs(w) < 0.45f ? 0.0f : w;
        }
        float d[2] = { 0, 0 };
        if (dropLeft > 0)
        {
            const float u = 1.0f - dropLeft / dropLen, shape = smooth01(u * 6.0f) * smooth01((1.0f - u) * 3.0f) * dropAmt * (0.8f + 0.2f * rng.bi());
            d[0] = shape * (dropSide > 0 ? 1.0f - 0.8f * dropSide : 1.0f); d[1] = shape * (dropSide < 0 ? 1.0f + 0.8f * dropSide : 1.0f);
        }
        // a worn tape never sits still on the head: small lifts all the time
        const float lift = 0.10f * wear * (0.2f + 0.8f * std::min(1.0f, dr * 2.0f)) + 0.30f * chewNow;
        d[0] += lift * (0.5f + 0.5f * wn[11].step(rng, 6.0f, dt)); d[1] += lift * (0.5f + 0.5f * wn[12].step(rng, 6.7f, dt));
        // magnet: somebody waves one past the reel, in time
        const float mg = pc(kmagnet);
        const int mr = pick(kmagrate);
        float magTo = 0;
        if (mg > 0.002f)
        {
            static const double beats[6] = { 0.5, 1, 1.5, 2, 4, 8 };
            if (mr < 6) { double u = deck.beat / beats[mr]; u -= std::floor(u); const float c = 0.5f + 0.5f * std::cos(kTwoPi * (float)u); magTo = c * c; }
            else magTo = smooth01(0.5f + 0.8f * wn[13].step(rng, 0.45f, dt));
        }
        magNow += (magTo * mg - magNow) * std::min(1.0f, dt / 0.012f);
        const float depth = pc(kdropdepth);
        float g0[2], g1[2], lp[2];
        bool any = false;
        for (int c = 0; c < 2; ++c)
        {
            const float a = dropNow[c];
            dropNow[c] += (std::min(d[c], 1.0f) - dropNow[c]) * std::min(1.0f, dt / 0.0032f);
            auto gain = [&](float q) { return (1.0f - std::min(1.0f, q) * depth * 0.97f) * (1.0f - 0.55f * magNow); };
            g0[c] = gain(a); g1[c] = gain(dropNow[c]);
            const float shut = clampf(dropNow[c] * (0.55f + 0.45f * depth) + 0.93f * magNow, 0.0f, 0.97f);
            lp[c] = shut < 0.003f ? 1.0f : coefHz(21000.0f * std::pow(1.0f - shut, 2.7f) + 170.0f, sr);
            any = any || lp[c] < 1.0f || dropLpOn;
        }
        dropLpOn = lp[0] < 1.0f || lp[1] < 1.0f;
        if (any)
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i) { dropLp[c] += (y[c][i] - dropLp[c]) * lp[c]; y[c][i] = dropLp[c] * lerpf(g0[c], g1[c], (float)(i + 1) / (float)n); }
        else { dropLp[0] = y[0][n - 1]; dropLp[1] = y[1][n - 1]; }

        // tracking: once per field the head leaves the track, and there is noise where the sound was
        float tr = pc(ktracking);
        const float spd = (float)std::fabs(deck.speed);
        const bool video = pick(kmachine) >= 10 && pick(kmachine) != 17;
        if (video && spd > 1.4f) tr = std::max(tr, std::min(0.55f, 0.16f * (spd - 1.0f)) * std::min(1.0f, wear));     // the bars you see when you wind with the picture on
        trackNoise = 0;
        fall += (fallTo - fall) * std::min(1.0f, dt / 0.004f);
        if (tr > 0.002f)
        {
            const float amp = spd > 1.4f ? 1.0f : trackAmp, half = 0.03f + 0.27f * tr * amp, edge = 1.0f / (0.0011f * fieldHz * 6.0f);
            trackNoise = tr;
            for (int i = 0; i < n; ++i)
            {
                float a = std::fabs(fieldAt[i] - trackPos); a = std::min(a, 1.0f - a);
                const float w = smooth01((half - a) * edge) * std::min(1.0f, tr * 3.0f) * amp;
                bar[i] = w;
                const float keepIt = 1.0f - 0.9f * w;
                y[0][i] *= keepIt; y[1][i] *= keepIt;
            }
        }
        if (fall > 0.002f)
            for (int i = 0; i < n; ++i)
            {
                const float a = 0.5f * (y[0][i] + y[1][i]);
                fallLp += (a - fallLp) * coefFall(); fallHp += (fallLp - fallHp) * 0.02f;
                const float t = (fallLp - fallHp) * 0.95f;
                y[0][i] = lerpf(y[0][i], t, fall); y[1][i] = lerpf(y[1][i], t, fall);
            }
        if (bend && v[kb_head] > 0.05f)                                    // Bent: one of the two heads is dead. Every other field is missing.
        {
            const int mul = pick(kb_field);
            const float k = pc(kb_head);
            for (int i = 0; i < n; ++i)
            {
                float u = mul == 1 ? ((float)(fieldNo & 7) + fieldAt[i]) * 0.125f : mul == 2 ? fieldAt[i] * 2.0f : ((float)(fieldNo & 1) + fieldAt[i]) * 0.5f;
                u -= std::floor(u);
                const float to = u < 0.5f ? 1.0f : 1.0f - k;
                headGain += (to - headGain) * 0.025f;
                y[0][i] *= headGain; y[1][i] *= headGain;
            }
        }
        else headGain = 1;
    }
    float coefFall() const { return std::min(0.9f, 24000.0f / sr); }

    // everything the machine says by itself
    void noises(float y[2][kChunk], int n, float dt, float wear, float copies, const Stock& st, float open, const float* fieldAt)
    {
        auto knob = [](float k) { return k * k * (0.35f + 0.65f * k); };
        const float hs = pc(khiss), nz = std::min(3.0f, agcGain) * open;
        const float hiss = hs > 0.002f ? dbGain(mc.hiss + st.hiss + 2.0f * copies + 3.0f * fall + 4.0f) * std::pow(hs / 0.3f, 1.6f) * nz * (0.25f + 0.75f * wear) : 0.0f;
        const float asper = 0.055f * wear * hs * slow;                      // rough oxide: noise that comes and goes with the sound
        const float hum = (knob(pc(khum)) * 0.11f + mc.hum * 0.0055f * hs * wear) * open;
        const float crack = pc(kcrackle) * open, sn = knob(pc(ksnow)) * 0.34f * open;
        const float buzz = (knob(pc(kbuzz)) * 0.55f + mc.buzz * 0.012f * hs * wear) * open;
        const float mech = pc(kmech) * wear;
        const float track = trackNoise > 0 ? (0.035f + 0.22f * trackNoise) * std::max(open, (float)(std::fabs(deck.speed) > 1.4)) * std::min(1.0f, 0.15f + slow * 2.6f) : 0.0f;
        const bool on = hiss + asper + sn + track > 1e-7f;
        float a[2][kChunk];
        const float loud0 = lastOpen[0], loud1 = hiss + asper; lastOpen[0] = loud1;
        const float sn0 = lastOpen[1]; lastOpen[1] = sn;
        if (on || loud0 > 1e-7f || sn0 > 1e-7f)
        {
            for (int i = 0; i < n; ++i)
            {
                const float t = (float)(i + 1) / (float)n, h = lerpf(loud0, loud1, t), l = rng.bi(), r = rng.bi();
                float s = 0;
                if (sn > 0 || sn0 > 0)                                      // snow: noise in grains, a little brighter at every new field
                {
                    if (--grainLeft <= 0) { grainLeft = 3 + (int)(rng.next() & 63); const float q = rng.uni(); grain = q * q * q * 2.6f + 0.25f; }
                    s = lerpf(sn0, sn, t) * grain * (1.15f - 0.4f * fieldAt[i]);
                }
                const float b = track > 0 ? bar[i] * track * 2.2f : 0.0f;
                a[0][i] = l * (h + s) + (0.7f * l + 0.3f * r) * b; a[1][i] = r * (h + s) + (0.3f * l + 0.7f * r) * b;
            }
            fNoise.shelf(1800.0f, clampf(3.0f + 9.0f * pc(kntone), -12.0f, 12.0f), sr); fNoise.f.run(a[0], a[1], n);
            fSnow.high(clampf(240.0f * std::exp2(1.8f * pc(kntone)), 40.0f, 2000.0f), 0.7f, sr); fSnow.f.run(a[0], a[1], n);
            for (int i = 0; i < n; ++i) { y[0][i] += a[0][i]; y[1][i] += a[1][i]; }
        }
        const float mains = pick(kmains) ? 50.0f : 60.0f;
        const float h0 = lastOpen[2], bz0 = lastOpen[3];
        lastOpen[2] = hum; lastOpen[3] = buzz;
        if (hum > 1e-7f || h0 > 1e-7f || buzz > 1e-7f || bz0 > 1e-7f)
        {
            const float inc = mains / sr, decay = std::exp(-1.0f / (0.00042f * sr));
            for (int i = 0; i < n; ++i)
            {
                const float t = (float)(i + 1) / (float)n;
                humPh += inc; if (humPh >= 1.0f) humPh -= 1.0f;
                // a rectifier's hum: the sine, bent, with its odd and even friends
                const float s = tri(humPh), s2 = tri(wrap(2.0f * humPh + 0.1f)), s3 = tri(wrap(3.0f * humPh + 0.3f));
                const float h = (s + 0.62f * s2 + 0.33f * s3 * s2) * lerpf(h0, hum, t);
                // the switch from one head to the other: a tick per field, every second one weaker
                if (fieldAt[i] < fieldPrev) buzzV += (fieldNo & 1) ? 1.0f : -0.55f;
                fieldPrev = fieldAt[i];
                buzzV *= decay;
                const float b = (buzzV + 0.10f * s3 * s2) * lerpf(bz0, buzz, t);
                y[0][i] += h + b; y[1][i] += h * 0.94f + b;
            }
        }
        else fieldPrev = fieldAt[n - 1];
        if (crack > 0.002f || crk != 0)
        {
            const float rate = (2.0f + 70.0f * crack * crack) / sr, decay = std::exp(-1.0f / (0.00028f * sr));
            for (int i = 0; i < n; ++i)
            {
                if (rng.uni() < rate) { const float q = rng.uni(); crk += rng.bi() * q * q * q * 2.2f; crackPan = 0.5f + 0.5f * rng.bi(); }
                crk *= decay; if (std::fabs(crk) < 1e-6f) crk = 0;
                crkBp += (crk - crkBp) * 0.22f;
                const float c = (crk - 0.6f * crkBp) * crack * 0.34f;
                y[0][i] += c * (0.55f + 0.45f * crackPan); y[1][i] += c * (1.0f - 0.45f * crackPan);
            }
        }
        // the works: motor, gears, and the clunk of the solenoids when a key goes down
        if (deck.knock > 0) { knock = std::min(1.0f, 0.55f + 0.45f * rng.uni()); knockT = 0; deck.knock = 0; }
        if (mech > 0.002f || mechOn)
        {
            mechOn = mech > 0.002f;
            const float spd = (float)std::fabs(deck.speed), whirTo = std::min(spd, 4.0f);
            whirr += (whirTo - whirr) * std::min(1.0f, dt / 0.05f);
            const float bed = mech * mech * 0.020f * open * (0.4f + 0.6f * whirr), wind = whirr > 1.3f ? mech * 0.012f * (whirr - 1.2f) : 0.0f, kn = knock * mech * 0.24f * std::max(open, 0.3f);
            float b[2][kChunk];
            const float rps = 24.0f * whirr / sr;
            for (int i = 0; i < n; ++i)
            {
                knockPh += rps; if (knockPh >= 1.0f) knockPh -= 1.0f;
                knockT += 1.0f / sr;
                const float r = rng.bi(), gear = 0.5f + 0.5f * tri(knockPh);
                float k = 0;
                if (kn > 1e-5f && knockT < 0.12f)
                {
                    const float e = std::exp(-knockT * 48.0f), e2 = std::exp(-std::fabs(knockT - 0.021f) * 420.0f);
                    k = kn * (e * std::sin(kTwoPi * 118.0f * knockT) * 0.9f + (std::exp(-knockT * 600.0f) + 0.5f * e2) * r * 0.8f);
                }
                b[0][i] = r * (bed * (0.4f + gear * gear * 1.6f) + wind * gear) * 2.2f + k * 3.0f;
                b[1][i] = b[0][i];
            }
            fMech.band(620.0f + 240.0f * whirr, 0.55f, sr); fMech.f.run(b[0], b[1], n);
            for (int i = 0; i < n; ++i) { y[0][i] += b[0][i]; y[1][i] += b[1][i]; }
        }
    }
    static float wrap(float p) { return p - std::floor(p); }
    static float tri(float p) { const float q = 2.0f * p - 1.0f; return 4.0f * q * (std::fabs(q) - 1.0f) * -1.0f; }        // a parabola: nearly a sine

    // the play head stands crooked: one side late, both dull, and it never stops moving
    void azimuth(float y[2][kChunk], int n, float worn, float dt)
    {
        (void)dt;
        const float a = pc(kazimuth) + 0.05f * worn;
        const float skew = a * (0.75f + 0.25f * wn[4].a), lose = clampf(0.92f * a, 0.0f, 0.95f);
        const float d = clampf(skew * 1.9f * sr / 48000.0f, 0.0f, 6.0f);
        const float lp = 1.0f - 0.80f * lose;
        azD += (d - azD) * 0.05f;
        for (int i = 0; i < n; ++i)
        {
            azBuf[azW] = y[1][i];
            const int k = (int)azD; const float f = azD - (float)k;
            y[1][i] = lerpf(azBuf[(azW - k) & 7], azBuf[(azW - k - 1) & 7], f);
            azW = (azW + 1) & 7;
        }
        if (a > 0.06f)
            for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) { azOld[c] += (y[c][i] - azOld[c]) * lp; y[c][i] = azOld[c]; }
        else { azOld[0] = y[0][n - 1]; azOld[1] = y[1][n - 1]; }
    }

    // noise reduction used wrongly: up = played back without decoding (bright, breathing), down = decoded twice (dull, closing on the tails)
    void nr(float y[2][kChunk], int n)
    {
        const float k = pc(knr);
        if (std::fabs(k) < 0.004f) return;
        const float lp = coefHz(1300.0f, sr), at = coefMs(1.5f, sr), re = coefMs(75.0f, sr);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                nrLp[c] += (y[c][i] - nrLp[c]) * lp;
                const float h = y[c][i] - nrLp[c], e = std::fabs(h);
                nrEnv[c] += (e - nrEnv[c]) * (e > nrEnv[c] ? at : re);
                const float quiet = 1.0f / (1.0f + 26.0f * nrEnv[c]);
                const float g = k > 0 ? 1.0f + 2.6f * k * quiet : 1.0f + 0.96f * k * quiet;
                y[c][i] = nrLp[c] + h * g;
            }
    }

    // the converter of an early digital sound track: few samples, few steps, folded volume
    void converter(float y[2][kChunk], int n, float a)
    {
        const float rate = std::min(0.96f * sr, 31500.0f * std::pow(0.115f, a)), inc = rate / sr, bits = 9.5f - 5.2f * a, lev = std::exp2(bits), inv = 1.0f / lev;
        fAa.low(std::min(0.44f * rate, 0.44f * sr), 0.8f, sr); fAa.f.run(y[0], y[1], n);
        for (int i = 0; i < n; ++i)
        {
            pcmPh += inc;
            float t = -1;
            if (pcmPh >= 1.0f) { pcmPh -= 1.0f; t = pcmPh / inc; }
            for (int c = 0; c < 2; ++c)
            {
                const float in = y[c][i];
                float out = pcmOut[c];
                pcmOut[c] = held[c];
                if (t >= 0)
                {
                    const float s = lerpf(in, pcmPrev[c], t), m = std::min(1.0f, std::fabs(s));
                    float q = std::sqrt(m);                                 // more steps for quiet sounds, as those converters did
                    q = std::floor(q * lev + 0.5f) * inv;
                    const float nv = std::copysign(q * q, s), jump = nv - held[c];
                    out += jump * 0.5f * t * t;
                    held[c] = nv;
                    pcmOut[c] = nv - jump * 0.5f * (1.0f - t) * (1.0f - t);
                }
                pcmPrev[c] = in;
                y[c][i] = out;
            }
        }
        fAa2.low(std::min(0.85f * rate, 0.44f * sr), 0.75f, sr); fAa2.f.run(y[0], y[1], n);
    }

    // Bent: a ringing comb on the sound board and the sync signal getting into the audio
    void wires(float y[2][kChunk], int n, const float* fieldAt)
    {
        const float cb = pc(kb_comb), lk = pc(kb_leak);
        const int fl = pick(kb_field);
        if (cb > 0.002f)
        {
            const float ms = 1.35f * (fl == 1 ? 4.0f : fl == 2 ? 0.45f : 1.0f), d = ms * 0.001f * sr, fb = 0.35f + 0.615f * std::sqrt(cb);
            const int k = (int)d; const float f = d - (float)k;
            for (int i = 0; i < n; ++i)
            {
                for (int c = 0; c < 2; ++c)
                {
                    const int j = combW - k - 5 * c;
                    const float q = lerpf(combBuf[2 * (j & (kComb - 1)) + c], combBuf[2 * ((j - 1) & (kComb - 1)) + c], f);
                    combBuf[2 * combW + c] = softTanh(y[c][i] * (1.0f - 0.55f * fb) + q * fb) + kTiny;
                    y[c][i] = lerpf(y[c][i], q * 1.9f, std::min(1.0f, 1.25f * cb));
                }
                combW = (combW + 1) & (kComb - 1);
            }
        }
        if (lk > 0.002f)
        {
            const float e = std::min(1.0f, slow * 1.3f);
            for (int i = 0; i < n; ++i)
            {
                float u = fl == 1 ? fieldAt[i] : fl == 2 ? wrap(fieldAt[i] * 8.0f) : wrap(fieldAt[i] * 2.0f);
                const float saw = 1.0f - 2.0f * u, g = 1.0f - 0.85f * lk * u;
                leakLp += (saw - leakLp) * 0.16f;
                const float s = (leakLp + 0.3f * saw * tri(wrap(fieldAt[i] * 33.0f))) * lk * lk * 0.30f * e;
                y[0][i] = y[0][i] * g + s; y[1][i] = y[1][i] * g + s;
            }
        }
    }

    // the loudspeaker it comes out of
    void box(float y[2][kChunk], int n)
    {
        const int to = pick(kspeaker);
        if (to != spkNow) { spkX -= (float)n / (0.012f * sr); if (spkX <= 0 || spkNow == 0) { spkX = 0; spkNow = to; } }
        else spkX = std::min(1.0f, spkX + (float)n / (0.012f * sr));
        if (snap) { spkNow = to; spkX = 1; }
        if (spkNow == 0) return;
        const Speaker& s = speaker(spkNow);
        float a[2][kChunk];
        for (int c = 0; c < 2; ++c) std::memcpy(a[c], y[c], sizeof(float) * (size_t)n);
        sHp.high(s.hp, 0.85f, sr); sHp.f.run(a[0], a[1], n);
        s1.bell(s.f1, s.q1, s.d1, sr); s1.f.run(a[0], a[1], n);
        s2.bell(s.f2, s.q2, s.d2, sr); s2.f.run(a[0], a[1], n);
        const float back = 0.3f / softTanh(0.3f * s.sat) * dbGain(s.trim);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) a[c][i] = softTanh(a[c][i] * s.sat) * back;
        sLp.low(s.lp, 0.8f, sr); sLp.f.run(a[0], a[1], n);
        const float x0 = spkX;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) y[c][i] = lerpf(y[c][i], a[c][i], x0);
    }

    // three more play heads and a wire back to the record head
    void echo(float y[2][kChunk], int n, float dt)
    {
        const float am = pc(kecho);
        static const double beats[7] = { 0.25, 1.0 / 3.0, 0.5, 0.75, 1, 1.5, 2 };
        double t = beats[pick(kechotime)] * 60.0 / tempo * sr;
        while (t > kEcho - 4096) t *= 0.5;
        if (am <= 0.0005f)                                                  // not in use: leave clean tape behind
        {
            for (int i = 0; i < n; ++i) { const int j = (echoW + i) & (kEcho - 1); echoBuf[2 * j] = echoBuf[2 * j + 1] = 0; }
            echoW = (echoW + n) & (kEcho - 1); echoTime = (float)t;
            return;
        }
        const float to = (float)t, e0 = echoTime < 0 || snap ? to : echoTime;
        echoTime = e0 + clampf((to - e0) * std::min(1.0f, dt / 0.18f), -0.75f * n, 0.75f * n);          // the motor changes speed, and you hear it
        const int hd = pick(kheads);
        const float fb = 0.97f * pc(kechofb), lpHz = 4200.0f;
        fEchoLo.low(lpHz, 0.62f, sr); fEchoHi.high(110.0f, 0.65f, sr);
        const float m0 = echoMod; echoMod = (modNow[0] - meltNow - sagNow) * 0.6f + 60.0f;
        float a[2][kChunk], b[2][kChunk];
        for (int i = 0; i < n; ++i)
        {
            const float u = (float)(i + 1) / (float)n, d = lerpf(e0, echoTime, u), w = std::max(4.0f, lerpf(m0, echoMod, u));
            auto tap = [&](float part, int c) {
                const float q = std::max(40.0f, d * part + w - 60.0f);
                const int k = (int)q; const float f = q - (float)k;
                const int j = echoW + i - k;
                return lerpf(echoBuf[2 * (j & (kEcho - 1)) + c], echoBuf[2 * ((j - 1) & (kEcho - 1)) + c], f);
            };
            const float l = tap(1.0f, 0), r = tap(1.0f, 1);
            b[0][i] = l; b[1][i] = r;
            if (hd == 1) { a[0][i] = l + 0.8f * tap(0.5f, 1); a[1][i] = r + 0.8f * tap(0.5f, 0); }
            else if (hd == 2) { a[0][i] = l + 0.85f * tap(0.33333f, 0) + 0.35f * tap(0.66667f, 1); a[1][i] = r + 0.35f * tap(0.33333f, 1) + 0.85f * tap(0.66667f, 1); }
            else { a[0][i] = l; a[1][i] = r; }
        }
        fEchoLo.f.run(b[0], b[1], n); fEchoHi.f.run(b[0], b[1], n);
        for (int i = 0; i < n; ++i)
        {
            const int j = (echoW + i) & (kEcho - 1);
            const float l = y[0][i], r = y[1][i];
            if (hd == 3)
            {
                echoBuf[2 * j] = softTanh((0.5f * (l + r) + fb * b[1][i]) * 1.15f) * 0.87f + kTiny;
                echoBuf[2 * j + 1] = softTanh(fb * b[0][i] * 1.15f) * 0.87f + kTiny;
            }
            else
            {
                echoBuf[2 * j] = softTanh((l + fb * b[0][i]) * 1.15f) * 0.87f + kTiny;
                echoBuf[2 * j + 1] = softTanh((r + fb * b[1][i]) * 1.15f) * 0.87f + kTiny;
            }
            const float g = am * (hd == 0 ? 1.0f : 0.85f);
            y[0][i] = l + a[0][i] * g; y[1][i] = r + a[1][i] * g;
        }
        echoW = (echoW + n) & (kEcho - 1);
    }
};

}  // namespace rw
