// Morphz engine probe: runs the real plugin class with no host.   build/probe [--wav]
// Checks pitch, that the morph interpolates (not crossfades), every factory program (finite, bounded, audible,
// balanced left/right, ends after release), the live display's limits, a random-parameter stress run at three sample
// rates and block sizes from 1 to 512, and prints how fast it runs. Writes build/levels.txt for tools/bank.py --level.
#define GC_PLUGIN_ENTRY(X)
#include "../src/Morphz.cpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
using E = mpc::MidiEvent;
using Clock = std::chrono::steady_clock;

static void check(bool ok, const char* label) {
    if (!ok) { std::fprintf(stderr, "FAIL %s\n", label); std::exit(1); }
}
static Morphz* plugin;
static float L[512], R[512], *out[] = {L, R};
static double rate = 44100, spent = 0, bpm = 120;
static long rendered = 0;
static std::vector<float> tape;      // interleaved, when recording
static bool record = false;

static void block(int n, std::initializer_list<E> events = {}) {
    mpc::ProcessContext c;
    c.outputs = out; c.numOutputs = 2; c.numFrames = n;
    c.midi = events.begin(); c.numMidiEvents = int(events.size());
    c.sampleRate = rate;
    c.transport.tempoValid = true; c.transport.bpm = bpm;
    auto start = Clock::now();
    plugin->process(c);
    spent += std::chrono::duration<double>(Clock::now() - start).count();
    rendered += n;
    for (int j = 0; j < n; j++) {
        check(std::isfinite(L[j]) && std::isfinite(R[j]), "finite");
        check(std::fabs(L[j]) <= 1.0f && std::fabs(R[j]) <= 1.0f, "bounded");
        if (record) { tape.push_back(L[j]); tape.push_back(R[j]); }
    }
}
static void fresh(int program) {
    delete plugin;
    plugin = new Morphz();
    plugin->prepare(rate, 512);
    plugin->setProgram(program);
    plugin->reset();
}
static void setp(int id, float v) { plugin->set(id, v); }
static void wav(const char* path) {
    FILE* f = std::fopen(path, "wb");
    check(f, "wav file");
    uint32_t bytes = uint32_t(tape.size() * 2), sr = uint32_t(rate);
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 4, 1, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 8, 1, f); u32(16); u16(1); u16(2);
    u32(sr); u32(sr * 4); u16(4); u16(16); std::fwrite("data", 4, 1, f); u32(bytes);
    for (float s : tape) { int16_t v = int16_t(std::lround(clampf(s, -1, 1) * 32767)); std::fwrite(&v, 2, 1, f); }
    std::fclose(f);
}
// frequency from rising zero crossings of the left channel over `frames`
static double measureHz(int frames) {
    double first = -1, last = -1; int n = 0; float prev = 0; long pos = 0;
    for (int s = 0; s < frames; s += 128) {
        block(128);
        for (int i = 0; i < 128; i++, pos++) {
            if (prev <= 0 && L[i] > 0) {
                double t = pos - 1 + (0 - prev) / double(L[i] - prev);
                if (first < 0) first = t; else { last = t; n++; }
            }
            prev = L[i];
        }
    }
    return n ? n * rate / (last - first) : 0;
}

static int programCalled(const char* name) {
    for (int i = 0; i < plugin->numPrograms(); i++)
        if (!std::strcmp(plugin->programName(i), name)) return i;
    check(false, name);
    return 0;
}

static void pitchAndMorph() {
    int clean = programCalled("Clean Slate");
    fresh(clean);
    block(128, {E::noteOn(0, 69, 100)});
    for (int i = 0; i < 40; i++) block(128);
    double hz = measureHz(44100);
    std::printf("pitch: A4 plays at %.3f Hz\n", hz);
    check(std::fabs(hz - 440) < 0.3, "A4 = 440 Hz");
    // A = Pure, B = Pure an octave up, puck half way: a crossfade would give 440 + 880 Hz, the morph gives one tone
    // between them (the partial itself has moved).
    fresh(clean);
    setp(kmodelB, 3); setp(ktuneB, 12); setp(kmx, 50); setp(kmy, 100);
    block(128, {E::noteOn(0, 69, 100)});
    for (int i = 0; i < 40; i++) block(128);
    hz = measureHz(44100);
    std::printf("morph: half way between 440 and 880 Hz sources the partial is at %.2f Hz\n", hz);
    check(std::fabs(hz - 660) < 2, "the morph moves partials");
}

static void programs(bool wavs) {
    FILE* levels = std::fopen("build/levels.txt", "w");
    check(levels, "build/levels.txt");
    int count = plugin->numPrograms();
    for (int index = 0; index < count; index++) {
        fresh(index);
        std::string name = plugin->programName(index);
        bool mono = plugin->get(kvoices) < 1.5f;
        double eL = 0, eR = 0, tail = 0; float peak = 0;
        const int hold = int(3.0 * rate), total = int(5.0 * rate);
        record = wavs; tape.clear();
        for (int s = 0; s < total; s += 128) {
            if (s == 0 && mono) block(128, {E::noteOn(0, 36, 100)});
            else if (s == 0) block(128, {E::noteOn(0, 48, 100), E::noteOn(0, 55, 100), E::noteOn(0, 60, 100), E::noteOn(0, 64, 100)});
            else if (s / 128 == hold / 128) block(128, {E::noteOff(0, 36), E::noteOff(0, 48), E::noteOff(0, 55), E::noteOff(0, 60), E::noteOff(0, 64)});
            else block(128);
            if (s < hold)
                for (int i = 0; i < 128; i++) {
                    eL += L[i] * L[i]; eR += R[i] * R[i];
                    peak = std::max(peak, std::max(std::fabs(L[i]), std::fabs(R[i])));
                }
        }
        if (wavs) { wav(("build/demo/" + name + ".wav").c_str()); }
        record = false;
        // long after release it must be over (voices ended, effects rung out)
        for (int s = 0; s < int(40 * rate); s += 512) block(512);
        for (int i = 0; i < 512; i++) tail = std::max(tail, double(std::fabs(L[i]) + std::fabs(R[i])));
        double rms = 10 * std::log10((eL + eR) / (2.0 * hold) + 1e-20), bal = 10 * std::log10((eL + 1e-20) / (eR + 1e-20));
        std::printf("%-18s RMS %6.1f dB  peak %5.2f  L-R %+4.1f dB  rest %.1e\n", name.c_str(), rms, peak, bal, tail);
        std::fprintf(levels, "LEVEL\t%s\t%.2f\t%.3f\t%.2f\n", name.c_str(), rms, peak, bal);
        check(rms > -45, "audible");
        check(std::fabs(bal) < 3.0, "balanced left and right");
        check(tail < 2e-3, "silent 40 s after release");
    }
    std::fclose(levels);
}

static void display() {
    fresh(0);
    float last[Count];
    auto snap = [&] { for (int j = kSound; j < Count; j++) last[j] = plugin->get(j); };
    auto changed = [&] { int n = 0; for (int j = kSound; j < Count; j++) n += plugin->get(j) != last[j]; return n; };
    snap();
    block(128, {E::noteOn(0, 60, 100), E::noteOn(0, 67, 100)});
    for (int s = 0; s < int(1.9 * rate); s += 128) block(128);
    check(changed() == 0, "display quiet for 2 s after a load");
    int most = 0, total = 0;
    for (int s = 0; s < int(4 * rate); s += 128) { snap(); block(128); int n = changed(); most = std::max(most, n); total += n; }
    std::printf("display: %d reports in 4 s of playing, at most %d in a block\n", total, most);
    check(total > 20, "display moves while notes play");
    check(most <= 6 && total <= 4 * 90, "display stays inside its budget");
    block(128, {E::noteOff(0, 60), E::noteOff(0, 67)});
    for (int s = 0; s < int(30 * rate); s += 512) block(512);
    for (int b = 0; b < kBars; b++) check(plugin->get(kbar1 + b) == 0, "bars rest at zero in silence");
}

static void stress() {
    uint32_t r = 22222;
    auto rnd = [&] { r = r * 1664525u + 1013904223u; return (r >> 8) * (1.0f / 16777216.0f); };
    for (double sr : {44100.0, 48000.0, 96000.0}) {
        rate = sr;
        fresh(0);
        int held[8] = {0};
        for (long s = 0; s < long(12 * sr);) {
            int n = 1 + int(rnd() * rnd() * 511);
            for (int k = 0; k < 6; k++) {
                int j = int(rnd() * kSound);
                const auto& d = plugin->param(j);
                setp(j, d.min + rnd() * (d.max - d.min));
            }
            if (rnd() < 0.02f) plugin->setProgram(int(rnd() * plugin->numPrograms()));
            if (rnd() < 0.004f) plugin->reset();
            int slot = int(rnd() * 8), note = 24 + int(rnd() * 84);
            if (rnd() < 0.5f) {
                if (held[slot]) block(n, {E::noteOff(0, held[slot])});
                else block(n, {E::noteOn(0, note, 1 + int(rnd() * 126), int(rnd() * n)), E::cc(0, 1, int(rnd() * 127)), E::cc(0, 64, rnd() < 0.3f ? 127 : 0)});
                held[slot] = held[slot] ? 0 : note;
            } else block(n);
            s += n;
        }
    }
    rate = 44100;
    std::printf("stress: random parameters, programs, resets and notes at 44.1 / 48 / 96 kHz passed\n");
}

static void retrigger() {
    fresh(programCalled("Tine Dream"));
    float worst = 0, prev = 0, peak = 0;
    for (int hit = 0; hit < 12; hit++) {
        block(128, {E::noteOn(0, 57, 120)});
        for (int k = 0; k < 20; k++) {
            if (k) block(128);
            for (int i = 0; i < 128; i++) { worst = std::max(worst, std::fabs(L[i] - prev)); peak = std::max(peak, std::fabs(L[i])); prev = L[i]; }
        }
    }
    std::printf("retrigger: largest step %.4f against a peak of %.3f\n", worst, peak);
    check(worst < 0.25f * peak + 0.02f, "re-struck notes do not pop");
}

static void speed() {
    for (int notes : {8, 12}) {
        fresh(programCalled("Wide Saws"));
        setp(kvoices, 4);
        block(128);
        std::vector<E> on;
        for (int i = 0; i < notes; i++) on.push_back(E::noteOn(0, 36 + 3 * i, 100));
        mpc::ProcessContext c;
        c.outputs = out; c.numOutputs = 2; c.numFrames = 128; c.midi = on.data(); c.numMidiEvents = notes; c.sampleRate = rate;
        plugin->process(c);
        spent = 0; rendered = 0;
        for (int s = 0; s < int(8 * rate); s += 128) block(128);
        std::printf("speed: %d voices of 64 partials, %.2f %% of one core of this computer (%.0f x real time)\n", notes,
                    100 * spent / (rendered / rate), rendered / rate / spent);
    }
}

int main(int argc, char** argv) {
    bool wavs = argc > 1 && !std::strcmp(argv[1], "--wav");
    if (argc > 1 && !std::strcmp(argv[1], "--models")) {    // what each model looks like at A2, for the skin's pictures
        Library lib;
        FILE* f = std::fopen("build/models.json", "w");
        check(f, "build/models.json");
        std::fprintf(f, "[");
        for (int i = 0; i < NM; i++) {
            const Model& mo = lib.m[i];
            std::fprintf(f, "%s\n{\"name\":\"%s\",\"ratio\":[", i ? "," : "", mo.name);
            for (int h = 0; h < NP; h++) std::fprintf(f, "%s%.4f", h ? "," : "", mo.ratio[h]);
            std::fprintf(f, "],\"frames\":[");
            for (int fr = 0; fr < NF; fr++) {
                std::fprintf(f, "%s{\"amp\":[", fr ? "," : "");
                for (int h = 0; h < NP; h++)
                    std::fprintf(f, "%s%.5f", h ? "," : "", mo.fr[fr].amp[h] * envRead(mo.fr[fr].env, envPos(110.0f * mo.ratio[h])));
                std::fprintf(f, "],\"noise\":[");
                for (int b = 0; b < NB; b++) std::fprintf(f, "%s%.5f", b ? "," : "", mo.fr[fr].noise[b]);
                std::fprintf(f, "]}");
            }
            std::fprintf(f, "]}");
        }
        std::fprintf(f, "]\n");
        std::fclose(f);
        return 0;
    }
    plugin = new Morphz();
    {
        Library lib;
        const auto& names = plugin->param(kmodelA).choices;
        check(int(names.size()) == NM, "model count");
        for (int i = 0; i < NM; i++) check(names[size_t(i)] == lib.m[i].name, "model names match tools/panel.py");
    }
    pitchAndMorph();
    programs(wavs);
    display();
    retrigger();
    stress();
    speed();
    std::printf("probe: all checks passed\n");
    return 0;
}
