// Morphz engine: voices (64 partials + 16 noise bands each), the morph, envelopes and the effects.
// No allocation, locks, files or logging anywhere in here; buffers are members sized in the constructor.
//
// How a voice works. Every 64 samples (a "tick") it works out where each partial should be: the four sources are
// read at the note's own time (two neighbouring frames each), mixed by the puck's weights in the square-root domain
// and squared, so a partial that only one source has fades in gently instead of being crossfaded at full level, and
// the partial frequencies are the weighted mix of the sources' ratios. Between ticks the 64 partials are rotating
// phasors (4 at a time, vector code) whose levels ramp linearly to the new targets, so nothing steps.
// Slower things (tilt, vowel, stretch, drift, pan, the per-note source tables) are refreshed every 8th tick.
#pragma once
#include "mz_models.h"
#include "mz_params.h"
#include <algorithm>
#include <array>
#include <vector>

namespace mz {
constexpr int TICK = 64, SLOW = 8, MAXV = 12;
constexpr float kNoiseCal = 3.0f;   // makes a noise band of level 1 about as loud as a partial of level 1
constexpr float kPi = 3.14159265358979f, kTwoPi = 6.28318530717959f;
typedef float v4 __attribute__((vector_size(16), aligned(4)));
typedef std::array<float, Count> Patch;

inline float clampf(float x, float lo, float hi) { return x < hi ? (x > lo ? x : lo) : hi; } // NaN comes out as hi
inline float sat(float x) { return clampf(x, 0.0f, 1.0f); }
inline float lerp(float a, float b, float t) { return a + t * (b - a); }
inline float softClip(float x) {
    x = clampf(x, -1.5f, 1.5f);
    return x - (4.0f / 27.0f) * x * x * x; // reaches 1.0 at 1.5, slope 1 at 0
}
// sin and cos of an angle in [0, pi], good to a few parts in a million (no table, vector friendly).
inline void sinCos(float a, float& s, float& c) {
    float b = a > 0.5f * kPi ? kPi - a : a, b2 = b * b;
    s = b * (1.0f + b2 * (-1.0f / 6 + b2 * (1.0f / 120 + b2 * (-1.0f / 5040 + b2 * (1.0f / 362880)))));
    float d = 0.5f * kPi - b, d2 = d * d;
    float cc = d * (1.0f + d2 * (-1.0f / 6 + d2 * (1.0f / 120 + d2 * (-1.0f / 5040 + d2 * (1.0f / 362880)))));
    c = a > 0.5f * kPi ? -cc : cc;
}
inline float fastSin(float phase01) { // sin(2 pi phase), parabolic, within about 0.1 %
    float u = 2.0f * (phase01 - std::floor(phase01)) - 1.0f;      // -1 .. 1, where sin(2 pi phase) = -sin(pi u)
    float y = 4.0f * u * (1.0f - std::fabs(u));
    return -(0.225f * (y * std::fabs(y) - y) + y);
}

// ---- what the parameters mean, worked out once a block -----------------------------------------------------
struct Env { float atk, dec, sus, rel; };
struct Ctl {
    float sr = 44100, gain = 0.5f;
    float x = 0.5f, y = 0.5f, size = 0, rot = 0, pathInc = 0; // pathInc: cycles per tick
    int path = 0, trig = 0;
    float globalPhase = 0;                                    // 0 .. 1; Drift and Steps: 0 .. kCycleWrap
    float bright = 0, formant = 0, speed = 1;
    int model[4] = {0, 0, 0, 0};
    float level[4] = {1, 1, 1, 1}, tune[4] = {1, 1, 1, 1}, tone[4] = {0, 0, 0, 0};
    float oddEven = 0, stretch = 0, drift = 0, spread = 0;
    float cutoff = 1, peak = 0, fenv = 0, fkey = 0.5f, vowel = 0, vowelMix = 0, noise = 1, noiseTone = 0;
    Env amp{}, mod{};
    float lfoInc = 0, vibrato = 0, wobble = 0, lfoDelayTicks = 0;
    float envX = 0, envY = 0, velBright = 0, velLevel = 0;
    float glide = 0, bendRange = 2, fine = 0;
    int wheelDest = 0, touchDest = 0;
    float wheelAmt = 0, touchAmt = 0;
    int limit = 8;
    bool mono = false, legato = false;
};
struct Controls { float bend = 0, wheel = 0, pressure = 0; bool pedal = false; };

inline float envCoef(float ms, float sr) { return 1.0f - std::exp(-float(TICK) / (sr * 0.001f * ms * 0.35f)); }

// Drift and Steps are not the same in every cycle: they need a phase that goes on counting (0 .. kCycleWrap), where the
// closed paths only need the place in the cycle. 1000 is even and a whole number of turns for each of Drift's
// sines, so Drift is continuous where the counter starts over as well.
constexpr int kCycleWrap = 1000;
inline bool endlessPath(int path) { return path == 8 || path == 9; }

inline void pathPoint(int path, float ph, float& px, float& py) {
    float s = fastSin(ph), c = fastSin(ph + 0.25f);
    switch (path) {
    case 1: px = c; py = s; break;                                             // Circle
    case 2: px = s; py = fastSin(2 * ph); break;                               // Eight
    case 3: px = clampf(1.7f * c, -1, 1); py = clampf(1.7f * s, -1, 1); break; // Corners (a rounded square)
    case 4: px = s; py = s; break;                                             // Diagonal
    case 5: px = s; py = 0; break;                                             // Sweep X
    case 6: px = 0; py = s; break;                                             // Sweep Y
    case 7: { float r = std::fabs(fastSin(0.5f * ph)); px = r * fastSin(3 * ph + 0.25f); py = r * fastSin(3 * ph); break; }
    case 8: px = 0.6f * fastSin(ph) + 0.4f * fastSin(2.618f * ph + 0.16f);     // Drift: never quite repeats
            py = 0.6f * fastSin(1.414f * ph + 0.32f) + 0.4f * fastSin(0.618f * ph + 0.08f); break;
    case 9: { uint32_t k = uint32_t(int(std::floor(ph * 4.0f)) * 2654435761u); k ^= k >> 15; k *= 2246822519u; k ^= k >> 13;
              px = k & 1 ? 1.0f : -1.0f; py = k & 2 ? 1.0f : -1.0f; break; }   // Steps: a corner per quarter cycle
    default: px = py = 0;
    }
}

struct Shared {          // tables every voice reads
    const Library* lib = nullptr;
    float filt[257];     // spectral filter response over -6 .. +6 octaves round the cutoff
    float filtPeak = -1;
    v4 na1[NB / 4], na2[NB / 4], na3[NB / 4];   // noise band filters
    float bandGain[NB];
    float builtSr = 0;
    void setup(float sr, float peak) {
        if (peak != filtPeak) {
            filtPeak = peak;
            for (int i = 0; i <= 256; i++) {
                float d = (i - 128) * (6.0f / 128);
                float lp = 1.0f / std::sqrt(1.0f + std::pow(2.0f, 8.0f * d));           // 24 dB an octave
                float bump = 1.0f + 7.0f * peak * std::exp(-0.5f * (d + 0.08f) * (d + 0.08f) / 0.03f);
                filt[i] = lp * bump;
            }
        }
        if (sr != builtSr) {
            builtSr = sr;
            for (int b = 0; b < NB; b++) {
                float hz = std::fmin(noiseBandHz(b), 0.42f * sr);
                float g = std::tan(kPi * hz / sr), k = 1.0f / 2.4f;
                float a1 = 1.0f / (1.0f + g * (g + k));
                na1[b / 4][b % 4] = a1;
                na2[b / 4][b % 4] = g * a1;
                na3[b / 4][b % 4] = g * g * a1;
                bandGain[b] = kNoiseCal * std::sqrt(1000.0f / hz) * std::sqrt(sr / 44100.0f);
            }
        }
    }
};

struct Voice {
    int note = -1, ch = 0, left = 0, slowAt = 0, groups = 0, index = 0;
    bool down = false, held = false, releasing = false, fresh = true;
    unsigned stamp = 0;
    float vel = 1, pitch = 60, target = 60, time = 0, ampEnv = 0, modEnv = 0, lfoPhase = 0, lfoAge = 0, pathPhase = 0;
    int ampStage = 0, modStage = 0;
    float px = 0.5f, py = 0.5f, level = 0;   // where this voice is on the square, its loudness (for the display)
    uint32_t rng = 1;
    // per-note source tables (square roots of levels)
    int srcModel[4] = {-1, -1, -1, -1};
    float srcTone[4] = {0, 0, 0, 0}, srcFormant[4] = {0, 0, 0, 0}, srcPitch = -1;
    alignas(16) float S[4][NF][NP];
    alignas(16) float N[4][NF][NB];
    alignas(16) float x[NP], y[NP], rc[NP], rs[NP], aL[NP], aR[NP], dL[NP], dR[NP];
    alignas(16) float slow[NP], mulF[NP], panL[NP], panR[NP], lfHz[NP], amp[NP], driftPh[NP], driftInc[NP];
    alignas(16) float n1[NB], n2[NB], gL[NB], gR[NB], dgL[NB], dgR[NB];
    bool noiseOn = false;

    bool active() const { return note >= 0; }

    void buildSource(const Shared& sh, const Ctl& c, int s, float f0) {
        const Model& mo = sh.lib->m[c.model[s]];
        float shift = std::exp2(-c.formant / 12.0f);
        for (int f = 0; f < NF; f++) {
            for (int h = 0; h < NP; h++) {
                float a = mo.fr[f].amp[h];
                if (a <= 0) { S[s][f][h] = 0; continue; }
                float r = mo.ratio[h];
                a *= envRead(mo.fr[f].env, envPos(f0 * r * shift));
                a *= std::exp2(c.tone[s] * std::log2(r < 0.25f ? 0.25f : r));   // tone: +-6 dB an octave from the note
                S[s][f][h] = std::sqrt(a);
            }
            for (int b = 0; b < NB; b++) N[s][f][b] = std::sqrt(mo.fr[f].noise[b]);
        }
        srcModel[s] = c.model[s];
        srcTone[s] = c.tone[s];
        srcFormant[s] = c.formant;
    }

    void start(const Shared& sh, const Ctl& c, int n, int channel, int velocity, unsigned order, float from, bool tie) {
        bool wasActive = active(), moved = note != n;
        note = n; ch = channel; stamp = order;
        vel = velocity / 127.0f;
        down = held = true; releasing = false;
        target = float(n);
        pitch = c.glide > 0 && from >= 0 ? from : float(n);
        if (tie && wasActive) return;                 // legato: the envelopes and the note's time carry on
        time = 0; lfoAge = 0; pathPhase = 0;
        ampStage = modStage = 0;
        if (!wasActive) {                             // a new voice starts from silence; a re-struck one keeps ringing
            float scatter = 0;
            for (int s = 0; s < 4; s++) scatter = std::fmax(scatter, sh.lib->m[c.model[s]].phaseRand * (c.level[s] > 0 ? 1.0f : 0.0f));
            rng = 0x9E3779B9u * (order + 1) + 12345u;
            for (int h = 0; h < NP; h++) {
                rng = rng * 1664525u + 1013904223u;
                float ph = scatter * (rng >> 8) * (1.0f / 16777216.0f);
                x[h] = fastSin(ph); y[h] = fastSin(ph + 0.25f);
                aL[h] = aR[h] = dL[h] = dR[h] = 0; amp[h] = 0;
                rc[h] = 1; rs[h] = 0;
                rng = rng * 1664525u + 1013904223u;
                driftPh[h] = (rng >> 8) * (1.0f / 16777216.0f);
                rng = rng * 1664525u + 1013904223u;
                driftInc[h] = (0.05f + 0.35f * (rng >> 8) * (1.0f / 16777216.0f));
                slow[h] = 0; mulF[h] = 1; panL[h] = panR[h] = 0.7071f; lfHz[h] = 10;
            }
            for (int b = 0; b < NB; b++) n1[b] = n2[b] = gL[b] = gR[b] = dgL[b] = dgR[b] = 0;
            ampEnv = modEnv = 0; lfoPhase = 0; groups = 0; noiseOn = false;
            srcPitch = -1;
            for (int s = 0; s < 4; s++) srcModel[s] = -1;
            fresh = true;
        }
        if (moved) fresh = true;                      // another note: its source tables are built at once
        left = 0; slowAt = 0;
    }
    void off(bool pedal) {
        down = false;
        if (!pedal) { held = false; releasing = true; ampStage = modStage = 3; }
    }
    void kill() { note = -1; down = held = false; }

    static void stepEnv(float& v, int& stage, const Env& e, bool sustainHeld) {
        if (stage == 0) { v += (1.05f - v) * e.atk; if (v >= 1) { v = 1; stage = 1; } }
        else if (stage == 1) v += (e.sus - v) * e.dec;
        else v -= v * e.rel + 1e-5f;
        if (v < 0) v = 0;
        (void)sustainHeld;
    }

    // Where in time a source is: its frame pair and the blend between them.
    static void framePos(const Model& mo, float t, int& f, float& frac) {
        if (mo.loop && t > mo.t[4]) {             // swing between frames 2 and 4
            float span = mo.t[4] - mo.t[2], u = std::fmod(t - mo.t[4], 2 * span);
            t = u < span ? mo.t[4] - u : mo.t[2] + (u - span);
        }
        if (t >= mo.t[4]) { f = 3; frac = 1; return; }
        f = t < mo.t[1] ? 0 : t < mo.t[2] ? 1 : t < mo.t[3] ? 2 : 3;
        float u = (t - mo.t[f]) / (mo.t[f + 1] - mo.t[f]);
        frac = u * u * (3 - 2 * u) * 0.5f + u * 0.5f;      // a little ease in and out between frames
    }

    void slowTick(const Shared& sh, const Ctl& c, const Controls& k, const float* ratio, float f0) {
        // one source table a pass at most (a new note builds all four)
        for (int s = 0, built = 0; s < 4; s++)
            if (srcModel[s] != c.model[s] || srcTone[s] != c.tone[s] || srcFormant[s] != c.formant ||
                std::fabs(srcPitch - target) > 0.01f) {
                buildSource(sh, c, s, 440.0f * std::exp2((target - 69) / 12.0f));
                if (!fresh && ++built) break;
            }
        srcPitch = target;
        float tilt = c.bright + c.velBright * (vel - 0.7f) * 1.4f;
        if (c.wheelDest == 3) tilt += c.wheelAmt * k.wheel;
        if (c.touchDest == 3) tilt += c.touchAmt * k.pressure;
        tilt = clampf(tilt, -1.5f, 1.5f) * 0.75f;         // octaves of level per octave of frequency (4.5 dB at 100 %)
        float odd = c.oddEven < 0 ? 1.0f : 1.0f - c.oddEven, even = c.oddEven > 0 ? 1.0f : 1.0f + c.oddEven;
        float B = c.stretch * std::fabs(c.stretch) * 0.0016f;
        float vpos = c.vowel * 4.0f;
        int v0 = std::min(3, int(vpos));
        float vf = vpos - v0, nyq = 0.45f * c.sr;
        float slowDt = float(TICK * SLOW) / c.sr;
        for (int h = 0; h < NP; h++) {
            float r = ratio[h];
            float lr = std::log2(r < 0.25f ? 0.25f : r);
            driftPh[h] += driftInc[h] * slowDt;
            if (driftPh[h] > 1) driftPh[h] -= 1;
            float cents = c.drift * 14.0f * fastSin(driftPh[h]);
            float st = B >= 0 ? std::sqrt(1.0f + B * r * r) : 1.0f / std::sqrt(1.0f - B * r * r);
            mulF[h] = st * (1.0f + cents * 0.00057779f);
            float hz = f0 * r * mulF[h];
            lfHz[h] = std::log2(hz < 10 ? 10.0f : hz);
            float g = std::exp2(tilt * lr) * (h & 1 ? even : odd);
            if (c.vowelMix > 0) {
                float p = envPos(hz);
                g *= lerp(1.0f, lerp(envRead(sh.lib->vowel[v0], p), envRead(sh.lib->vowel[v0 + 1], p), vf), c.vowelMix);
            }
            if (hz > nyq) g = 0;
            slow[h] = g;
            // partials fan out left and right alternately, wider the higher they are; the fundamental stays centred
            float pan = h == 0 ? 0.0f : c.spread * (h & 1 ? 1.0f : -1.0f) * std::fmin(1.0f, 0.35f + 0.05f * h);
            panL[h] = std::sqrt(0.5f * (1.0f - pan));
            panR[h] = std::sqrt(0.5f * (1.0f + pan));
        }
    }

    void tick(const Shared& sh, const Ctl& c, const Controls& k) {
        const float dt = float(TICK) / c.sr;
        // pitch
        if (pitch != target) {
            float step = c.glide > 0 ? dt * 1000.0f / c.glide * std::fmax(1.0f, std::fabs(target - pitch)) : 1e9f;
            pitch = std::fabs(target - pitch) <= step ? target : pitch + (target > pitch ? step : -step);
        }
        lfoPhase += c.lfoInc;
        if (lfoPhase > 1) lfoPhase -= 1;
        lfoAge += 1;
        float lfo = fastSin(lfoPhase) * (c.lfoDelayTicks > 0 ? sat(lfoAge / c.lfoDelayTicks) : 1.0f);
        float vib = c.vibrato;
        if (c.wheelDest == 0) vib += c.wheelAmt * k.wheel;
        if (c.touchDest == 0) vib += c.touchAmt * k.pressure;
        stepEnv(ampEnv, ampStage, c.amp, held);
        stepEnv(modEnv, modStage, c.mod, held);
        // where on the square
        float ph = c.trig == 0 ? c.globalPhase : pathPhase;
        if (c.trig != 0) {
            pathPhase += c.pathInc;
            if (c.trig == 2 && pathPhase > 1) pathPhase = 1;
        }
        float qx, qy;
        pathPoint(c.path, ph, qx, qy);
        float cr = fastSin(c.rot + 0.25f), sr = fastSin(c.rot);
        float tx = c.x + 0.5f * c.size * (qx * cr - qy * sr) + c.envX * modEnv;
        float ty = c.y + 0.5f * c.size * (qx * sr + qy * cr) + c.envY * modEnv;
        if (c.wheelDest == 1) tx += c.wheelAmt * k.wheel;
        if (c.wheelDest == 2) ty += c.wheelAmt * k.wheel;
        if (c.touchDest == 1) tx += c.touchAmt * k.pressure;
        if (c.touchDest == 2) ty += c.touchAmt * k.pressure;
        tx = sat(tx); ty = sat(ty);
        if (fresh) { px = tx; py = ty; }
        px += 0.25f * (tx - px); py += 0.25f * (ty - py);      // about 6 ms: steps and jumps become quick slides
        float w[4] = {(1 - px) * py, px * py, (1 - px) * (1 - py), px * (1 - py)};   // A top left, B top right, C, D
        float wsum = 0, tune = 0;
        for (int s = 0; s < 4; s++) { w[s] *= c.level[s]; wsum += w[s]; }
        float lvl = wsum;                                        // sources turned down make the corner quieter
        if (wsum < 1e-6f) { wsum = 1; }
        alignas(16) float ratio[NP];
        alignas(16) float acc[NP];
        alignas(16) float nacc[NB];
        for (int h = 0; h < NP; h++) ratio[h] = acc[h] = 0;
        for (int b = 0; b < NB; b++) nacc[b] = 0;
        time += dt * c.speed;
        for (int s = 0; s < 4; s++) {
            float ws = w[s] / wsum;
            if (ws <= 0) continue;
            const Model& mo = sh.lib->m[c.model[s]];
            tune += ws * c.tune[s];
            int f; float fr;
            framePos(mo, time, f, fr);
            float c0 = ws * (1 - fr), c1 = ws * fr;
            if (srcModel[s] >= 0) {
                const float *a = S[s][f], *b = S[s][f + 1];
                for (int h = 0; h < NP; h++) acc[h] += c0 * a[h] + c1 * b[h];
                const float *na = N[s][f], *nb = N[s][f + 1];
                for (int q = 0; q < NB; q++) nacc[q] += c0 * na[q] + c1 * nb[q];
            }
            const float* r = mo.ratio;
            for (int h = 0; h < NP; h++) ratio[h] += ws * r[h];
        }
        float semis = pitch + k.bend * c.bendRange + c.fine + vib * lfo;
        float f0 = 440.0f * std::exp2((semis - 69.0f) / 12.0f) * tune;
        if (slowAt-- <= 0 || fresh) { slowTick(sh, c, k, ratio, f0); slowAt = SLOW - 1; }
        if (fresh) {     // the tables were not there yet for the mix above: do it again now
            fresh = false;
            time -= dt * c.speed;
            left = 0;
            tick(sh, c, k);
            return;
        }
        // spectral filter (log2 of its cutoff in Hz); fully open it costs nothing
        bool filtering = c.cutoff < 0.995f || c.fenv < 0;
        float lfc = 5.32f + c.cutoff * 9.0f + c.fkey * (pitch - 60.0f) / 12.0f + c.fenv * modEnv * 7.0f + c.wobble * lfo * 2.0f;
        if (c.wheelDest == 4) lfc += c.wheelAmt * k.wheel * 5.0f;
        if (c.touchDest == 4) lfc += c.touchAmt * k.pressure * 5.0f;
        float velGain = 1.0f - c.velLevel * (1.0f - vel * std::sqrt(vel));
        float g = c.gain * ampEnv * velGain * lvl;
        const float w0 = kTwoPi / c.sr, inv = 1.0f / TICK;
        float sum = 0;
        int top = -1;
        for (int h = 0; h < NP; h++) {
            float a = acc[h] * acc[h] * slow[h] * g;
            if (filtering) {
                float d = (lfHz[h] - lfc + 6.0f) * (128.0f / 6.0f);
                d = clampf(d, 0.0f, 255.99f);
                int i = int(d);
                a *= sh.filt[i] + (d - i) * (sh.filt[i + 1] - sh.filt[i]);
            }
            float ang = w0 * f0 * ratio[h] * mulF[h];
            if (ang > 0.92f * kPi) { ang = 0.92f * kPi; a = 0; }
            sinCos(ang, rs[h], rc[h]);
            // keep each phasor's length at 1 (one Newton step)
            float m2 = x[h] * x[h] + y[h] * y[h], fix = 1.5f - 0.5f * m2;
            x[h] *= fix; y[h] *= fix;
            if (a < 1e-6f) a = 0;
            amp[h] = a;
            float tl = a * panL[h], tr = a * panR[h];
            dL[h] = (tl - aL[h]) * inv; dR[h] = (tr - aR[h]) * inv;
            sum += a;
            if (a > 0 || aL[h] > 1e-7f || aR[h] > 1e-7f) top = h;
            else { aL[h] = aR[h] = dL[h] = dR[h] = 0; }
        }
        groups = (top + 4) / 4;
        // noise bands
        float nsum = 0;
        float ng = c.noise * g;
        for (int b = 0; b < NB; b++) {
            float a = nacc[b] * nacc[b] * ng * sh.bandGain[b] * std::exp2(c.noiseTone * (b - 7.5f) * 0.25f);
            if (a < 1e-6f) a = 0;
            float pan = c.spread * (b & 1 ? 0.6f : -0.6f);
            float tl = a * std::sqrt(0.5f * (1 - pan)), tr = a * std::sqrt(0.5f * (1 + pan));
            dgL[b] = (tl - gL[b]) * inv; dgR[b] = (tr - gR[b]) * inv;
            nsum += a + gL[b] + gR[b];
        }
        if (nsum > 0) noiseOn = true;
        else if (noiseOn) { noiseOn = false; for (int b = 0; b < NB; b++) n1[b] = n2[b] = gL[b] = gR[b] = dgL[b] = dgR[b] = 0; }
        level = sum + nsum;
        // done? released and faded out, or released after a struck sound has rung out
        bool silent = top < 0 && nsum <= 0;
        if (releasing && (ampEnv < 2e-4f || (silent && time > 0.3f))) {
            float rest = 0;
            for (int h = 0; h < NP; h++) rest += aL[h] + aR[h];
            for (int b = 0; b < NB; b++) rest += gL[b] + gR[b];
            if (rest < 1e-5f) { kill(); return; }
            for (int h = 0; h < NP; h++) { dL[h] = -aL[h] * inv; dR[h] = -aR[h] * inv; }   // one last ramp to nothing
            for (int b = 0; b < NB; b++) { dgL[b] = -gL[b] * inv; dgR[b] = -gR[b] * inv; }
            ampEnv = 0;
        }
    }

    void partials(float* outL, float* outR, int n) {
        v4 accL[TICK], accR[TICK];
        for (int i = 0; i < n; i++) accL[i] = accR[i] = v4{0, 0, 0, 0};
        for (int g = 0; g < groups; g++) {
            v4 X, Y, C, Sn, AL, AR, DL, DR;
            std::memcpy(&X, x + 4 * g, 16); std::memcpy(&Y, y + 4 * g, 16);
            std::memcpy(&C, rc + 4 * g, 16); std::memcpy(&Sn, rs + 4 * g, 16);
            std::memcpy(&AL, aL + 4 * g, 16); std::memcpy(&AR, aR + 4 * g, 16);
            std::memcpy(&DL, dL + 4 * g, 16); std::memcpy(&DR, dR + 4 * g, 16);
            for (int i = 0; i < n; i++) {
                v4 t = X * C - Y * Sn;
                Y = X * Sn + Y * C;
                X = t;
                AL += DL; AR += DR;
                accL[i] += X * AL;
                accR[i] += X * AR;
            }
            std::memcpy(x + 4 * g, &X, 16); std::memcpy(y + 4 * g, &Y, 16);
            std::memcpy(aL + 4 * g, &AL, 16); std::memcpy(aR + 4 * g, &AR, 16);
        }
        for (int i = 0; i < n; i++) {
            outL[i] += accL[i][0] + accL[i][1] + accL[i][2] + accL[i][3];
            outR[i] += accR[i][0] + accR[i][1] + accR[i][2] + accR[i][3];
        }
    }
    void noiseBands(const Shared& sh, float* outL, float* outR, int n) {
        v4 I1[NB / 4], I2[NB / 4], GL[NB / 4], GR[NB / 4], DGL[NB / 4], DGR[NB / 4];
        std::memcpy(I1, n1, sizeof(I1)); std::memcpy(I2, n2, sizeof(I2));
        std::memcpy(GL, gL, sizeof(GL)); std::memcpy(GR, gR, sizeof(GR));
        std::memcpy(DGL, dgL, sizeof(DGL)); std::memcpy(DGR, dgR, sizeof(DGR));
        for (int i = 0; i < n; i++) {
            rng = rng * 1664525u + 1013904223u;
            float a = int32_t(rng) * (1.0f / 2147483648.0f);
            rng = rng * 1664525u + 1013904223u;
            float b = int32_t(rng) * (1.0f / 2147483648.0f);
            v4 in = {a, b, a, b}, l = {0, 0, 0, 0}, r = {0, 0, 0, 0};
            for (int q = 0; q < NB / 4; q++) {
                v4 v3 = in - I2[q];
                v4 v1 = sh.na1[q] * I1[q] + sh.na2[q] * v3;
                v4 v2 = I2[q] + sh.na2[q] * I1[q] + sh.na3[q] * v3;
                I1[q] = 2.0f * v1 - I1[q];
                I2[q] = 2.0f * v2 - I2[q];
                GL[q] += DGL[q]; GR[q] += DGR[q];
                l += v1 * GL[q]; r += v1 * GR[q];
            }
            outL[i] += l[0] + l[1] + l[2] + l[3];
            outR[i] += r[0] + r[1] + r[2] + r[3];
        }
        std::memcpy(n1, I1, sizeof(I1)); std::memcpy(n2, I2, sizeof(I2));
        std::memcpy(gL, GL, sizeof(GL)); std::memcpy(gR, GR, sizeof(GR));
    }

    void render(const Shared& sh, const Ctl& c, const Controls& k, float* outL, float* outR, int n) {
        while (n > 0 && active()) {
            if (left <= 0) {
                tick(sh, c, k);
                left = TICK;
                if (!active()) return;
            }
            int m = n < left ? n : left;
            if (groups > 0) partials(outL, outR, m);
            if (noiseOn) noiseBands(sh, outL, outR, m);
            outL += m; outR += m; n -= m; left -= m;
        }
    }
};

// ---- effects ------------------------------------------------------------------------------------------------
struct Fx {
    static constexpr int kCh = 8192, kDl = 1 << 18, kRv = 16384;
    std::vector<float> ch[2], dl[2], rv[8], ap[4];
    int chW = 0, dlW = 0, rvW = 0, apW = 0;
    float chPh = 0, dlLp[2] = {0, 0}, rvLp[8] = {0}, rvPh = 0, lowS[2] = {0, 0}, highS[2] = {0, 0}, dlTime = 0;
    float sr = 44100;
    Fx() {
        for (auto& b : ch) b.assign(kCh, 0.0f);
        for (auto& b : dl) b.assign(kDl, 0.0f);
        for (auto& b : rv) b.assign(kRv, 0.0f);
        for (auto& b : ap) b.assign(2048, 0.0f);
    }
    void clear() {
        for (auto& b : ch) std::fill(b.begin(), b.end(), 0.0f);
        for (auto& b : dl) std::fill(b.begin(), b.end(), 0.0f);
        for (auto& b : rv) std::fill(b.begin(), b.end(), 0.0f);
        for (auto& b : ap) std::fill(b.begin(), b.end(), 0.0f);
        dlLp[0] = dlLp[1] = lowS[0] = lowS[1] = highS[0] = highS[1] = 0;
        for (float& v : rvLp) v = 0;
        dlTime = 0;
    }
    static float tap(const std::vector<float>& b, int w, float d, int mask) {
        int i = int(d);
        float f = d - i;
        float a = b[(w - i) & mask], c = b[(w - i - 1) & mask];
        return a + f * (c - a);
    }
    struct Set {
        float drive, chorus, chRate, chDepth, width, dMix, dSamples, dFb, dTone, rMix, rSize, rDamp, rMod, low, high, volume;
    };
    void process(float* L, float* R, int n, const Set& s) {
        const float k = sr / 44100.0f;
        static const float len[8] = {1423, 1637, 1877, 2141, 2399, 2687, 2957, 3251};
        static const float apLen[4] = {347, 113, 397, 131};
        float scale = (0.45f + 0.75f * s.rSize) * k;
        float t60 = 0.5f * std::pow(24.0f, s.rSize);
        float fb[8];
        for (int i = 0; i < 8; i++) fb[i] = std::pow(10.0f, -3.0f * len[i] * scale / (sr * t60));
        float damp = 0.08f + 0.8f * (1 - s.rDamp) * (1 - s.rDamp);
        damp = 1.0f - std::exp(-damp * 3.0f * 44100.0f / sr);
        float dCoef = 1.0f - std::exp(-kTwoPi * (300.0f * std::pow(40.0f, s.dTone)) / sr);
        float lowC = 1.0f - std::exp(-kTwoPi * 180.0f / sr), highC = 1.0f - std::exp(-kTwoPi * 4200.0f / sr);
        float drv = 1.0f + 5.0f * s.drive * s.drive, comp = 1.0f / (1.0f + 1.6f * s.drive * s.drive);
        if (dlTime <= 0) dlTime = s.dSamples;
        for (int i = 0; i < n; i++) {
            float l = L[i], r = R[i];
            // width, then drive
            float mid = 0.5f * (l + r), side = 0.5f * (l - r) * s.width;
            l = mid + side; r = mid - side;
            if (s.drive > 0) { l = softClip(l * drv) * comp; r = softClip(r * drv) * comp; }
            // tone shelves
            lowS[0] += lowC * (l - lowS[0]); lowS[1] += lowC * (r - lowS[1]);
            highS[0] += highC * (l - highS[0]); highS[1] += highC * (r - highS[1]);
            l += s.low * lowS[0] + s.high * (l - highS[0]);
            r += s.low * lowS[1] + s.high * (r - highS[1]);
            // chorus: two taps a side, a third of a cycle apart
            ch[0][chW] = l; ch[1][chW] = r;
            if (s.chorus > 0) {
                chPh += s.chRate / sr;
                if (chPh > 1) chPh -= 1;
                float base = 0.012f * sr, dep = 0.0045f * sr * s.chDepth;
                float a = tap(ch[0], chW, base + dep * fastSin(chPh), kCh - 1);
                float b = tap(ch[1], chW, base + dep * fastSin(chPh + 0.333f), kCh - 1);
                float c = tap(ch[0], chW, 1.6f * base + dep * fastSin(chPh + 0.666f), kCh - 1);
                float d = tap(ch[1], chW, 1.6f * base + dep * fastSin(chPh + 0.5f), kCh - 1);
                l = l * (1 - 0.3f * s.chorus) + s.chorus * 0.55f * (a + 0.6f * d);
                r = r * (1 - 0.3f * s.chorus) + s.chorus * 0.55f * (b + 0.6f * c);
            }
            chW = (chW + 1) & (kCh - 1);
            // delay: ping-pong, the time slides instead of jumping
            dlTime += (s.dSamples - dlTime) * 0.0005f;
            float dL = tap(dl[0], dlW, dlTime, kDl - 1), dR = tap(dl[1], dlW, dlTime, kDl - 1);
            dlLp[0] += dCoef * (dL - dlLp[0]); dlLp[1] += dCoef * (dR - dlLp[1]);
            dl[0][dlW] = (l + r) * 0.5f * (s.dMix > 0 ? 1.0f : 0.0f) + s.dFb * dlLp[1] + 1e-20f;
            dl[1][dlW] = s.dFb * dlLp[0] + 1e-20f;
            dlW = (dlW + 1) & (kDl - 1);
            l += s.dMix * dlLp[0]; r += s.dMix * dlLp[1];
            // reverb: two all-passes a side into eight delay lines mixed by a Hadamard matrix
            {
                float in[2] = {l, r};
                for (int q = 0; q < 4; q++) {
                    float d = apLen[q] * k;
                    float o = tap(ap[q], apW, d, 2047);
                    float v = in[q & 1] - 0.6f * o;
                    ap[q][apW] = v + 1e-20f;
                    in[q & 1] = o + 0.6f * v;
                }
                rvPh += 0.31f / sr;
                if (rvPh > 1) rvPh -= 1;
                float o[8];
                for (int q = 0; q < 8; q++) {
                    float d = len[q] * scale + s.rMod * 9.0f * k * (1.0f + fastSin(rvPh + q * 0.125f));
                    float v = tap(rv[q], rvW, d, kRv - 1);
                    rvLp[q] += damp * (v - rvLp[q]);
                    o[q] = rvLp[q];
                }
                float wl = 0.5f * (o[0] - o[2] + o[4] - o[6]), wr = 0.5f * (o[1] - o[3] + o[5] - o[7]);
                for (int step = 1; step < 8; step <<= 1)          // fast Walsh-Hadamard
                    for (int a = 0; a < 8; a += step << 1)
                        for (int b = a; b < a + step; b++) {
                            float u = o[b], v = o[b + step];
                            o[b] = u + v; o[b + step] = u - v;
                        }
                for (int q = 0; q < 8; q++) rv[q][rvW] = in[q & 1] * 0.5f + o[q] * 0.35355339f * fb[q] + 1e-20f;
                l += s.rMix * wl; r += s.rMix * wr;
            }
            apW = (apW + 1) & 2047;
            rvW = (rvW + 1) & (kRv - 1);
            L[i] = softClip(l * s.volume);
            R[i] = softClip(r * s.volume);
        }
    }
};
} // namespace mz
