// Rewindz.cpp - Rewindz: a video deck and eighteen tape machines as one effect, for standalone MPCs.
//
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
//
// The sound is in src/rw_engine.h (signal flow at its top), the moving tape in src/rw_transport.h, the parameter list in
// src/rw_params.h (written by tools/panel.py) and the programs in src/rw_bank.h (written by tools/bank.py). This file
// feeds the engine, follows the MPC's song position and keeps the deck's window, counter and meters moving.
//
// Threads: a screen thread writes and announces the display parameters, as Sneakz, Pumpz and Clampz do (tested on a Key
// 61): at most 25 pictures a second and only what changed. process() never calls the host (the exception: the short
// report after a preset pick, gc_preset_report.h) and shares only relaxed atomics with that thread. prepare() and reset()
// only raise a flag; the engine restarts at the beginning of the next block.

#include "mpc_plugin.h"
#include "gc_preset_report.h"   // the MPC's knobs follow a preset pick
#include "rw_engine.h"
#include "rw_bank.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace rw;

class Rewindz : public mpc::Plugin
{
public:
    Rewindz() : mpc::Plugin(makeInfo()), engine_(new Engine())
    {
        for (int i = 0; i < Count; ++i)
        {
            mpc::Param p = descriptor(i);
            if (i >= kLive0) p.automatable = false;
            addParam(p);
        }
        for (const Program& pr : bank())
        {
            std::vector<float> v((size_t)Count);
            for (int i = 0; i < Count; ++i) v[(size_t)i] = param(i).def;
            for (const Setting& s : pr.set) v[(size_t)s.p] = s.v;
            addProgram(pr.name, v);
        }
        for (int i = 0; i < Count; ++i) { plain_[i] = param(i).def; last_[i] = -1.0f; }     // -1: every value is new to the first block
    }
    ~Rewindz() override { stopScreen(); }

    // Called by the entry point below: the thread never sees a half-built or half-deleted plugin.
    void startScreen()
    {
#if !defined(__wasm__)
        if (!screen_.joinable()) screen_ = std::thread([this] { screenLoop(); });
#endif
    }
    void stopScreen()
    {
        { std::lock_guard<std::mutex> lk(mutex_); stop_ = true; }
        wake_.notify_all();
        if (screen_.joinable()) screen_.join();
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        pendingFs_.store(sampleRate > 1000.0 ? sampleRate : 48000.0, std::memory_order_release);
        resetPending_.store(true, std::memory_order_release);
    }
    void reset() override
    {
        resetPending_.store(true, std::memory_order_release);
        resync_.store(true, std::memory_order_release);
    }

    void process(mpc::ProcessContext& ctx) override
    {
        const double fs = pendingFs_.exchange(0.0, std::memory_order_acq_rel);
        const bool again = resetPending_.exchange(false, std::memory_order_acq_rel);
        if (fs > 0.0) engine_->prepare((float)fs);
        else if (again) engine_->restart();
        bool moved = again || fs > 0.0;
        for (int i = 0; i < kLive0; ++i)
        {
            const float nv = getNormalised(i);
            if (nv == last_[i]) continue;
            last_[i] = nv; plain_[i] = param(i).toPlain(nv); moved = true;
        }
        if (moved) engine_->set(plain_);
        const mpc::Transport& t = ctx.transport;
        const double bpm = t.tempoValid && t.bpm > 1.0 ? t.bpm : 120.0;
        const float* l = ctx.inputs[0];
        const float* r = ctx.numInputs > 1 ? ctx.inputs[1] : l;
        engine_->process(l, r, ctx.outputs[0], ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0], ctx.numFrames, bpm, t.playing && t.ppqValid, t.ppqPos);
    }

    bool formatValue(int i, float v, std::string& out) override
    {
        char b[48];
        auto say = [&](const char* f, double x) { std::snprintf(b, sizeof b, f, x); out = b; return true; };
        const mpc::Param& p = param(i);
        if (i >= kkstop && i <= kkrev) { out = v >= 0.5f ? "Down" : "Up"; return true; }
        switch (i)
        {
            case kd_state:
            {
                if (getNormalised(kpower) < 0.5f) { out = "OFF"; return true; }
                static const char* const names[] = { "PLAY", "STOP", "PAUSE", "REW", "F.FWD", "SLOW", "REVERSE" };
                out = names[std::clamp(engine_->moveNow.load(std::memory_order_relaxed), 0, 6)];
                return true;
            }
            case kd_count:
            {
                const float t = std::max(0.0f, engine_->seconds.load(std::memory_order_relaxed));
                const int s = (int)t;
                std::snprintf(b, sizeof b, "%d:%02d:%02d", (s / 3600) % 10, (s / 60) % 60, s % 60);
                out = b; return true;
            }
            case kd_left: case kd_right: case kd_reel: case kd_move: case kd_step: out.clear(); return true;
            case kvari: return std::fabs(v) < 0.005f ? (out = "Normal", true) : say("%+.2f st", v);
            case kbias: return std::fabs(v) < 0.5f ? (out = "Set Right", true) : v < 0 ? say("Under %.0f", -v) : say("Over %.0f", v);
            case ktone: case kntone: return std::fabs(v) < 0.5f ? (out = "Flat", true) : v < 0 ? say("Dark %.0f", -v) : say("Bright %.0f", v);
            case knr: return std::fabs(v) < 0.5f ? (out = "Off", true) : v > 0 ? say("Not Decoded %.0f", v) : say("Twice %.0f", -v);
            case kwear: return v < 0.5f ? (out = "New", true) : say("%.0f %%", v);
            case kcopies: return (int)std::lround(v) == 1 ? (out = "Original", true) : say("Copy %.0f", std::lround(v) - 1.0);
            case koutput: return say("%+.1f dB", v);
            case klowcut: return v < 0.5f ? (out = "Off", true) : say("%.0f Hz", 20.0 * std::pow(45.0, v * 0.01));
            case klag: return say("%.1f ms", v);
            case kstoptime: case kstarttime: return v >= 999.5f ? say("%.2f s", v * 0.001) : say("%.0f ms", v);
            case kshuttle: return say("%.1f x", v);
            default: break;
        }
        // a fault at nothing says so
        if (p.unit == "%" && v < 0.5f && p.min == 0.0f && i != kmix && i != kwidth && i != krsize && i != krtone) { out = "Off"; return true; }
        if (p.kind == mpc::Param::Kind::Float && !p.unit.empty())
        {
            std::snprintf(b, sizeof b, "%.*f %s", p.decimals, (double)v, p.unit.c_str());
            out = b; return true;
        }
        return false;
    }

private:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Rewindz";
        i.vendor = "GreasyCratez";
        i.uniqueId = MPC_FOURCC('R', 'w', 'd', 'z');         // == "uid" in plugin.json
        i.version = 1000;                                    // 0.1.0 = X*10000 + Y*1000 + Z*10
        i.isInstrument = false;
        i.numInputs = 2;
        i.numOutputs = 2;
        i.sendsMidi = false;
        i.wantsMidi = false;
        i.tailSamples = 0;
        return i;
    }

    // ---- the screen thread ----
    void screenLoop()
    {
        std::unique_lock<std::mutex> lk(mutex_);
        while (!stop_)
        {
            wake_.wait_for(lk, std::chrono::milliseconds(40), [this] { return stop_; });
            if (!stop_) screenTick();
        }
    }
    void show(int p, float norm)
    {
        float& shown = shown_[p - kLive0];
        if (shown == norm && getNormalised(p) == norm) return;
        setNormalised(p, norm); shown = norm;
        notifyHostParameterChanged(p);
    }
    static int meterStep(float peak)                          // 3 dB a lamp, the top one at full scale
    {
        if (peak < 0.0126f) return 0;
        return std::clamp((int)std::floor((20.0f * std::log10(peak) + 38.0f) / 3.0f), 0, kMeter - 1);
    }
    void screenTick()
    {
        if (resync_.exchange(false, std::memory_order_acq_rel)) for (float& s : shown_) s = -1.0f;
        const bool on = getNormalised(kpower) >= 0.5f;
        const int move = engine_->moveNow.load(std::memory_order_relaxed), sec = (int)engine_->seconds.load(std::memory_order_relaxed);
        // the two texts are read again when their parameter changes: flip it whenever the text is another one
        const int state = on ? move : 7;
        if (state != seenState_) { seenState_ = state; flip_[0] = !flip_[0]; }
        if (sec != seenSec_) { seenSec_ = sec; flip_[1] = !flip_[1]; }
        show(kd_state, flip_[0] ? 1.0f : 0.0f);
        show(kd_count, flip_[1] ? 1.0f : 0.0f);
        show(kd_left, meterStep(on ? engine_->meterL.load(std::memory_order_relaxed) : 0.0f) / (float)(kMeter - 1));
        show(kd_right, meterStep(on ? engine_->meterR.load(std::memory_order_relaxed) : 0.0f) / (float)(kMeter - 1));
        const bool sound = engine_->meterL.load(std::memory_order_relaxed) + engine_->meterR.load(std::memory_order_relaxed) > 0.0005f;
        if (on && (sound || move != 0))                       // the reels rest when nothing plays: no needless pictures
            show(kd_reel, (float)(((int)engine_->reel.load(std::memory_order_relaxed)) % kReel) / (float)(kReel - 1));
        show(kd_move, (float)(on ? move : 0) / 6.0f);
        show(kd_step, (float)std::clamp(engine_->stepNow.load(std::memory_order_relaxed), 0, 16) / 16.0f);
    }

    std::unique_ptr<Engine> engine_;
    float last_[Count] = {}, plain_[Count] = {};              // audio thread only
    std::atomic<double> pendingFs_{ 0.0 };
    std::atomic<bool> resetPending_{ true };

    // screen thread only, apart from the atomic and stop_ (under mutex_)
    float shown_[Count - kLive0] = {};
    bool flip_[2] = {};
    int seenState_ = -1, seenSec_ = -1;
    std::thread screen_;
    std::mutex mutex_;
    std::condition_variable wake_;
    bool stop_ = false;
    std::atomic<bool> resync_{ true };
};

// Entry: GC_PLUGIN_ENTRY's (gc_preset_report.h) plus the screen thread: started once the plugin object is completely
// built, stopped on effClose before it is deleted.
namespace {
VstIntPtr rewindzDispatcher(AEffect* e, VstInt32 opcode, VstInt32 index, VstIntPtr value, void* ptr, float opt)
{
    if (opcode == effClose && e != nullptr && e->object != nullptr)
        static_cast<Rewindz*>(static_cast<mpc::Plugin*>(e->object))->stopScreen();
    return gc::PresetReporting<Rewindz>::dispatcher(e, opcode, index, value, ptr, opt);
}
}  // namespace

extern "C" MPC_EXPORT AEffect* VSTPluginMain(audioMasterCallback host)
{
    AEffect* e = gc::PresetReporting<Rewindz>::create(host);
    if (e == nullptr) return nullptr;
    e->dispatcher = &rewindzDispatcher;
    if (e->object != nullptr) static_cast<Rewindz*>(static_cast<mpc::Plugin*>(e->object))->startScreen();
    return e;
}
#if defined(__APPLE__)
extern "C" MPC_EXPORT AEffect* main_macho(audioMasterCallback host) { return VSTPluginMain(host); }
#endif
