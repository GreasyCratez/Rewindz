// rw_transport.h - the tape itself and the deck that moves it. SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
//
// The tape is a ring of about eleven seconds. The record head writes at `w`; the play head follows `lag` samples behind.
// Playing means the lag stays the same. Stopping, winding, slow and reverse are nothing but another speed for the play
// head, so they sound like tape, because it is the tape that slows down. When the head has to be somewhere else (a loop,
// the end of a cycle) it is lifted and set down again: two heads, one fading out, one fading in.

#pragma once

#include "rw_dsp.h"
#include "rw_params.h"

namespace rw {

enum Move { mPlay, mStop, mPause, mRewind, mForward, mSlow, mReverse };

struct MoveSet {
    float stopSec = 0.7f, startSec = 0.35f, wind = 3.0f, slow = 0.5f, ratio = 1.0f;     // ratio: varispeed
    int back = 0;                       // Return
    double pauseLen = 4000, cycleBeats = 4, landBeats = 0;
    bool keys[7] = {};                  // which transport keys are down, by Move
    bool timer = false;
    int steps = 16, step[16] = {};
    double stepBeats = 0.25;
    float gate = 1;
    float chance = 0;                   // CHANCE
    double everyBeats = 1, autoBeats = 0.5;
    int which = 0;
};

class Transport {
public:
    static constexpr int kBits = 19, kSize = 1 << kBits, kMask = kSize - 1;
    static constexpr double kMaxLag = kSize - 24000.0;     // room for the wobble on top of it

    float tape[2 * kSize];
    int64_t w = 0;                      // samples written since the start
    double base = 64;                   // where the play head normally is
    double lag = 64, speed = 1;
    Move move = mPlay;
    int step = -1;                      // the timer's step, for the lamp
    float knock = 0;                    // a solenoid has just fired, for the mechanics
    double beat = 0;                    // where the song is, in quarter notes

    void clear() { std::memset(tape, 0, sizeof tape); w = 0; restart(); }
    void restart()
    {
        lag = base; speed = 1; move = mPlay; landed = mPlay; returning = false; fade = 0; pressed = 0; order = 0; step = -1; autoMove = mPlay; autoUntil = -1;
        lastCell = -999999; knock = 0;
        std::memset(when, 0, sizeof when); std::memset(down, 0, sizeof down);
    }
    bool atRest() const { return move == mPlay && !returning; }
    float loudness() const { return smooth01((float)std::fabs(speed) * 9.0f) * (std::fabs(speed) > 2.0 ? 0.84f : 1.0f); }

    // Works out where the head goes during the next n samples: a0 -> a1 is the lag of the head that plays, b0 -> b1 that of the
    // head that is leaving (fade0 -> fade1 is its share).
    struct Path { double a0, a1, b0, b1; float fade0, fade1; };

    Path advance(const MoveSet& s, float sr, double bpm, int n)
    {
        const double dt = (double)n / sr, beats = bpm / 60.0 * dt, from = beat;
        beat += beats;
        choose(s, from, beats);
        if (landed != move) enter(s, landed, sr, bpm);
        limits(s, sr, bpm, from, beats, n);                            // every jump happens here, before the head moves

        // the speed this move wants
        double want = s.ratio, rate = 40.0;                            // per second: how fast the motor follows
        switch (move)
        {
            case mPlay:
                if (returning)
                {
                    if (spinUp > 0.0)                                  // after a stop: the motor starts again
                    {
                        spinUp -= dt;
                        want = s.ratio; rate = 1.0 / std::max(0.015f, s.startSec);
                        if (spinUp <= 0.0) { speed = s.ratio; if (s.back != 0) armReturn(s, from); }
                    }
                    else if (s.back == 0)                              // race back to the present, slowing down as it gets there
                    {
                        const double behind = lag - base, k = 0.11 * sr + n;
                        want = 1.0 + std::min(std::max(0.5, (double)s.wind - 1.0), behind / k);
                        rate = want > speed ? 14.0 : 1e6;              // gathers speed, but is never late in braking
                        if (behind < 0.05) { lag = base; speed = want = 1.0; returning = false; }
                    }
                    else if (from + beats >= returnBeat) { jump(base, sr, 0.006f); speed = s.ratio; returning = false; }
                }
                break;
            case mStop: want = 0.0; rate = 1.0 / std::max(0.02, stopFor); break;
            case mRewind: want = -s.wind * s.ratio; rate = (1.0 + s.wind) / 0.09; break;
            case mForward: want = std::max(1.1f, s.wind) * s.ratio; rate = s.wind / 0.05; break;
            case mSlow: want = s.slow * s.ratio; rate = 400.0; break;
            case mReverse: want = -s.ratio; rate = 400.0; break;
            case mPause: want = s.ratio; rate = 400.0; break;
        }
        const double d = want - speed, m = rate * dt;
        const double v0 = speed;
        speed += clampd(d, -m, m);

        Path p;
        p.a0 = lag;
        lag += (1.0 - 0.5 * (v0 + speed)) * n;
        lag = clampd(lag, 4.0, kMaxLag);
        p.a1 = lag;
        p.fade0 = fade > 0 ? fade / fadeLen : 0.0f;
        p.b0 = old;
        if (fade > 0)
        {
            old = clampd(old + (1.0 - oldSpeed) * n, 4.0, kMaxLag);
            fade = std::max(0.0f, fade - (float)n);
        }
        p.b1 = old;
        p.fade1 = fade > 0 ? fade / fadeLen : 0.0f;
        return p;
    }

    void jump(double to, float sr, float sec)
    {
        old = lag; oldSpeed = speed;
        lag = clampd(to, 4.0, kMaxLag);
        fadeLen = std::max(24.0f, sec * sr); fade = fadeLen;
    }

private:
    Move landed = mPlay, autoMove = mPlay;
    bool returning = false, down[7] = {};
    uint32_t when[7] = {}, order = 0;
    int pressed = 0;
    double old = 64, oldSpeed = 1, spinUp = 0, stopFor = 0.7, returnBeat = 0, phase = 0, moveLeft = -1, autoUntil = -1;
    float fade = 0, fadeLen = 1;
    int64_t lastCell = -999999;

    static bool crosses(double from, double by, double grid) { return grid <= 0.0 || std::floor((from + by) / grid + 1e-7) != std::floor(from / grid + 1e-7); }

    // Which move is on: a key under a finger, else the timer, else chance.
    void choose(const MoveSet& s, double from, double beats)
    {
        Move key = mPlay;
        uint32_t newest = 0;
        for (int k = 1; k < 7; ++k)
        {
            if (s.keys[k] && !down[k]) when[k] = ++order;
            down[k] = s.keys[k];
            if (s.keys[k] && when[k] >= newest) { newest = when[k]; key = (Move)k; }
        }
        // chance: rolled from the place in the song, so the same bar does the same thing every time it is played
        if (s.chance > 0.0f)
        {
            const int64_t cell = (int64_t)std::floor(from / s.everyBeats + 1e-7);
            if (cell != lastCell)
            {
                const bool first = lastCell == -999999;
                lastCell = cell;
                const uint32_t h = hash32((uint32_t)cell * 2654435761u + 77u);
                if (!first && autoMove == mPlay && (float)(h & 0xffff) / 65536.0f < s.chance)
                {
                    static const Move all[8] = { mStop, mPause, mRewind, mForward, mSlow, mReverse, mPause, mReverse };
                    static const Move wind[2] = { mRewind, mForward }, gentle[3] = { mSlow, mPause, mSlow };
                    const uint32_t r = hash32(h + 5u);
                    autoMove = s.which == 0 ? all[r & 7] : s.which == 1 ? mStop : s.which == 2 ? mPause : s.which == 3 ? wind[r & 1]
                             : s.which == 4 ? mSlow : s.which == 5 ? mReverse : gentle[r % 3];
                    autoUntil = from + s.autoBeats;
                }
            }
            if (autoMove != mPlay && (from >= autoUntil || from < autoUntil - s.autoBeats - 0.01)) autoMove = mPlay;
        }
        else { autoMove = mPlay; lastCell = -999999; }

        Move next = key;
        double left = -1.0;                                            // beats this move is known to last
        step = -1;
        if (s.timer)
        {
            const double at = from / s.stepBeats + 1e-7;
            const int64_t cell = (int64_t)std::floor(at);
            step = (int)(((cell % s.steps) + s.steps) % s.steps);
            if (next == mPlay)
            {
                const double in = at - (double)cell;
                if (in < s.gate) { next = (Move)s.step[step]; }
                if (next != mPlay)
                {
                    int run = 1;                                       // the same move in the steps after it: one long move
                    if (s.gate > 0.995f) while (run < s.steps && s.step[(step + run) % s.steps] == next) ++run;
                    left = (s.gate > 0.995f ? (double)run - in : s.gate - in) * s.stepBeats;
                }
            }
        }
        if (next == mPlay && autoMove != mPlay) { next = autoMove; left = autoUntil - from; }
        if (key != mPlay || (landed != mPlay && next == mPlay && keyed))
        {
            if (next != landed && !crosses(from, beats, s.landBeats)) return;      // Start On: wait for the grid
        }
        if (next != landed) { keyed = key != mPlay; moveLeft = left; }
        landed = next;
    }
    bool keyed = false;

    void armReturn(const MoveSet& s, double from)
    {
        returnBeat = s.back == 1 ? from : s.back == 2 ? std::floor(from + 1.0 + 1e-7) : (std::floor(from / 4.0 + 1e-7) + 1.0) * 4.0;
    }

    void enter(const MoveSet& s, Move to, float sr, double bpm)
    {
        const Move was = move;
        move = to; returning = false; cycleAt = beat;
        knock = 1.0f;
        switch (to)
        {
            case mPlay:
                returning = true; spinUp = 0.0;
                if (was == mStop)
                {
                    spinUp = s.startSec;
                    if (std::fabs(speed) < 0.12) { jump(base, sr, 0.004f); speed = 0.0; }    // silent anyway: forget how long it stood
                }
                else if (was == mSlow || was == mReverse || was == mPause)
                {
                    speed = s.ratio;
                    if (s.back != 0) armReturn(s, beat);
                }
                else if (s.back != 0) armReturn(s, beat);
                if (s.back == 0 && was != mStop && lag - base > 0.9 * sr) jump(base + 0.35 * sr, sr, 0.012f);   // do not race for seconds
                break;
            case mStop:                                                // known to be short: be down in time
                stopFor = moveLeft > 0.0 ? std::min((double)s.stopSec, moveLeft * 60.0 / bpm * 0.92) : (double)s.stopSec;
                break;
            case mPause:
                phase = 0;
                pauseSize = clampd(s.pauseLen, 60.0, 4.0 * sr);
                jump(lag + pauseSize, sr, pauseFade(sr)); speed = s.ratio;
                break;
            case mForward: jump(base + windSpan(s, sr, bpm), sr, 0.008f); speed = s.ratio; break;
            case mSlow: case mReverse: if (lag > base + 8.0) jump(base, sr, 0.006f); speed = to == mSlow ? s.slow * s.ratio : -s.ratio; break;
            default: break;
        }
        moveLeft = -1.0;
    }
    double cycleAt = 0, pauseSize = 4000;
    float pauseFade(float sr) const { return (float)std::min(0.004, 0.2 * pauseSize / sr); }
    double windSpan(const MoveSet& s, float sr, double bpm) const
    {
        const double have = std::min((double)w * 0.98, kMaxLag - sr * 0.5);
        return clampd(s.cycleBeats * 60.0 / bpm * sr, 0.05 * sr, std::max(0.06 * sr, have));
    }

    // what happens when the head is about to reach the end of where it may go
    void limits(const MoveSet& s, float sr, double bpm, double from, double beats, int n)
    {
        const double end = std::min(kMaxLag - 64.0, std::max((double)w, 4096.0));
        switch (move)
        {
            case mRewind: if (lag >= end - n * (1.0 + s.wind * s.ratio)) jump(base, sr, 0.012f); break;
            case mForward: if (lag <= base + (speed - 1.0) * n) jump(base + windSpan(s, sr, bpm), sr, 0.008f); break;
            case mPause:                                               // the loop stays at one place on the tape, exactly
                if (phase + speed * n > pauseSize)
                {
                    phase -= pauseSize;
                    // eleven seconds later that place is about to be recorded over: take a newer one
                    jump(lag + pauseSize > kMaxLag - 64.0 ? base + pauseSize : lag + pauseSize, sr, pauseFade(sr));
                }
                phase += speed * n;
                break;
            case mSlow: case mReverse:
                if (crosses(from, beats, s.cycleBeats) || lag >= end - 200.0) jump(base, sr, 0.006f);
                break;
            case mPlay: if (!returning) vari(s, sr, n); break;
            default: break;
        }
    }

    // Varispeed while the song goes on: the head drifts away at the other speed and is set back where the waveform fits.
    void vari(const MoveSet& s, float sr, int n)
    {
        const double window = 0.055 * sr, look = 0.019 * sr;
        if (std::fabs(s.ratio - 1.0f) < 0.0004f)
        {
            if (std::fabs(lag - base) <= 0.05) { lag = base; speed = 1.0; }
            else if (fade <= 0) { jump(base, sr, 0.010f); speed = 1.0; }
            return;
        }
        if (fade > 0) return;
        if (s.ratio < 1.0f && lag > base + window) jump(fit(base + 2.0, base + look), sr, 0.010f);
        else if (s.ratio > 1.0f && lag < base + (s.ratio - 1.0f) * (0.010 * sr + 2 * n)) jump(fit(base + window, base + window + look), sr, 0.010f);
    }
    float mono(int64_t at) const { const int i = 2 * (int)(at & kMask); return tape[i] + tape[i + 1]; }
    // the lag between lo and hi whose last moments look most like what is playing now
    double fit(double lo, double hi) const
    {
        constexpr int kLook = 64;                                      // every third sample of the last 4 ms
        float ref[kLook];
        const int64_t here = w - (int64_t)lag;
        for (int k = 0; k < kLook; ++k) ref[k] = mono(here - 3 * k);
        auto score = [&](int64_t d) {
            float xy = 0, yy = 1e-9f;
            for (int k = 0; k < kLook; ++k) { const float y = mono(w - d - 3 * k); xy += ref[k] * y; yy += y * y; }
            return xy > 0 ? xy * xy / yy : -xy * xy / yy;
        };
        int64_t best = (int64_t)lo;
        float top = -1e30f;
        for (int64_t d = (int64_t)lo; d <= (int64_t)hi; d += 3) { const float q = score(d); if (q > top) { top = q; best = d; } }
        const int64_t mid = best;
        for (int64_t d = mid - 2; d <= mid + 2; ++d) { const float q = score(d); if (q > top) { top = q; best = d; } }
        return (double)best + (lag - std::floor(lag));
    }
};

}  // namespace rw
