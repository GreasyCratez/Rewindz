// probe.cpp - measures the engine: exactness, response, timing, faults, long runs, speed. python tools/run_probe.py
#include "../src/rw_engine.h"
#include "../src/rw_bank.h"
#include "music.h"
#include <chrono>
#include <complex>
#include <cstring>
#include <cstdio>
#include <memory>
#include <string>
using namespace rw;
static int bad = 0;
static void check(bool ok, const char* what, double got = 0) { std::printf("  %-4s %s (%.4g)\n", ok ? "ok" : "FAIL", what, got); if (!ok) bad = 1; }

struct Rig {
    std::unique_ptr<Engine> e{ new Engine };
    float v[Count];
    double beat = 0, bpm = 120; float sr = 48000; bool song = true;
    Rig() { for (int i = 0; i < Count; ++i) v[i] = descriptor(i).def; e->prepare(sr); e->set(v); }
    Rig& set(int p, float x) { v[p] = x; e->set(v); return *this; }
    Rig& clean()                       // a machine with nothing wrong
    {
        for (int p : { kwow, kflutter, kdrops, khiss, kmech, kspread, kscrape, kwear }) v[p] = 0;
        v[kmachine] = 0; v[kdrive] = 0; e->set(v); return *this;
    }
    Rig& program(const Program& p) { for (int i = 0; i < Count; ++i) v[i] = descriptor(i).def; for (auto& s : p.set) v[s.p] = s.v; e->set(v); return *this; }
    void run(const float* l, const float* r, float* ol, float* or_, int n, int block = 128)
    {
        for (int i = 0; i < n; i += block) { const int m = std::min(block, n - i); e->process(l + i, r + i, ol + i, or_ + i, m, bpm, song, beat); beat += m / (double)sr * bpm / 60.0; }
    }
    Stereo play(const Stereo& s, int block = 128) { Stereo o; o.l.resize(s.l.size()); o.r.resize(s.l.size()); run(s.l.data(), s.r.data(), o.l.data(), o.r.data(), (int)s.l.size(), block); return o; }
};
static double rms(const std::vector<float>& a, size_t from = 0, size_t to = 0) { if (!to) to = a.size(); double s = 0; for (size_t i = from; i < to; ++i) s += (double)a[i] * a[i]; return std::sqrt(s / std::max<size_t>(1, to - from)); }
static double db(double x) { return 20 * std::log10(x + 1e-12); }
static double peakOf(const Stereo& s) { double p = 0; for (float x : s.l) p = std::max(p, (double)std::fabs(x)); for (float x : s.r) p = std::max(p, (double)std::fabs(x)); return p; }
static bool finite(const Stereo& s) { for (float x : s.l) if (!std::isfinite(x)) return false; for (float x : s.r) if (!std::isfinite(x)) return false; return true; }
static Stereo sine(double hz, double sec, float a, float sr = 48000) { Stereo s; const int n = (int)(sec * sr); s.l.resize(n); for (int i = 0; i < n; ++i) s.l[i] = a * (float)std::sin(6.283185307 * hz * i / sr); s.r = s.l; return s; }
static double tone(const std::vector<float>& a, double hz, size_t from, size_t n, double sr = 48000) { std::complex<double> z = 0; double w = 0; for (size_t i = 0; i < n; ++i) { const double h = 0.5 - 0.5 * std::cos(6.283185307 * i / n); z += h * a[from + i] * std::polar(1.0, -6.283185307 * hz * i / sr); w += h; } return 2 * std::abs(z) / w; }
// frequency from rising zero crossings, one value per cycle
static std::vector<std::pair<double, double>> pitch(const std::vector<float>& a, double sr = 48000) { std::vector<std::pair<double, double>> o; double last = -1; for (size_t i = 1; i < a.size(); ++i) if (a[i - 1] <= 0 && a[i] > 0) { const double t = i - 1 + a[i - 1] / (a[i - 1] - a[i]); if (last > 0) o.push_back({ t / sr, sr / (t - last) }); last = t; } return o; }

static void exact()
{
    std::printf("exact\n");
    const Stereo m = music(3);
    { Rig r; r.set(kpower, 0); Stereo o = r.play(m); bool same = o.l == m.l && o.r == m.r; check(same, "power off is the input, bit for bit"); }
    { Rig r; r.set(kmix, 0); Stereo o = r.play(m); double e = 0; const int d = kHbDelay + (int)std::lround(r.e->deck.base); for (size_t i = 60000; i < o.l.size(); ++i) e = std::max(e, (double)std::fabs(o.l[i] - m.l[i - d])); check(e < 1e-6, "mix 0 is the input, delayed", e); std::printf("       dry delay %d samples\n", d); }
    { Rig a, b; for (int p = kb_servo; p < kb_bend; ++p) b.set(p, p == kb_field ? 1.0f : 80.0f); Stereo x = a.play(m), y = b.play(m); check(x.l == y.l && x.r == y.r, "Bend off: the bends change nothing"); }
    { Rig a, b; Stereo x = a.play(m), y = b.play(m); check(x.l == y.l, "two runs are the same"); }
    { Rig a, b; Stereo x = a.play(m, 32), y = b.play(m, 512); double e = 0; for (size_t i = 0; i < x.l.size(); ++i) e = std::max(e, (double)std::fabs(x.l[i] - y.l[i])); check(e < 1e-5, "block size does not matter (32 / 512)", e); }
    { Rig a; a.play(music(2)); a.e->restart(); a.beat = 0; Rig b; Stereo x = a.play(m), y = b.play(m); check(x.l == y.l, "a restart forgets everything"); }
    { Rig r; r.clean(); Stereo s = sine(1000, 1, 0.2f), o = r.play(s); const double g = db(tone(o.l, 1000, 24000, 20000) / 0.2), t3 = db(tone(o.l, 3000, 24000, 20000) / 0.2); check(std::fabs(g) < 1.0, "a new studio reel keeps 1 kHz at its level (dB)", g); check(t3 < -30, "and is clean (3rd harmonic dB)", t3); }
}

static void machinesPart()
{
    std::printf("machines: level dB vs input on music; response at 60 125 250 500 1k 2k 4k 8k 12k rel. 1 kHz\n");
    const Stereo m = music(6); const double in = rms(m.l, 48000) + rms(m.r, 48000);
    const double f[9] = { 60, 125, 250, 500, 1000, 2000, 4000, 8000, 12000 };
    for (int k = 0; k < kMachines; ++k)
    {
        Rig r; r.set(kmachine, (float)k); Stereo o = r.play(m);
        double g[9];
        for (int i = 0; i < 9; ++i) { Rig q; q.set(kmachine, (float)k); for (int p : { kwow, kflutter, kdrops, khiss, kmech, kspread, kscrape }) q.set(p, 0); q.set(kdrive, 0); g[i] = tone(q.play(sine(f[i], 0.7, 0.05f)).l, f[i], 14400, 19200); }
        std::printf("  %-14s %+5.1f dB peak %.2f |", descriptor(kmachine).choices[k].c_str(), db((rms(o.l, 48000) + rms(o.r, 48000)) / in), peakOf(o));
        for (double x : g) std::printf(" %+6.1f", db(x / g[4]));
        std::printf("\n");
        if (!finite(o) || peakOf(o) > 1.0) { check(false, "finite and below full scale", peakOf(o)); }
    }
    std::printf("speakers on VHS SP: level\n");
    for (int k = 0; k < kSpeakers; ++k) { Rig r; r.set(kspeaker, (float)k); Stereo o = r.play(m); std::printf("  %-12s %+5.1f dB\n", descriptor(kspeaker).choices[k].c_str(), db((rms(o.l, 48000) + rms(o.r, 48000)) / in)); }
    std::printf("drive on Ferric: level, 3rd harmonic of a 200 Hz tone at -12 dB\n");
    for (float d : { 0.f, 6.f, 12.f, 20.f, 30.f }) { Rig r; r.set(kmachine, 3).set(kdrive, d); Stereo o = r.play(m); Rig q; q.set(kmachine, 3).set(kdrive, d); for (int p : { kwow, kflutter, kdrops, khiss }) q.set(p, 0); Stereo t = q.play(sine(200, 1, 0.25f)); std::printf("  %4.0f dB: %+5.1f dB, h2 %.1f h3 %.1f h5 %.1f\n", d, db((rms(o.l, 48000) + rms(o.r, 48000)) / in), db(tone(t.l, 400, 24000, 19200) / tone(t.l, 200, 24000, 19200)), db(tone(t.l, 600, 24000, 19200) / tone(t.l, 200, 24000, 19200)), db(tone(t.l, 1000, 24000, 19200) / tone(t.l, 200, 24000, 19200))); }
    { // aliasing: a loud 7 kHz tone, look for what is not a harmonic
        Rig q; q.clean().set(kdrive, 18); Stereo t = q.play(sine(7000, 1, 0.4f)); const double a = db(tone(t.l, 48000 - 7000 * 5, 24000, 19200) / tone(t.l, 7000, 24000, 19200)); check(a < -34, "fold-back of the 5th harmonic (dB)", a); }
}

static void movesPart()
{
    std::printf("moves\n");
    auto rig = [] { Rig r; r.clean(); r.bpm = 120; return r; };
    const int half = 24000;
    { // stop: the pitch falls to nothing over Stop Time, then comes back over Start Time and ends in step
        Rig r = rig(); r.set(kstoptime, 500).set(kstarttime, 300); Stereo s = sine(1000, 6, 0.3f), o; o.l.resize(s.l.size()); o.r = o.l;
        r.run(&s.l[0], &s.r[0], &o.l[0], &o.r[0], 48000); r.set(kkstop, 1); r.run(&s.l[48000], &s.r[48000], &o.l[48000], &o.r[48000], 48000); r.set(kkstop, 0); r.run(&s.l[96000], &s.r[96000], &o.l[96000], &o.r[96000], 192000);
        double f25 = 0; for (auto& q : pitch(o.l)) if (std::fabs(q.first - 1.25) < 0.004) f25 = q.second;
        check(std::fabs(f25 - 500) < 40, "half way through a stop: half the pitch", f25);
        check(rms(o.l, 48000 + 26000, 96000) < 1e-3, "then silence", rms(o.l, 48000 + 26000, 96000));
        double f = 0; for (auto& q : pitch(o.l)) if (q.first > 2.36 && q.first < 2.6) f = std::max(f, q.second); check(f > 1040 && f < 3100, "it races back to the present", f);
        check(r.e->deck.atRest(), "and rests there"); double j = 0; for (size_t i = 1; i < o.l.size(); ++i) j = std::max(j, (double)std::fabs(o.l[i] - o.l[i - 1])); check(j < 0.15, "largest step between samples", j);
    }
    for (int mv = 1; mv < 7; ++mv)
    {
        Rig r = rig(); Stereo s = sine(500, 6, 0.3f), o; o.l.resize(s.l.size()); o.r = o.l;
        r.run(&s.l[0], &s.r[0], &o.l[0], &o.r[0], 2 * 48000); r.set(kkstop + mv - 1, 1); r.run(&s.l[96000], &s.r[96000], &o.l[96000], &o.r[96000], 48000); r.set(kkstop + mv - 1, 0); r.run(&s.l[144000], &s.r[144000], &o.l[144000], &o.r[144000], 144000);
        double sum = 0; int c = 0; for (auto& q : pitch(o.l)) if (q.first > 2.35 && q.first < 2.9) { sum += q.second; ++c; }
        double j = 0; for (size_t i = 1; i < o.l.size(); ++i) j = std::max(j, (double)std::fabs(o.l[i] - o.l[i - 1]));
        std::printf("  %-8s pitch %7.1f Hz, largest step %.3f, rests %d\n", kMoveNames[mv], c ? sum / c : 0.0, j, r.e->deck.atRest());
        check(finite(o) && r.e->deck.atRest(), "comes home"); check(j < 0.24, "without a click", j);
    }
    { Rig r = rig(); for (float st : { -12.f, -5.f, 7.f, 12.f }) { r.set(kvari, st); Stereo o = r.play(sine(440, 2, 0.3f)); double sum = 0, worst = 0; int c = 0; for (auto& q : pitch(o.l)) if (q.first > 0.6) { sum += q.second; ++c; } for (size_t i = 1; i < o.l.size(); ++i) worst = std::max(worst, (double)std::fabs(o.l[i] - o.l[i - 1])); const double cents = 1200 * std::log2(sum / c / 440) - st * 100; std::printf("  varispeed %+.0f: off by %.1f cents, step %.3f, level %.3f\n", st, cents, worst, rms(o.l, 48000)); check(std::fabs(cents) < 12, "varispeed", cents); } r.set(kvari, 0); r.play(sine(440, 1, 0.3f)); check(std::fabs(r.e->deck.lag - r.e->deck.base) < 1.5, "and back", r.e->deck.lag - r.e->deck.base); }
    { // the timer: stop on beat 4 of every bar
        Rig r = rig(); r.set(ktimer, 1).set(ksteplen, 3).set(ksteps, 4).set(kstep04, 1).set(kstoptime, 200); Stereo o = r.play(sine(500, 8, 0.3f));
        double on = 0, off = 0; for (int bar = 1; bar < 4; ++bar) { on += rms(o.l, bar * 96000 + 4000, bar * 96000 + 3 * half - 2000); off += rms(o.l, bar * 96000 + 3 * half + 14000, bar * 96000 + 4 * half - 1000); } check(on / 3 > 0.18 && off / 3 < 0.01, "timer stops on the fourth beat", off / on); }
    { Rig a = rig(), b = rig(); a.set(kauto, 60); b.set(kauto, 60); Stereo s = music(8, 48000, 120); a.play(s); a.beat = 0; Stereo x = a.play(s); b.play(s); b.beat = 0; Stereo y = b.play(s); check(x.l == y.l, "chance repeats with the song"); std::printf("       chance: level %.1f dB\n", db(rms(x.l) / rms(s.l))); }
}

static void wobble()
{
    std::printf("wobble: pitch spread of a 1 kHz tone, percent (standard deviation, largest)\n");
    auto say = [](const char* n, Rig& r) { Stereo o = r.play(sine(1000, 12, 0.3f)); double a = 0, b = 0, w = 0; int c = 0; for (auto& q : pitch(o.l)) if (q.first > 2) { a += q.second; ++c; } a /= c; for (auto& q : pitch(o.l)) if (q.first > 2) { const double d = q.second / a - 1; b += d * d; w = std::max(w, std::fabs(d)); } std::printf("  %-34s %.2f %%  %.2f %%\n", n, 100 * std::sqrt(b / c), 100 * w); return 100 * std::sqrt(b / c); };
    auto one = [&](const char* n, std::vector<std::pair<int, float>> k) { Rig r; r.clean().set(kwear, 100).set(kmachine, 11); r.set(khiss, 0).set(kdrops, 0); for (auto& q : k) r.set(q.first, q.second); return say(n, r); };
    check(one("nothing", {}) < 0.03, "steady when it should be"); one("wow 30", { { kwow, 30 } }); one("wow 60", { { kwow, 60 } }); one("wow 100", { { kwow, 100 } }); one("flutter 25", { { kflutter, 25 } }); one("flutter 60", { { kflutter, 60 } }); one("flutter 100", { { kflutter, 100 } });
    one("scrape 15", { { kscrape, 15 } }); one("scrape 100", { { kscrape, 100 } }); one("melt 40", { { kmelt, 40 } }); one("melt 100", { { kmelt, 100 } }); one("chew 100", { { kchew, 100 } }); one("tear 100", { { ktear, 100 } }); one("default", { { kwow, 30 }, { kflutter, 25 }, { kscrape, 15 }, { kspread, 20 } });
    for (int k : { 2, 10, 13, 16, 17 }) { Rig r; r.set(kmachine, (float)k).set(khiss, 0).set(kdrops, 0).set(kmech, 0); say(descriptor(kmachine).choices[k].c_str(), r); }
}

static void noise()
{
    std::printf("noise, always on, no input (dBFS)\n");
    Stereo q; q.l.assign(96000, 0); q.r = q.l;
    for (int k = 0; k < kMachines; ++k) { Rig r; r.set(kmachine, (float)k).set(kwhen, 2); Stereo o = r.play(q); Rig z; z.set(kmachine, (float)k).set(kwhen, 2).set(khiss, 100); Stereo p = z.play(q); std::printf("  %-14s default %.1f   hiss 100: %.1f\n", descriptor(kmachine).choices[k].c_str(), db(rms(o.l, 24000)), db(rms(p.l, 24000))); }
    for (int p : { khum, kcrackle, ksnow, kbuzz, kmech }) { for (float a : { 30.f, 100.f }) { Rig r; r.clean().set(kwear, 100).set(kwhen, 2).set(p, a); Stereo o = r.play(q); std::printf("  %-10s %3.0f: %.1f dB rms, peak %.1f\n", descriptor(p).name.c_str(), a, db(rms(o.l, 24000)), db(peakOf(o))); } }
    { Rig r; Stereo o = r.play(q); check(rms(o.l) < 1e-6, "With Music: silent while nothing plays", rms(o.l)); }
    { Rig r; r.set(khiss, 60); Stereo m = music(3), s = m; for (size_t i = 96000; i < s.l.size(); ++i) s.l[i] = s.r[i] = 0; Stereo o = r.play(s); std::printf("  hiss 60, tail after the music: %.1f dB at once, %.1f after 0.9 s\n", db(rms(o.l, 98000, 104000)), db(rms(o.l, 139000, 143000))); }
    const Stereo m = music(6); const double in = rms(m.l, 48000);
    for (int p : { kdrops, kchew, ktracking, kghost, ksideb, klayers, kmagnet, ksag, kagc, kazimuth, kpcm, kdouble, kecho, kroom, ksnow }) for (float a : { 40.f, 100.f }) { Rig r; r.bpm = 90; r.set(p, std::min(a, descriptor(p).max)); Stereo o = r.play(m); std::printf("  %-10s %3.0f: %+.1f dB, peak %.2f\n", descriptor(p).name.c_str(), a, db(rms(o.l, 48000) / in), peakOf(o)); if (!finite(o) || peakOf(o) > 1) check(false, "finite and below full scale"); }
}

static void space()
{
    std::printf("space: long loops stay bounded\n");
    const Stereo m = music(4);
    auto longRun = [&](const char* n, std::vector<std::pair<int, float>> k) { Rig r; r.bpm = 90; for (auto& q : k) r.set(q.first, q.second); double p = 0; bool ok = true; Stereo o; for (int i = 0; i < 20; ++i) { o = r.play(m); p = std::max(p, peakOf(o)); ok = ok && finite(o); } check(ok && p <= 1.0, n, p); Stereo z; z.l.assign(48000 * 6, 0); z.r = z.l; o = r.play(z); std::printf("       6 s after: %.1f dB\n", db(rms(o.l, 240000))); };
    longRun("layers 95, 80 s", { { klayers, 95 }, { klayerlen, 1 } }); longRun("echo repeats 100, 80 s", { { kecho, 100 }, { kechofb, 100 }, { kheads, 2 } }); longRun("ping-pong 100", { { kecho, 100 }, { kechofb, 100 }, { kheads, 3 } });
    longRun("room 100, largest", { { kroom, 100 }, { krsize, 100 }, { krtone, 100 }, { krwobble, 100 } }); longRun("all of it", { { klayers, 90 }, { kecho, 90 }, { kechofb, 95 }, { kroom, 90 }, { krsize, 90 }, { kcopies, 8 }, { kdrive, 24 }, { kagc, 100 } });
    { Rig r; r.clean().set(kecho, 100).set(kechotime, 2).set(kechofb, 0); Stereo s; s.l.assign(48000, 0); s.r = s.l; s.l[24000] = s.r[24000] = 0.5f; Stereo o = r.play(s); int at = 0; float p = 0; for (int i = 30000; i < 48000; ++i) if (std::fabs(o.l[i]) > p) { p = std::fabs(o.l[i]); at = i; } int d0 = 0; p = 0; for (int i = 23000; i < 26000; ++i) if (std::fabs(o.l[i]) > p) { p = std::fabs(o.l[i]); d0 = i; } check(std::abs(at - d0 - 12000) < 90, "the echo of an eighth is an eighth late (samples)", at - d0); }
}

static void bent()
{
    std::printf("bent: level change on music and difference from unbent\n");
    const Stereo m = music(6); Rig a; const Stereo base = a.play(m);
    for (int p = kb_servo; p < kb_field; ++p) for (int f = 0; f < 3; ++f) { Rig r; r.set(p, 100).set(kb_field, (float)f).set(kb_bend, 1); Stereo o = r.play(m); double d = 0; for (size_t i = 48000; i < o.l.size(); ++i) d += (o.l[i] - base.l[i]) * (double)(o.l[i] - base.l[i]); d = std::sqrt(d / (o.l.size() - 48000)); std::printf("  %-10s field %d: %+.1f dB, peak %.2f, difference %.1f dB\n", descriptor(p).name.c_str(), f, db(rms(o.l, 48000) / rms(base.l, 48000)), peakOf(o), db(d / rms(base.l, 48000))); if (!finite(o) || peakOf(o) > 1 || d < 0.01) check(false, "audible, finite"); }
}

static void bankPart()
{
    std::printf("bank: level vs input on two kinds of music\n");
    const Stereo m = music(8, 48000, 90), h = music(8, 48000, 140, 0.18f); double worst = 0;
    for (const Program& p : bank()) { Rig r; r.bpm = 90; r.program(p); Stereo o = r.play(m); Rig q; q.bpm = 140; q.program(p); Stereo u = q.play(h); const double a = db((rms(o.l, 48000) + rms(o.r, 48000)) / (rms(m.l, 48000) + rms(m.r, 48000))), b = db((rms(u.l, 48000) + rms(u.r, 48000)) / (rms(h.l, 48000) + rms(h.r, 48000))); std::printf("  %-24s %+5.1f %+5.1f peak %.2f\n", p.name, a, b, peakOf(o)); if (!finite(o) || !finite(u) || peakOf(o) > 1) check(false, p.name); worst = std::max(worst, std::fabs(a)); }
}

static void stress()
{
    std::printf("stress: random settings, random blocks, bad input\n");
    uint32_t q = 99; auto rnd = [&] { q ^= q << 13; q ^= q >> 17; q ^= q << 5; return (q >> 8) / 16777216.0f; };
    double worst = 0; bool ok = true; float full = 0;
    for (float sr : { 44100.f, 48000.f, 96000.f, 22050.f })
    {
        Rig r; r.sr = sr; r.e->prepare(sr); std::vector<float> a(512), b(512), c(512), d(512);
        for (int k = 0; k < 9000; ++k)
        {
            if (k % 7 == 0) for (int j = 0; j < 1 + (k % 49 == 0 ? 60 : 3); ++j) { const int p = (int)(rnd() * kLive0); r.v[p] = descriptor(p).toPlain(rnd() < 0.2f ? (rnd() < 0.5f ? 0.f : 1.f) : rnd()); } r.e->set(r.v);
            if (k % 1501 == 1500) r.e->restart();
            const int n = 1 + (int)(rnd() * 511); const int kind = (k / 300) % 6;
            for (int i = 0; i < n; ++i) { a[i] = kind == 0 ? rnd() * 2 - 1 : kind == 1 ? 0 : kind == 2 ? (rnd() < 0.01 ? 50.f : 0) : kind == 3 ? 1.0f : 0.4f * std::sin(k * 0.1f + i * 0.05f); b[i] = -a[i]; }
            if (k % 997 == 0) a[0] = NAN;
            if (k % 991 == 0) b[0] = INFINITY;
            r.bpm = k % 500 < 20 ? 20 + rnd() * 380 : 120; if (k % 777 == 0) r.beat = rnd() * 1000 - 20;
            if (r.v[kpower] > 0.5f) { r.e->process(a.data(), b.data(), c.data(), d.data(), n, r.bpm, k % 400 > 100, r.beat); }
            else { for (int i = 0; i < n; ++i) { if (!std::isfinite(a[i])) a[i] = 0; if (!std::isfinite(b[i])) b[i] = 0; } r.e->process(a.data(), b.data(), c.data(), d.data(), n, r.bpm, false, 0); }
            r.beat += n / (double)sr * r.bpm / 60;
            full = kind != 2 && r.v[kpower] > 0.5f && r.v[kmix] > 99.5f ? full + n / sr : 0;      // seconds at full mix
            const double lim = std::pow(10, 12.0 / 20) * 1.02; for (int i = 0; i < n; ++i) { if (!std::isfinite(c[i]) || !std::isfinite(d[i])) { if (ok) std::printf("  not finite at %d\n", k); ok = false; } else if (kind != 2 && full > 0.4f) worst = std::max(worst, (double)std::fabs(c[i]) / lim); }
            if (!ok) break;
        }
    }
    check(ok, "always finite"); check(worst <= 1.0, "never above the ceiling at full mix", worst);
}

static void cpu()
{
    std::printf("cpu (this computer, percent of one core at 48 kHz, block 128)\n");
    const Stereo m = music(10);
    auto t = [&](const char* n, std::vector<std::pair<int, float>> k) { Rig r; for (auto& q : k) r.set(q.first, q.second); r.play(m); auto a = std::chrono::steady_clock::now(); r.play(m); r.play(m); const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count(); std::printf("  %-28s %.2f %%\n", n, s / 20 * 100); return s / 20 * 100; };
    t("default", {}); t("varispeed", { { kvari, 5 } }); t("everything", { { kdouble, 80 }, { kecho, 60 }, { kheads, 2 }, { kroom, 50 }, { kghost, 40 }, { ksideb, 40 }, { klayers, 50 }, { ktracking, 50 }, { ksnow, 40 }, { khum, 30 }, { kcrackle, 30 }, { kpcm, 40 }, { kspeaker, 1 }, { knr, 40 }, { kcopies, 4 }, { ktone, 30 }, { kvari, 5 }, { kazimuth, 40 }, { klowcut, 20 }, { kb_bend, 1 }, { kb_comb, 50 }, { kb_over, 40 }, { kb_shuffle, 50 }, { kb_leak, 40 } });
}

// probe render <file> <program ...>: 16 beats of the test music through each program, raw stereo floats, dry first
static void render(int n, char** a)
{
    const Stereo m = music(10.667, 48000, 90);
    FILE* f = std::fopen(a[0], "wb");
    auto put = [&](const Stereo& s) { for (size_t i = 0; i < s.l.size(); ++i) { std::fwrite(&s.l[i], 4, 1, f); std::fwrite(&s.r[i], 4, 1, f); } };
    put(m);
    for (int k = 1; k < n; ++k) for (const Program& p : bank()) if (!std::strcmp(p.name, a[k])) { Rig r; r.bpm = 90; r.program(p); put(r.play(m)); }
    std::fclose(f);
}

int main(int argc, char** argv)
{
    const std::string a = argc > 1 ? argv[1] : "exact";
    if (a == "render") { render(argc - 2, argv + 2); return 0; }
    if (a == "exact") exact(); else if (a == "machines") machinesPart(); else if (a == "moves") movesPart(); else if (a == "wobble") wobble(); else if (a == "noise") noise();
    else if (a == "space") space(); else if (a == "bent") bent(); else if (a == "bank") bankPart(); else if (a == "stress") stress(); else if (a == "cpu") cpu(); else return 2;
    return bad;
}
