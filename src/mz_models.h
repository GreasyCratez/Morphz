// Morphz source library: 32 spectral models, all generated from formulas in the constructor (no samples, no files).
//
// A model is what one corner of the morph square holds:
//   ratio[64]   the frequency of each partial as a multiple of the note (1, 2, 3 ... for a harmonic sound; a bell's
//               own ratios for a bell). The morph interpolates these, so partials glide between tunings.
//   5 frames    snapshots of the sound at times t[0..4] of a note. Each frame has the level of every partial, a
//               spectral envelope over frequency in Hz (formants, body resonances: they stay put when the note
//               changes, as on a real instrument) and 16 noise bands (breath, bow, hammer, air).
//   loop        after the last frame the sound swings back and forth between frames 2 and 4 (evolving pads) instead
//               of resting on frame 4.
// Everything is original and algorithmic; the names say what the formula aims at, nothing was analysed or sampled.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>

namespace mz {
constexpr int NP = 64;   // partials
constexpr int NB = 16;   // noise bands
constexpr int NF = 5;    // frames per model
constexpr int NE = 64;   // points of a spectral envelope, 40 Hz .. 20.5 kHz, log spaced
constexpr int NM = 32;   // models
constexpr float kEnvLo = 40.0f, kEnvOct = 9.0f;

struct Frame {
    float amp[NP];       // level of each partial (linear)
    float env[NE];       // gain over log frequency (linear)
    float noise[NB];     // level of each noise band (linear)
};
struct Model {
    const char* name = "";
    float ratio[NP];
    Frame fr[NF];
    float t[NF] = {0, 0.03f, 0.25f, 1.5f, 4.0f};
    bool loop = false;
    float phaseRand = 0; // 0 = all partials start in phase (hard, consistent attack), 1 = scattered (soft, wide)
};

inline float noiseBandHz(int b) { return 80.0f * std::pow(2.0f, b * (7.4f / (NB - 1))); } // 80 Hz .. 13.5 kHz
inline float envPos(float hz) { return std::log2(hz < kEnvLo ? 1.0f : hz / kEnvLo) * ((NE - 1) / kEnvOct); }
inline float envRead(const float* e, float pos) {
    if (!(pos > 0)) return e[0];
    if (pos >= NE - 1) return e[NE - 1];
    int i = (int)pos;
    float f = pos - i;
    return e[i] + f * (e[i + 1] - e[i]);
}

class Library {
  public:
    Model m[NM];
    float vowel[5][NE];  // Ah Eh Ee Oh Oo, as gains over log frequency
    const char* vowelName[5] = {"Ah", "Eh", "Ee", "Oh", "Oo"};

    Library() {
        build();
        vowels();
    }

  private:
    typedef std::function<float(int)> Fn;          // level of partial h (1-based)
    struct Pk { float hz, oct, db; };              // a formant: centre, width in octaves, height in dB
    uint32_t seed = 0x1234567u;
    float rnd() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) * (1.0f / 16777216.0f); }
    static float db(float d) { return std::pow(10.0f, d / 20.0f); }
    static float envHz(int i) { return kEnvLo * std::pow(2.0f, i * (kEnvOct / (NE - 1))); }

    Model* cur = nullptr;
    void begin(int index, const char* name, float t1, float t2, float t3, float t4, bool loop, float phaseRand) {
        cur = &m[index];
        cur->name = name;
        cur->t[0] = 0; cur->t[1] = t1; cur->t[2] = t2; cur->t[3] = t3; cur->t[4] = t4;
        cur->loop = loop;
        cur->phaseRand = phaseRand;
        for (int h = 0; h < NP; h++) cur->ratio[h] = float(h + 1);
        for (auto& f : cur->fr) {
            std::memset(&f, 0, sizeof(f));
            for (float& e : f.env) e = 1.0f;
        }
    }
    void harm(int f, const Fn& fn, float gain = 1.0f) {
        for (int h = 0; h < NP; h++) cur->fr[f].amp[h] = gain * fn(h + 1);
    }
    void harmAll(const Fn& fn) { for (int f = 0; f < NF; f++) harm(f, fn); }
    void tilt(int f, float dbPerOct, float pivotHz = 500.0f) {
        for (int i = 0; i < NE; i++) cur->fr[f].env[i] *= db(dbPerOct * std::log2(envHz(i) / pivotHz));
    }
    void lowpass(int f, float hz, float dbPerOct = 12.0f) {
        for (int i = 0; i < NE; i++)
            cur->fr[f].env[i] *= 1.0f / std::sqrt(1.0f + std::pow(envHz(i) / hz, dbPerOct / 3.0f));
    }
    void peaks(int f, float floorDb, std::initializer_list<Pk> list) {
        for (int i = 0; i < NE; i++) {
            float lf = std::log2(envHz(i)), g = db(floorDb);
            for (const Pk& p : list) {
                float d = (lf - std::log2(p.hz)) / p.oct;
                g += db(p.db) * std::exp(-0.5f * d * d);
            }
            cur->fr[f].env[i] *= g;
        }
    }
    void noise(int f, float hz, float oct, float level) {
        for (int b = 0; b < NB; b++) {
            float d = std::log2(noiseBandHz(b) / hz) / oct;
            cur->fr[f].noise[b] += level * std::exp(-0.5f * d * d);
        }
    }
    // A struck or plucked sound: every partial decays at its own rate, the last frame is silence.
    void decaying(const Fn& fn, float rate, float ratePerRatio) {
        for (int f = 0; f < NF; f++)
            for (int h = 0; h < NP; h++)
                cur->fr[f].amp[h] = f == NF - 1 ? 0.0f
                                                : fn(h + 1) * std::exp(-cur->t[f] * (rate + ratePerRatio * cur->ratio[h]));
    }
    // Small level differences per partial and per frame: what makes a section of players (or a slow pad) shimmer.
    void jitter(int f, float amountDb) {
        for (int h = 0; h < NP; h++) cur->fr[f].amp[h] *= db(amountDb * (2 * rnd() - 1));
    }
    void scale(int f, float g) {
        for (float& a : cur->fr[f].amp) a *= g;
    }
    float framePower(const Model& mo, int f, float f0) const {
        float p = 0;
        for (int h = 0; h < NP; h++) {
            float hz = f0 * mo.ratio[h];
            if (hz > 18000) continue;
            float a = mo.fr[f].amp[h] * envRead(mo.fr[f].env, envPos(hz));
            p += a * a;
        }
        for (int b = 0; b < NB; b++) p += mo.fr[f].noise[b] * mo.fr[f].noise[b];
        return p;
    }
    // Every model comes out at the same loudness at its loudest frame (measured at A2 and A4).
    void normalise() {
        for (auto& mo : m) {
            float top = 1e-9f;
            for (int f = 0; f < NF; f++) top = std::fmax(top, 0.5f * (framePower(mo, f, 110) + framePower(mo, f, 440)));
            float g = 1.0f / std::sqrt(top);
            for (auto& f : mo.fr) {
                for (float& a : f.amp) a *= g;
                for (float& n : f.noise) n *= g;
            }
        }
    }
    void vowels() {
        static const float F[5][4] = {{760, 1180, 2700, 3600}, {560, 1750, 2550, 3500}, {290, 2250, 3000, 3700},
                                      {440, 850, 2600, 3400}, {320, 700, 2500, 3300}};
        static const float G[4] = {0, -5, -13, -19};
        for (int v = 0; v < 5; v++)
            for (int i = 0; i < NE; i++) {
                float lf = std::log2(envHz(i)), g = db(-30);
                for (int k = 0; k < 4; k++) {
                    float d = (lf - std::log2(F[v][k])) / 0.17f;
                    g += db(G[k]) * std::exp(-0.5f * d * d);
                }
                vowel[v][i] = g * 1.6f;
            }
    }

    void sung(int index, const char* name, std::initializer_list<Pk> formants) {
        begin(index, name, 0.09f, 0.4f, 1.8f, 4.2f, true, 1.0f);
        for (int f = 0; f < NF; f++) {
            harm(f, [](int h) { return 1.0f / std::pow(float(h), 1.25f); });
            peaks(f, -34, formants);
            jitter(f, f < 2 ? 0.0f : 2.5f);
            noise(f, 3800, 0.9f, f == 0 ? 0.10f : 0.035f);
        }
        scale(0, 0.5f);
        tilt(0, -3);
    }

    void build() {
        const Fn saw = [](int h) { return 1.0f / h; };
        // ---- plain waves ------------------------------------------------------------------------------------
        begin(0, "Saw", 0.02f, 0.2f, 1.0f, 3.0f, false, 0);
        harmAll(saw);
        tilt(0, -3);
        begin(1, "Square", 0.02f, 0.2f, 1.0f, 3.0f, false, 0);
        harmAll([](int h) { return h & 1 ? 1.0f / h : 0.0f; });
        tilt(0, -3);
        begin(2, "Pulse", 0.05f, 1.5f, 3.0f, 4.5f, true, 0);
        {
            const float duty[NF] = {0.25f, 0.25f, 0.12f, 0.30f, 0.45f};
            for (int f = 0; f < NF; f++) {
                float d = duty[f];
                harm(f, [d](int h) { return std::fabs(std::sin(3.14159265f * h * d)) / h; });
            }
        }
        begin(3, "Pure", 0.02f, 0.2f, 1.0f, 3.0f, false, 0);
        harmAll([](int h) { return h == 1 ? 1.0f : h == 2 ? 0.05f : h == 3 ? 0.02f : 0.0f; });
        // ---- bowed ------------------------------------------------------------------------------------------
        begin(4, "Strings", 0.08f, 0.35f, 1.5f, 4.0f, true, 1.0f);
        for (int f = 0; f < NF; f++) {
            harm(f, saw);
            peaks(f, -9, {{290, 0.5f, 0}, {1100, 0.45f, -3}, {2900, 0.6f, -1}});
            tilt(f, f == 0 ? -7.0f : f == 1 ? -2.5f : -4.0f, 800);
            jitter(f, f < 2 ? 1.0f : 4.0f);
            noise(f, 3200, 1.2f, f == 0 ? 0.16f : 0.045f);
        }
        scale(0, 0.35f);
        begin(5, "Cello", 0.06f, 0.3f, 1.4f, 3.6f, true, 0.6f);
        for (int f = 0; f < NF; f++) {
            harm(f, [](int h) { return 1.0f / std::pow(float(h), 1.1f); });
            peaks(f, -12, {{240, 0.4f, 0}, {520, 0.35f, 2}, {1500, 0.5f, -5}, {2600, 0.5f, -9}});
            tilt(f, f == 0 ? -6.0f : -2.0f, 800);
            jitter(f, f < 2 ? 0.5f : 2.0f);
            noise(f, 2400, 1.0f, f == 0 ? 0.14f : 0.03f);
        }
        scale(0, 0.4f);
        // ---- sung -------------------------------------------------------------------------------------------
        sung(6, "Choir Ah", {{800, 0.22f, 0}, {1150, 0.2f, -5}, {2900, 0.2f, -16}, {3900, 0.2f, -20}, {4950, 0.2f, -28}});
        sung(7, "Choir Oo", {{350, 0.25f, 0}, {650, 0.22f, -9}, {2700, 0.2f, -24}, {3300, 0.2f, -28}});
        sung(8, "Choir Ee", {{280, 0.25f, 0}, {2150, 0.2f, -10}, {2950, 0.2f, -12}, {3900, 0.2f, -20}});
        // ---- blown ------------------------------------------------------------------------------------------
        begin(9, "Breath", 0.06f, 0.4f, 1.6f, 3.8f, true, 1.0f);
        for (int f = 0; f < NF; f++) {
            harm(f, [](int h) { return 0.35f / (h * h); });
            noise(f, f == 3 ? 3400.0f : 2200.0f, 1.3f, f == 0 ? 0.9f : 0.6f);
            noise(f, 7000, 0.8f, 0.15f);
        }
        begin(10, "Flute", 0.05f, 0.25f, 1.2f, 3.5f, false, 0.3f);
        for (int f = 0; f < NF; f++) {
            float second = f == 0 ? 0.6f : 0.35f;
            harm(f, [second](int h) {
                return h == 1 ? 1.0f : h == 2 ? second : h == 3 ? 0.12f : h == 4 ? 0.06f : 0.5f / (h * h * h);
            });
            noise(f, 2600, 1.1f, f == 0 ? 0.30f : 0.09f);
        }
        scale(0, 0.5f);
        begin(11, "Reed", 0.03f, 0.2f, 1.0f, 3.0f, false, 0.2f);
        for (int f = 0; f < NF; f++) {
            harm(f, [](int h) { return (h & 1 ? 1.0f : 0.08f) / std::pow(float(h), 1.1f); });
            peaks(f, -8, {{1500, 0.5f, 2}, {3200, 0.5f, -4}});
            tilt(f, f == 0 ? -6.0f : -3.0f, 1000);
            noise(f, 3000, 1.0f, f == 0 ? 0.08f : 0.02f);
        }
        begin(12, "Brass", 0.05f, 0.18f, 0.9f, 3.0f, false, 0.15f);
        {
            const float cut[NF] = {500, 4200, 2600, 2000, 1700};
            for (int f = 0; f < NF; f++) {
                harm(f, saw);
                lowpass(f, cut[f], 12);
                peaks(f, -6, {{1200, 0.6f, 1}});
            }
            scale(0, 0.4f);
        }
        // ---- struck and plucked -----------------------------------------------------------------------------
        begin(13, "Tine", 0.03f, 0.5f, 2.5f, 7.0f, false, 0);
        cur->ratio[8] = 13.3f; cur->ratio[9] = 19.7f;
        decaying([](int h) { return h == 1 ? 1.0f : h == 2 ? 0.22f : h == 3 ? 0.09f : h == 9 ? 0.30f : h == 10 ? 0.12f : 0.0f; },
                 0.45f, 0.16f);
        begin(14, "Hammer", 0.02f, 0.4f, 2.5f, 9.0f, false, 0);
        for (int h = 0; h < NP; h++) cur->ratio[h] = (h + 1) * std::sqrt(1.0f + 0.00035f * (h + 1) * (h + 1));
        decaying([](int h) { return std::fabs(std::sin(3.14159265f * h * 0.125f) + 0.25f) / std::pow(float(h), 1.15f); },
                 0.40f, 0.085f);
        for (int f = 0; f < NF; f++) lowpass(f, 3800, 6);
        noise(0, 420, 1.6f, 0.35f);
        begin(15, "Organ", 0.02f, 0.2f, 1.0f, 3.0f, false, 0.2f);
        harmAll([](int h) {
            switch (h) {
            case 1: return 1.0f; case 2: return 0.8f; case 3: return 0.7f; case 4: return 0.5f; case 6: return 0.3f;
            case 8: return 0.4f; case 10: return 0.1f; case 12: return 0.1f; case 16: return 0.2f;
            default: return 0.0f;
            }
        });
        begin(16, "Pipe", 0.07f, 0.3f, 1.2f, 3.5f, false, 0.4f);
        for (int f = 0; f < NF; f++) {
            float chiff = f == 0 ? 1.0f : 0.0f;
            harm(f, [chiff](int h) { return (h & 1 ? 1.0f : 0.7f) / std::pow(float(h), 1.3f - 0.6f * chiff); });
            noise(f, 2100, 1.0f, f == 0 ? 0.45f : 0.05f);
        }
        scale(0, 0.45f);
        begin(17, "Pluck", 0.01f, 0.3f, 1.5f, 5.0f, false, 0);
        decaying([](int h) { return 1.0f / std::pow(float(h), 0.7f); }, 0.8f, 0.11f);
        for (int f = 0; f < NF; f++) lowpass(f, 7000, 6);
        begin(18, "Nylon", 0.01f, 0.25f, 1.2f, 4.0f, false, 0);
        decaying([](int h) { return std::fabs(std::sin(3.14159265f * h * 0.22f)) / std::pow(float(h), 1.3f); }, 1.0f, 0.26f);
        noise(0, 900, 1.5f, 0.2f);
        // ---- bells and metal --------------------------------------------------------------------------------
        begin(19, "Bell", 0.01f, 0.6f, 3.0f, 10.0f, false, 0.5f);
        {
            static const float r[12] = {0.5f, 1.0f, 1.183f, 1.506f, 2.0f, 2.514f, 2.662f, 3.011f, 4.166f, 5.433f, 6.796f, 8.215f};
            for (int h = 0; h < NP; h++) cur->ratio[h] = h < 12 ? r[h] : 8.215f + 1.5f * std::pow(float(h - 11), 1.1f);
            decaying([](int h) { return h > 26 ? 0.0f : (h == 2 || h == 5 ? 1.0f : 0.75f) / (1.0f + 0.3f * h); }, 0.22f, 0.11f);
        }
        begin(20, "Glass", 0.25f, 0.9f, 2.4f, 4.5f, true, 0.8f);
        for (int f = 0; f < NF; f++) {
            float ping = f == 0 ? 1.0f : 0.0f;
            harm(f, [ping](int h) {
                return h == 1 ? 1.0f : h == 3 ? 0.28f : h == 5 ? 0.14f : h == 7 ? 0.05f : h == 2 ? 0.08f : h == 12 ? 0.2f * ping : 0.0f;
            });
            jitter(f, f < 2 ? 0.0f : 3.0f);
            noise(f, 5200, 0.7f, 0.05f);
        }
        scale(0, 0.25f);
        begin(21, "Chime", 0.01f, 0.5f, 2.5f, 8.0f, false, 0.4f);
        for (int h = 0; h < NP; h++) cur->ratio[h] = (h + 1.5f) * (h + 1.5f) / 10.125f;
        decaying([](int h) { return h > 16 ? 0.0f : std::exp(-0.5f * (h - 4.5f) * (h - 4.5f) / 9.0f) + 0.08f; }, 0.3f, 0.05f);
        begin(22, "Gong", 0.05f, 0.8f, 3.0f, 10.0f, false, 1.0f);
        for (int h = 0; h < NP; h++) cur->ratio[h] = 1.0f + 0.37f * std::pow(float(h), 1.35f) * (0.97f + 0.06f * rnd());
        {
            const float bloom[NF] = {0.05f, 0.35f, 1.0f, 0.5f, 0.0f}, low[NF] = {1.0f, 0.9f, 0.7f, 0.35f, 0.0f};
            for (int f = 0; f < NF; f++) {
                float b = bloom[f], l = low[f];
                harm(f, [b, l](int h) { return h > 44 ? 0.0f : (h < 6 ? l : b * 0.8f) / std::pow(float(h), 0.55f); });
                jitter(f, 3.0f);
            }
        }
        begin(23, "Mallet", 0.008f, 0.15f, 0.6f, 2.0f, false, 0);
        cur->ratio[1] = 3.93f; cur->ratio[2] = 9.6f;
        decaying([](int h) { return h == 1 ? 1.0f : h == 2 ? 0.3f : h == 3 ? 0.08f : 0.0f; }, 2.2f, 0.9f);
        noise(0, 1400, 1.4f, 0.3f);
        begin(24, "Vibes", 0.01f, 0.8f, 3.0f, 9.0f, false, 0);
        cur->ratio[1] = 4.0f; cur->ratio[2] = 10.0f; cur->ratio[3] = 17.6f;
        decaying([](int h) { return h == 1 ? 1.0f : h == 2 ? 0.22f : h == 3 ? 0.06f : h == 4 ? 0.02f : 0.0f; }, 0.3f, 0.12f);
        // ---- spectral ---------------------------------------------------------------------------------------
        begin(25, "Hollow", 0.1f, 1.2f, 3.0f, 5.5f, true, 0.7f);
        {
            const float period[NF] = {3, 3, 5, 8, 4};
            for (int f = 0; f < NF; f++) {
                float p = period[f];
                harm(f, [p](int h) { float c = 0.5f + 0.5f * std::cos(3.14159265f * h / p); return c * c / std::pow(float(h), 0.8f); });
            }
        }
        begin(26, "Shimmer", 0.3f, 1.4f, 3.2f, 5.6f, true, 1.0f);
        {
            const float centre[NF] = {6, 9, 14, 22, 12};
            for (int f = 0; f < NF; f++) {
                float c = centre[f];
                harm(f, [c](int h) { float d = (h - c) / (0.35f * c + 1.5f); return std::exp(-d * d) + 0.3f / h; });
                noise(f, 8000, 0.7f, 0.04f);
            }
            scale(0, 0.3f);
        }
        begin(27, "Vox Sweep", 0.12f, 1.0f, 2.6f, 4.4f, true, 0.9f);
        {
            static const float F[NF][3] = {{330, 700, 2500}, {420, 900, 2550}, {780, 1180, 2800}, {300, 2200, 3000}, {560, 1750, 2600}};
            for (int f = 0; f < NF; f++) {
                harm(f, [](int h) { return 1.0f / std::pow(float(h), 1.3f); });
                peaks(f, -32, {{F[f][0], 0.2f, 0}, {F[f][1], 0.18f, -6}, {F[f][2], 0.18f, -15}});
                noise(f, 4200, 0.8f, 0.03f);
            }
        }
        begin(28, "Metal Pad", 0.2f, 1.2f, 3.0f, 5.2f, true, 1.0f);
        for (int h = 1; h < NP; h++) cur->ratio[h] = (h + 1) * (1.0f + 0.012f * h * (rnd() - 0.35f));
        for (int f = 0; f < NF; f++) {
            harm(f, [](int h) { return 1.0f / std::pow(float(h), 0.9f); });
            jitter(f, 7.0f);
            tilt(f, f == 0 ? -6.0f : -1.5f, 1000);
        }
        scale(0, 0.3f);
        begin(29, "Sub", 0.02f, 0.2f, 1.0f, 3.0f, false, 0);
        harmAll([](int h) { return h == 1 ? 1.0f : h == 2 ? 0.25f : h == 3 ? 0.05f : 0.0f; });
        begin(30, "Fifths", 0.04f, 0.4f, 1.6f, 3.6f, true, 0.6f);
        for (int f = 0; f < NF; f++) {
            harm(f, [](int h) {
                for (int k : {1, 2, 3, 4, 6, 8, 9, 12, 16, 18, 24, 27, 32, 36, 48, 54, 64})
                    if (h == k) return 1.0f / std::sqrt(float(h));
                return 0.0f;
            });
            jitter(f, f < 2 ? 0.0f : 3.0f);
            tilt(f, -2, 500);
        }
        begin(31, "Air", 0.15f, 1.0f, 2.6f, 4.6f, true, 1.0f);
        {
            const float centre[NF] = {1000, 2000, 4000, 6500, 2600};
            for (int f = 0; f < NF; f++) {
                harm(f, [](int h) { return 0.05f / (h * h); });
                noise(f, centre[f], 0.9f, 1.0f);
                noise(f, 600, 1.5f, 0.2f);
            }
        }
        normalise();
    }
};
} // namespace mz
