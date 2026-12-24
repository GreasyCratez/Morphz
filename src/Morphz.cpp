// GreasyCratez Morphz: an additive morphing synthesizer.
//
// Signal flow:
//   MIDI -> up to twelve voices. Each voice is 64 sine partials and 16 bands of noise. Four sources (A, B, C, D:
//   spectral models from src/mz_models.h) sit at the corners of a square; the puck's place on the square decides how
//   much of each source the voice is. The mix is not a crossfade of four finished sounds: the level of every
//   partial, the tuning of every partial, the noise bands and the way each source changes over a note are
//   interpolated, so the points in between are instruments of their own.
//   -> harmonic shaping in the same partial domain (Bright tilt, Odd/Even, Stretch, a spectral low-pass with a
//      peak, a vowel, formant shift), all free of filters and aliasing
//   -> width -> drive -> low / high shelves -> chorus -> ping-pong delay (in time with the MPC) -> reverb -> volume
//      -> soft clip -> out.
//   The puck is moved by: Morph X / Y, a motion path (shape, size, rate or sync, turn), the mod envelope, the wheel
//   and pressure.
//
// Parameters (the list, order and ids live in tools/panel.py, which writes src/mz_params.h; never reorder them):
//   0 Volume (the MPC nudges parameter 0 on every load, so it is the harmless one), then MORPH (X, Y, path), SOUND
//   (Bright, Formant, Time), the four sources (Model, Level, Tune, Tone each), SHAPE, the two envelopes, LFO,
//   routing, the effects and the PLAY settings.
//   The last 18 are display parameters: Live X / Live Y (where the newest note's puck is) and Bar 1-16 (the live
//   spectrum). They are worked out once a block on the audio thread and reported about 15 times a second, at most
//   six a time and only when a picture would change, never in the two seconds after a load. Nothing in the sound
//   reads them; they are not automatable and show no value text.
#include "mz_engine.h"
#include "mz_bank.h"
#include "gc_preset_report.h"

using namespace mz;

class Morphz : public mpc::Plugin {
    Library lib;
    Shared shared;
    Ctl ctl;
    Fx fx;
    Voice voice[MAXV];
    Controls ctrl[16]{};
    std::atomic<bool> clear{true};
    float sr = 44100, lastPitch = -1, volume = 0;
    float freePhase = 0, freeCycle = 0;               // Path Start = Free: the place in the cycle, and which cycle
    unsigned sequence = 0;
    int stack[16]{}, stackCh[16]{}, stackN = 0;       // held notes, for Mono and Legato
    // live display
    static constexpr int kLive = 2 + kBars, kPerTick = 6, kBarFrames = 12, kPuckSteps = 96;
    int shown[kLive], liveClock = 0, liveQuiet = 0, liveNext = 0;
    float barLevel[kBars]{};

    static mpc::PluginInfo infoForHost() {
        mpc::PluginInfo i;
        i.name = "Morphz";
        i.vendor = "GreasyCratez";
        i.isInstrument = true;
        i.uniqueId = MPC_FOURCC('M', 'r', 'p', 'z');
        i.version = 2010;                               // 0.2.1
        i.numInputs = 0;
        i.numOutputs = 2;
        i.tailSamples = 441000;
        return i;
    }

    void bank() {
        Patch seed{};
        for (int j = 0; j < Count; j++) {
            auto d = descriptor(j);
            if (j >= kSound) d.automatable = false;
            addParam(d);
            seed[j] = d.def;
        }
        for (const auto& program : factoryBank) {
            Patch p = seed;
            for (int j = 0; j < program.count; j++) p[program.values[j].id] = program.values[j].value;
            addProgram(program.name, std::vector<float>(p.begin(), p.end()));
        }
    }

    // ---- parameters -> engine settings, once a block ------------------------------------------------------
    void derive(const Patch& p, const mpc::ProcessContext& ctx) {
        Ctl& c = ctl;
        c.sr = sr;
        c.x = p[kmx] * 0.01f; c.y = p[kmy] * 0.01f;
        c.size = p[kpsize] * 0.01f;
        c.path = int(p[kpath] + 0.5f); c.trig = int(p[kptrig] + 0.5f);
        c.rot = p[kprotate] / 360.0f;
        float bpm = float(ctx.transport.bpm);
        if (!ctx.transport.tempoValid || !(bpm >= 20 && bpm <= 400)) bpm = 120;
        static const float beats[] = {0, 32, 16, 8, 4, 2, 1, 0.5f, 0.25f};
        int sync = int(p[kpsync] + 0.5f);
        float hz = sync > 0 ? bpm / (60.0f * beats[sync]) : p[kprate];
        c.pathInc = hz * TICK / sr;
        if (sync > 0 && ctx.transport.playing && ctx.transport.ppqValid) {
            double cyc = ctx.transport.ppqPos / beats[sync];
            double whole = std::floor(cyc);
            freePhase = float(cyc - whole);
            freeCycle = float(whole - kCycleWrap * std::floor(whole / kCycleWrap));
        } else {
            freePhase += hz * ctx.numFrames / sr;
            float whole = std::floor(freePhase);
            freePhase -= whole;
            freeCycle = std::fmod(freeCycle + whole, float(kCycleWrap));
        }
        c.globalPhase = endlessPath(c.path) ? freeCycle + freePhase : freePhase;
        c.bright = p[kbright] * 0.01f; c.formant = p[kformant]; c.speed = 1.0f / p[ktime];
        for (int s = 0; s < 4; s++) {
            c.model[s] = std::min(NM - 1, std::max(0, int(p[kmodelA + 4 * s] + 0.5f)));
            c.level[s] = p[klevelA + 4 * s] * 0.01f;
            c.tune[s] = std::exp2(std::round(p[ktuneA + 4 * s]) / 12.0f);
            c.tone[s] = p[ktoneA + 4 * s] * 0.01f;
        }
        c.oddEven = p[koddeven] * 0.01f; c.stretch = p[kstretch] * 0.01f;
        c.drift = p[kdrift] * 0.01f; c.spread = p[kspread] * 0.01f;
        c.cutoff = p[kcutoff] * 0.01f; c.peak = p[kpeak] * 0.01f; c.fenv = p[kfenv] * 0.01f; c.fkey = p[kfkey] * 0.01f;
        c.vowel = p[kvowel] * 0.01f; c.vowelMix = p[kvowelmix] * 0.01f;
        c.noise = p[knoise] * 0.01f; c.noiseTone = p[kncolor] * 0.01f;
        c.amp = {envCoef(p[kaatk], sr), envCoef(p[kadec], sr), p[kasus] * 0.01f, envCoef(p[karel], sr)};
        c.mod = {envCoef(p[kmatk], sr), envCoef(p[kmdec], sr), p[kmsus] * 0.01f, envCoef(p[kmrel], sr)};
        c.lfoInc = p[klforate] * TICK / sr;
        c.vibrato = p[kvibrato] * 0.01f; c.wobble = p[kwobble] * 0.01f;
        c.lfoDelayTicks = p[klfodelay] * 0.001f * sr / TICK;
        c.envX = p[kenvx] * 0.01f; c.envY = p[kenvy] * 0.01f;
        c.velBright = p[kvelbright] * 0.01f; c.velLevel = p[kvellevel] * 0.01f;
        c.glide = p[kglide]; c.bendRange = p[kbend]; c.fine = p[ktune] * 0.01f;
        c.wheelDest = int(p[kwheel] + 0.5f); c.touchDest = int(p[ktouch] + 0.5f);
        c.wheelAmt = p[kwheelamt] * 0.01f; c.touchAmt = p[ktouchamt] * 0.01f;
        static const int limits[] = {1, 1, 4, 8, 12};
        int mode = std::min(4, std::max(0, int(p[kvoices] + 0.5f)));
        c.limit = limits[mode]; c.mono = mode < 2; c.legato = mode == 1;
        shared.setup(sr, c.peak);
    }
    Fx::Set effects(const Patch& p, const mpc::ProcessContext& ctx) const {
        Fx::Set s;
        float bpm = float(ctx.transport.bpm);
        if (!ctx.transport.tempoValid || !(bpm >= 20 && bpm <= 400)) bpm = 120;
        static const float beats[] = {0.25f, 1.0f / 3, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
        s.drive = p[kdrive] * 0.01f;
        s.chorus = p[kchorus] * 0.01f; s.chRate = p[kchrate]; s.chDepth = p[kchdepth] * 0.01f;
        s.width = p[kwidth] * 0.01f;
        s.dMix = p[kdmix] * 0.01f;
        s.dSamples = clampf(beats[std::min(6, std::max(0, int(p[kdtime] + 0.5f)))] * 60.0f / bpm * sr, 64.0f, Fx::kDl - 4.0f);
        s.dFb = p[kdfb] * 0.01f; s.dTone = p[kdtone] * 0.01f;
        s.rMix = p[krmix] * 0.01f * 0.9f; s.rSize = p[krsize] * 0.01f; s.rDamp = p[krdamp] * 0.01f; s.rMod = p[krmod] * 0.01f;
        s.low = std::pow(10.0f, p[klow] / 20.0f) - 1.0f; s.high = std::pow(10.0f, p[khigh] / 20.0f) - 1.0f;
        s.volume = std::pow(10.0f, p[kvolume] / 20.0f);
        return s;
    }

    // ---- notes ---------------------------------------------------------------------------------------------
    void noteOn(int ch, int n, int vel) {
        const Ctl& c = ctl;
        float from = c.glide > 0 ? lastPitch : -1.0f;
        lastPitch = float(n);
        if (c.mono) {
            if (stackN < 16) { stack[stackN] = n; stackCh[stackN++] = ch; }
            Voice& v = voice[0];
            bool tie = c.legato && v.active() && v.down;
            if (v.active() && c.glide > 0) from = v.pitch;
            v.start(shared, c, n, ch, vel, ++sequence, from, tie);
            return;
        }
        Voice* pick = nullptr;
        for (int i = 0; i < c.limit && !pick; i++)
            if (voice[i].active() && voice[i].note == n && voice[i].ch == ch) pick = &voice[i];   // re-struck: keeps ringing
        for (int i = 0; i < c.limit && !pick; i++)
            if (!voice[i].active()) pick = &voice[i];
        if (!pick) {
            pick = &voice[0];
            for (int i = 1; i < c.limit; i++) {
                Voice& v = voice[i];
                bool better = v.releasing != pick->releasing ? v.releasing
                              : v.releasing ? v.level < pick->level : v.stamp < pick->stamp;
                if (better) pick = &v;
            }
        }
        pick->start(shared, c, n, ch, vel, ++sequence, from, false);
    }
    void noteOff(int ch, int n) {
        const Ctl& c = ctl;
        if (c.mono) {
            for (int i = 0; i < stackN; i++)
                if (stack[i] == n && stackCh[i] == ch) {
                    for (int j = i; j + 1 < stackN; j++) { stack[j] = stack[j + 1]; stackCh[j] = stackCh[j + 1]; }
                    stackN--;
                    break;
                }
            Voice& v = voice[0];
            if (!v.active() || v.note != n) return;
            if (stackN > 0) {       // fall back to the key still held
                float from = v.pitch;
                v.start(shared, c, stack[stackN - 1], stackCh[stackN - 1], int(v.vel * 127), ++sequence,
                        c.glide > 0 ? from : -1.0f, true);
                return;
            }
            v.off(ctrl[ch].pedal);
            return;
        }
        for (auto& v : voice)
            if (v.active() && v.ch == ch && v.note == n && v.down) v.off(ctrl[ch].pedal);
    }
    void midi(const mpc::MidiEvent& e) {
        int ch = e.channel();
        Controls& k = ctrl[ch];
        if (e.isNoteOn()) { noteOn(ch, e.note(), e.velocity()); return; }
        if (e.isNoteOff()) { noteOff(ch, e.note()); return; }
        if (e.isPitchBend()) k.bend = e.pitchBend() / 8192.0f;
        if (e.isAftertouch()) k.pressure = e.data[1] / 127.0f;
        if (e.isController()) {
            int cc = e.controller();
            float x = e.controllerValue() / 127.0f;
            if (cc == 1) k.wheel = x;
            if (cc == 64) {
                k.pedal = x >= 0.5f;
                if (!k.pedal)
                    for (auto& v : voice)
                        if (v.active() && v.ch == ch && !v.down && !v.releasing) v.off(false);
            }
            if (cc == 121) k = Controls{};
            if (cc == 123 || cc == 120) {
                stackN = 0;
                for (auto& v : voice)
                    if (v.active() && v.ch == ch) {
                        if (cc == 120) v.kill(); else v.off(false);
                    }
            }
        }
    }

    // ---- the live pictures: audio thread, once a block, bounded --------------------------------------------
    void show(int frames) {
        static const int edge[kBars + 1] = {0, 1, 2, 3, 4, 6, 8, 11, 14, 18, 23, 29, 36, 44, 52, 58, 64};
        const Voice* newest = nullptr;
        float power[kBars]{};
        for (const auto& v : voice)
            if (v.active()) {
                if (!newest || v.stamp > newest->stamp) newest = &v;
                for (int b = 0; b < kBars; b++)
                    for (int h = edge[b]; h < edge[b + 1]; h++) power[b] += v.amp[h] * v.amp[h];
            }
        float up = std::min(1.0f, frames / (0.02f * sr)), down = std::min(1.0f, frames / (0.25f * sr));
        for (int b = 0; b < kBars; b++) {
            float dB = 10.0f * std::log10(power[b] + 1e-12f) - 20.0f * std::log10(ctl.gain);
            float x = sat((dB + 46.0f) / 44.0f);
            barLevel[b] += (x > barLevel[b] ? up : down) * (x - barLevel[b]);
        }
        if (liveQuiet > 0) { liveQuiet -= frames; return; }
        if ((liveClock -= frames) > 0) return;
        liveClock = int(sr / 15);
        float px = ctl.x, py = ctl.y;
        if (newest) { px = newest->px; py = newest->py; }
        for (int n = 0, sent = 0; n < kLive && sent < kPerTick; n++) {
            int j = (liveNext + n) % kLive;
            int steps = j < 2 ? kPuckSteps : kBarFrames - 1;
            float x = j == 0 ? px : j == 1 ? py : barLevel[j - 2];
            int q = int(sat(x) * steps + 0.5f);
            if (q == shown[j]) continue;
            shown[j] = q;
            set(klivex + j, q / float(steps));
            notifyHostParameterChanged(klivex + j);
            if (++sent == kPerTick) liveNext = (j + 1) % kLive;
        }
    }

  public:
    Morphz() : mpc::Plugin(infoForHost()) {
        shared.lib = &lib;
        for (int i = 0; i < MAXV; i++) voice[i].index = i;
        bank();
        std::fill(shown, shown + kLive, -1);
    }
    bool formatValue(int index, float value, std::string& out) override {
        if (index >= kSound) { out.clear(); return true; }   // pictures: no value text
        if (index == kvowel) {
            float pos = sat(value * 0.01f) * 4.0f;
            int a = std::min(3, int(pos));
            float f = pos - a;
            out = f < 0.12f ? lib.vowelName[a] : f > 0.88f ? lib.vowelName[a + 1]
                  : std::string(lib.vowelName[a]) + " > " + lib.vowelName[a + 1];
            return true;
        }
        return false;
    }
    void prepare(double, int) override { reset(); }
    void reset() override { clear.store(true, std::memory_order_release); }

    void process(mpc::ProcessContext& ctx) override {
        if (ctx.numOutputs < 1) return;
        Patch p;
        for (int j = 0; j < Count; j++) {
            float x = get(j);
            p[j] = std::isfinite(x) ? x : param(j).def;
        }
        float rate = ctx.sampleRate >= 16000 && ctx.sampleRate <= 192000 ? float(ctx.sampleRate) : 44100;
        if (clear.exchange(false, std::memory_order_acq_rel) || sr != rate) {
            sr = rate;
            fx.sr = sr;
            fx.clear();
            for (auto& v : voice) v.kill();
            for (auto& k : ctrl) k = Controls{};
            stackN = 0; sequence = 0; lastPitch = -1; freePhase = freeCycle = 0; volume = 0;
            std::fill(shown, shown + kLive, -1);
            std::fill(barLevel, barLevel + kBars, 0.0f);
            liveQuiet = int(2 * sr);
        }
        derive(p, ctx);
        Fx::Set set = effects(p, ctx);
        float volumeTarget = set.volume;
        if (volume <= 0) volume = volumeTarget;
        int event = 0, done = 0;
        while (done < ctx.numFrames) {
            while (event < ctx.numMidiEvents && ctx.midi[event].sampleOffset <= done) midi(ctx.midi[event++]);
            int n = std::min(TICK, ctx.numFrames - done);
            if (event < ctx.numMidiEvents) n = std::min(n, std::max(1, ctx.midi[event].sampleOffset - done));
            float l[TICK], r[TICK];
            for (int i = 0; i < n; i++) l[i] = r[i] = 0;
            for (int i = 0; i < ctl.limit; i++)
                if (voice[i].active()) voice[i].render(shared, ctl, ctrl[voice[i].ch], l, r, n);
            for (int i = ctl.limit; i < MAXV; i++)       // voices beyond a lowered limit let go
                if (voice[i].active()) {
                    if (!voice[i].releasing) voice[i].off(false);
                    voice[i].render(shared, ctl, ctrl[voice[i].ch], l, r, n);
                }
            volume += (volumeTarget - volume) * std::min(1.0f, n / (0.01f * sr));
            set.volume = volume;
            fx.process(l, r, n, set);
            for (int i = 0; i < n; i++) {
                ctx.outputs[0][done + i] = l[i];
                if (ctx.numOutputs > 1) ctx.outputs[1][done + i] = r[i];
            }
            done += n;
        }
        while (event < ctx.numMidiEvents) midi(ctx.midi[event++]);
        show(ctx.numFrames);
    }
};
GC_PLUGIN_ENTRY(Morphz)
