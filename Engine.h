#pragma once
#include "Params.h"
#include "OscillatorRack.h"
#include <cmath>

// Particle positions shared with the GUI (visualiser).
struct SharedViz
{
    std::atomic<float> x[16], y[16], a[16];
    std::atomic<int> active { 0 };
    SharedViz() { for (int i = 0; i < 16; ++i) { x[i] = 0.f; y[i] = 0.f; a[i] = 0.f; } }
};

// ------------------------------------------------------------------ wavetable
// 8 band-limited frames, 10 mip levels, built once at start-up.
class WaveTable
{
public:
    static constexpr int SIZE = 2048, FRAMES = 8, LEVELS = 10;
    WaveTable() { build(); }

    float read (int lvl, float pos, float ph) const
    {
        const float fpos = juce::jlimit (0.f, 1.f, pos) * (float) (FRAMES - 1);
        const int f0 = juce::jmin ((int) fpos, FRAMES - 2);
        const float fr = fpos - (float) f0;
        const float* t0 = frame (lvl, f0);
        const float* t1 = frame (lvl, f0 + 1);
        const float idx = ph * (float) SIZE;
        const int i = juce::jlimit (0, SIZE - 1, (int) idx);
        const float fi = idx - (float) i;
        const float a = t0[i] + (t0[i + 1] - t0[i]) * fi;
        const float b = t1[i] + (t1[i + 1] - t1[i]) * fi;
        return a + (b - a) * fr;
    }

private:
    std::vector<float> data;
    const float* frame (int l, int f) const { return &data[((size_t) l * FRAMES + (size_t) f) * (SIZE + 1)]; }
    float* frameW (int l, int f) { return &data[((size_t) l * FRAMES + (size_t) f) * (SIZE + 1)]; }

    static float amp (int f, int n)
    {
        const float x = (float) n;
        switch (f)
        {
            case 0: return n == 1 ? 1.f : 0.f;                                          // sine
            case 1: return (n & 1) ? ((((n - 1) / 2) & 1) ? -1.f : 1.f) / (x * x) : 0.f; // triangle
            case 2: return 1.f / x;                                                      // saw
            case 3: return (n & 1) ? 1.f / x : 0.f;                                      // square
            case 4: return (n & 1) ? 1.f / std::pow (x, 0.55f) : 0.f;                    // hollow
            case 5: {                                                                    // formant
                const float fm = std::exp (-((x - 5.f) * (x - 5.f)) / 6.f) * 3.f
                               + std::exp (-((x - 13.f) * (x - 13.f)) / 16.f) * 2.f;
                return (fm + (n == 1 ? 0.8f : 0.f)) / x;
            }
            case 6: return (n % 3 == 1) ? 1.f / std::pow (x, 0.7f) : 0.1f / x;           // glass
            default: return n <= 96 ? (float) ((n * n) % 7) / 7.f / std::sqrt (x) : 0.f; // digital
        }
    }

    void build()
    {
        data.assign ((size_t) LEVELS * FRAMES * (SIZE + 1), 0.f);
        std::vector<float> lut ((size_t) SIZE);
        for (int i = 0; i < SIZE; ++i)
            lut[(size_t) i] = std::sin (6.28318530718f * (float) i / (float) SIZE);

        for (int f = 0; f < FRAMES; ++f)
        {
            float scale = 1.f;
            for (int l = 0; l < LEVELS; ++l)
            {
                float* t = frameW (l, f);
                const int maxH = 1024 >> l;
                for (int n = 1; n <= maxH; ++n)
                {
                    const float a = amp (f, n);
                    if (a == 0.f) continue;
                    for (int i = 0; i < SIZE; ++i)
                        t[i] += a * lut[(size_t) ((n * i) & (SIZE - 1))];
                }
                if (l == 0)
                {
                    float pk = 0.f;
                    for (int i = 0; i < SIZE; ++i) pk = juce::jmax (pk, std::abs (t[i]));
                    scale = pk > 0.f ? 0.9f / pk : 1.f;
                }
                for (int i = 0; i < SIZE; ++i) t[i] *= scale;
                t[SIZE] = t[0];
            }
        }
    }
};

inline const WaveTable& wavetable() { static WaveTable t; return t; }

struct SampleData
{
    juce::AudioBuffer<float> audio;
    double sampleRate = 44100.0;
};

// ------------------------------------------------------------------ filter
struct SVF
{
    float ic1 = 0.f, ic2 = 0.f;
    inline float process (float x, float a1, float a2, float a3, float k, int type)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1;
        ic2 = 2.f * v2 - ic2;
        switch (type)
        {
            case 0:  return v2;
            case 1:  return k * v1;
            case 2:  return x - k * v1 - v2;
            default: return x - k * v1;
        }
    }
};

// ------------------------------------------------------------------ voice
class GravSound : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

class GravVoice : public juce::SynthesiserVoice
{
public:
    GravVoice (juce::AudioProcessorValueTreeState& s, SharedViz& vz,
               std::atomic<float>& wh, std::atomic<float>& bd, const OscillatorRack& oscillatorRack,
               const std::array<std::atomic<const SampleData*>, OscillatorRackState::maxSlots>& sampleSources)
        : viz (vz), wheel (wh), bend (bd), rack (oscillatorRack), samples (sampleSources)
    {
        for (int i = 0; i < P_COUNT; ++i) raw[i] = s.getRawParameterValue (kSpecs[i].id);
        for (size_t slot = 0; slot < OscillatorRackState::maxSlots; ++slot)
            for (int param = 0; param < OSC_PARAM_COUNT; ++param)
                rawOsc[slot][(size_t) param] = s.getRawParameterValue (oscillatorParamID ((int) slot, param));
    }

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<GravSound*> (s) != nullptr; }

    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int) override
    {
        refreshParams();
        noteNum = midiNote;
        freq = juce::MidiMessage::getMidiNoteInHertz (midiNote);
        vel = velocity;
        ctr = 0;
        rnd = rng.nextFloat() * 2.f - 1.f;
        for (size_t slot = 0; slot < OscillatorRackState::maxSlots; ++slot)
        {
            for (int u = 0; u < MAXU; ++u)
                oscPhase[slot][u] = std::fmod (oscV[slot][OP_PHASE] + (float) u / (float) MAXU * 0.01f, 1.f);
            samplePosition[slot] = 0.0;
            samplerFinished[slot] = false;
            grainClock[slot] = 0.0;
            for (int grain = 0; grain < GRAINS; ++grain)
                grains[slot][grain] = {};
            for (int particle = 0; particle < 16; ++particle)
            {
                gravityX[slot][particle] = rng.nextFloat() * 4.f - 2.f;
                gravityY[slot][particle] = rng.nextFloat() * 4.f - 2.f;
                gravityVx[slot][particle] = gravityVy[slot][particle] = 0.f;
                gravityPhase[slot][particle] = 0.f;
                gravityAmp[slot][particle] = gravityTarget[slot][particle] = 0.f;
            }
            lastSample[slot] = nullptr;
        }
        subPh = 0.f; lph[0] = lph[1] = 0.f; lsh[0] = lsh[1] = 0.f; env2 = 0.f; energy = 0.f;
        fl = SVF(); fr = SVF();
        ampEnv.setSampleRate (getSampleRate()); modEnv.setSampleRate (getSampleRate());
        ampEnv.setParameters ({ v[AE_A], v[AE_D], v[AE_S], v[AE_R] });
        modEnv.setParameters ({ v[ME_A], v[ME_D], v[ME_S], v[ME_R] });
        ampEnv.noteOn(); modEnv.noteOn();
    }

    void stopNote (float, bool allowTail) override
    {
        if (allowTail) { ampEnv.noteOff(); modEnv.noteOff(); }
        else { ampEnv.reset(); modEnv.reset(); clearCurrentNote(); }
    }

    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        if (! isVoiceActive()) return;
        refreshParams();
        ampEnv.setParameters ({ v[AE_A], v[AE_D], v[AE_S], v[AE_R] });
        modEnv.setParameters ({ v[ME_A], v[ME_D], v[ME_S], v[ME_R] });

        const auto& rackState = rack.getAudioState();
        const WaveTable& wt = wavetable();
        float* L = out.getWritePointer (0, start);
        float* R = out.getNumChannels() > 1 ? out.getWritePointer (1, start) : nullptr;
        const float twoPi = 6.2831853f;

        for (int s = 0; s < num; ++s)
        {
            if (ctr-- <= 0) { ctr = CTRL; controlTick(); }
            bool hasBassModule = false;
            for (int slot = 0; slot < rackState.count; ++slot)
                hasBassModule = hasBassModule || rackState.slots[(size_t) slot].kind == OscillatorKind::bass;
            float sub = 0.f;
            if (! hasBassModule && subLevel > 0.001f)
            {
                sub = std::sin (subPh) * subLevel * 0.6f;
                subPh += incSub; if (subPh > twoPi) subPh -= twoPi;
            }
            const float nz = noiseLevel > 0.001f ? (rng.nextFloat() * 2.f - 1.f) * noiseLevel * 0.5f : 0.f;

            float dryL = sub + nz, dryR = dryL, sendL = 0.f, sendR = 0.f;
            for (int slot = 0; slot < rackState.count; ++slot)
            {
                const auto& module = rackState.slots[(size_t) slot];
                if (! module.enabled)
                    continue;
                const auto type = module.kind;
                const float level = runtimeLevel[(size_t) slot];
                const float pan = oscV[(size_t) slot][OP_PAN];
                float signal = 0.f;
                float moduleL = 0.f, moduleR = 0.f;
                if (type == OscillatorKind::wavetable)
                {
                    const int count = juce::jlimit (1, MAXU, (int) oscV[(size_t) slot][OP_UNISON]);
                    const float norm = 1.f / std::sqrt ((float) count);
                    for (int u = 0; u < count; ++u)
                    {
                        float phase = oscPhase[(size_t) slot][u];
                        const float warped = runtimeWarp[(size_t) slot] > 0.001f
                            ? std::pow (phase, 1.f + 3.f * runtimeWarp[(size_t) slot]) : phase;
                        const float wave = wt.read (oscLevel[(size_t) slot][u],
                                                    runtimeWave[(size_t) slot], warped);
                        const float spread = count > 1
                            ? ((float) u / (float) (count - 1) * 2.f - 1.f) * oscV[(size_t) slot][OP_SPREAD]
                            : 0.f;
                        const float voicePan = juce::jlimit (-1.f, 1.f, pan + spread);
                        moduleL += wave * std::sqrt (0.5f * (1.f - voicePan));
                        moduleR += wave * std::sqrt (0.5f * (1.f + voicePan));
                        phase += oscIncrement[(size_t) slot][u];
                        if (phase >= 1.f) phase -= 1.f;
                        oscPhase[(size_t) slot][u] = phase;
                    }
                    moduleL *= norm;
                    moduleR *= norm;
                }
                else if (type == OscillatorKind::sampler)
                    signal = renderSampler ((size_t) slot);
                else if (type == OscillatorKind::granular)
                    signal = renderGranular ((size_t) slot);
                else if (type == OscillatorKind::gravity)
                    signal = renderGravity ((size_t) slot);
                else if (type == OscillatorKind::bass)
                {
                    float phase = oscPhase[(size_t) slot][0];
                    signal = bassWave (phase, (int) oscV[(size_t) slot][OP_BASS_SHAPE],
                                       oscIncrement[(size_t) slot][0]);
                    phase += oscIncrement[(size_t) slot][0];
                    if (phase >= 1.f) phase -= 1.f;
                    oscPhase[(size_t) slot][0] = phase;
                }
                if (type != OscillatorKind::wavetable)
                {
                    moduleL = signal * std::sqrt (0.5f * (1.f - pan));
                    moduleR = signal * std::sqrt (0.5f * (1.f + pan));
                }
                const float left = moduleL * level;
                const float right = moduleR * level;
                if (oscV[(size_t) slot][OP_FILTER] >= 0.5f)
                {
                    sendL += left;
                    sendR += right;
                }
                else
                {
                    dryL += left;
                    dryR += right;
                }
            }
            float xl = dryL, xr = dryR;
            float flInL = sendL, flInR = sendR;
            if (drive > 0.001f)
            {
                flInL = std::tanh (flInL * dg) * dgc;
                flInR = std::tanh (flInR * dg) * dgc;
            }
            xl += fl.process (flInL, fa1, fa2, fa3, fk, ftype) * fcomp;
            xr += fr.process (flInR, fa1, fa2, fa3, fk, ftype) * fcomp;

            const float e = ampEnv.getNextSample();
            env2 = modEnv.getNextSample();
            if (! ampEnv.isActive()) { clearCurrentNote(); break; }

            const float g = e * gain;
            L[s] += xl * g;
            if (R != nullptr) R[s] += xr * g;
        }
    }

private:
    static constexpr int CTRL = 16, MAXU = 7, GRAINS = 8;

    struct Grain
    {
        double position = 0.0;
        int age = 0, length = 0;
        bool active = false;
    };

    SharedViz& viz;
    std::atomic<float>& wheel;
    std::atomic<float>& bend;
    const OscillatorRack& rack;
    const std::array<std::atomic<const SampleData*>, OscillatorRackState::maxSlots>& samples;
    const std::atomic<float>* raw[P_COUNT];
    std::array<std::array<const std::atomic<float>*, OSC_PARAM_COUNT>,
               OscillatorRackState::maxSlots> rawOsc {};
    float oscV[OscillatorRackState::maxSlots][OSC_PARAM_COUNT] = {};
    float runtimeLevel[OscillatorRackState::maxSlots] = {};
    float runtimeWave[OscillatorRackState::maxSlots] = {};
    float runtimeWarp[OscillatorRackState::maxSlots] = {};
    float runtimeDetune[OscillatorRackState::maxSlots] = {};
    float runtimeGravityPull[OscillatorRackState::maxSlots] = {};
    float runtimeGravityChaos[OscillatorRackState::maxSlots] = {};
    float runtimeGravityBright[OscillatorRackState::maxSlots] = {};
    float runtimeGravitySwirl[OscillatorRackState::maxSlots] = {};
    const SampleData* oscSample[OscillatorRackState::maxSlots] = {};
    const SampleData* lastSample[OscillatorRackState::maxSlots] = {};
    float oscPhase[OscillatorRackState::maxSlots][MAXU] = {};
    float oscIncrement[OscillatorRackState::maxSlots][MAXU] = {};
    int oscLevel[OscillatorRackState::maxSlots][MAXU] = {};
    float sampleIncrement[OscillatorRackState::maxSlots] = {};
    double samplePosition[OscillatorRackState::maxSlots] = {};
    bool samplerFinished[OscillatorRackState::maxSlots] = {};
    double grainClock[OscillatorRackState::maxSlots] = {};
    Grain grains[OscillatorRackState::maxSlots][GRAINS] = {};
    int nextGrain[OscillatorRackState::maxSlots] = {};
    float gravityX[OscillatorRackState::maxSlots][16] = {};
    float gravityY[OscillatorRackState::maxSlots][16] = {};
    float gravityVx[OscillatorRackState::maxSlots][16] = {};
    float gravityVy[OscillatorRackState::maxSlots][16] = {};
    float gravityPhase[OscillatorRackState::maxSlots][16] = {};
    float gravityIncrement[OscillatorRackState::maxSlots][16] = {};
    float gravityAmp[OscillatorRackState::maxSlots][16] = {};
    float gravityTarget[OscillatorRackState::maxSlots][16] = {};
    float v[P_COUNT] = {};
    juce::Random rng;
    juce::ADSR ampEnv, modEnv;
    SVF fl, fr;

    int noteNum = 60, ctr = 0, ftype = 0;
    double freq = 440.0;
    float vel = 1.f, rnd = 0.f, env2 = 0.f, energy = 0.f;
    float subPh = 0.f, incSub = 0.f, lph[2] = {}, lsh[2] = {};
    float subLevel = 0.f, noiseLevel = 0.f, drive = 0.f, dg = 1.f, dgc = 1.f, gain = 0.f,
          fa1 = 0.f, fa2 = 0.f, fa3 = 0.f, fk = 1.f, fcomp = 1.f;

    void refreshParams()
    {
        for (int i = 0; i < P_COUNT; ++i)
            v[i] = raw[i]->load (std::memory_order_relaxed);
        for (size_t slot = 0; slot < OscillatorRackState::maxSlots; ++slot)
        {
            for (int param = 0; param < OSC_PARAM_COUNT; ++param)
                oscV[slot][param] = rawOsc[slot][(size_t) param]->load (std::memory_order_relaxed);
            oscSample[slot] = samples[slot].load (std::memory_order_acquire);
            if (oscSample[slot] != lastSample[slot])
            {
                lastSample[slot] = oscSample[slot];
                samplePosition[slot] = -1.0;
                samplerFinished[slot] = false;
                grainClock[slot] = 0.0;
                for (int grain = 0; grain < GRAINS; ++grain)
                    grains[slot][grain].active = false;
            }
        }
    }

    static float cl (float x, float a, float b) { return juce::jlimit (a, b, x); }

    void controlTick()
    {
        const float sr = (float) getSampleRate();
        const float dtc = (float) CTRL / sr;

        // LFOs
        float lfo[2];
        for (int k = 0; k < 2; ++k)
        {
            lph[k] += v[L1_RATE + 2 * k] * dtc;
            if (lph[k] >= 1.f) { lph[k] -= 1.f; lsh[k] = rng.nextFloat() * 2.f - 1.f; }
            const float ph = lph[k];
            switch ((int) v[L1_SHAPE + 2 * k])
            {
                case 0:  lfo[k] = std::sin (6.2831853f * ph); break;
                case 1:  lfo[k] = 1.f - 4.f * std::abs (ph - 0.5f); break;
                case 2:  lfo[k] = 2.f * ph - 1.f; break;
                case 3:  lfo[k] = ph < 0.5f ? 1.f : -1.f; break;
                default: lfo[k] = lsh[k]; break;
            }
        }

        // modulation sources
        float src[SRC_COUNT] = {};
        src[SRC_LFO1] = lfo[0]; src[SRC_LFO2] = lfo[1]; src[SRC_ENV2] = env2; src[SRC_VEL] = vel;
        src[SRC_KEY] = cl (((float) noteNum - 60.f) / 36.f, -1.f, 1.f);
        src[SRC_WHEEL] = wheel.load();
        src[SRC_MAC1] = v[MAC1]; src[SRC_MAC2] = v[MAC2]; src[SRC_MAC3] = v[MAC3]; src[SRC_MAC4] = v[MAC4];
        src[SRC_GRAV] = energy; src[SRC_RAND] = rnd;

        // modulation matrix
        float mod[DST_COUNT] = {};
        for (int i = 0; i < 8; ++i)
        {
            const int s = (int) v[MS1_SRC + 3 * i], d = (int) v[MS1_DST + 3 * i];
            if (s > 0 && s < SRC_COUNT && d > 0 && d < DST_COUNT)
                mod[d] += src[s] * v[MS1_AMT + 3 * i];
        }

        subLevel = v[SUB_LEVEL]; noiseLevel = v[NOISE_LEVEL];
        drive = cl (v[F_DRIVE] + mod[DST_DRIVE], 0.f, 1.f);
        dg = 1.f + drive * 8.f; dgc = (1.f + drive * 1.5f) / dg;
        gain = vel * 0.3f * cl (1.f + mod[DST_VOL], 0.f, 2.f);

        const float bendSemi = bend.load() * 2.f;
        const float pitchMod = mod[DST_PITCH] * 24.f + bendSemi;

        // filter
        const float cutOct = mod[DST_CUTOFF] * 7.f + v[F_KEY] * ((float) noteNum - 60.f) / 12.f;
        const float fc = juce::jlimit (20.f, sr * 0.45f, v[F_CUT] * std::pow (2.f, cutOct));
        const float res = cl (v[F_RES] + mod[DST_RES] * 0.5f, 0.f, 1.f);
        const float g = std::tan (3.14159265f * fc / sr);
        fk = 2.f - 1.92f * res;
        fa1 = 1.f / (1.f + g * (g + fk)); fa2 = g * fa1; fa3 = g * fa2;
        fcomp = 1.f - 0.35f * res;
        ftype = (int) v[F_TYPE];

        incSub = 6.2831853f * (float) freq * 0.5f * std::pow (2.f, pitchMod / 12.f) / sr;

        const auto& activeRack = rack.getAudioState();
        bool visualisedGravity = false;
        float gravityEnergy = 0.f;
        for (int slot = 0; slot < activeRack.count; ++slot)
        {
            const auto& module = activeRack.slots[(size_t) slot];
            if (! module.enabled)
                continue;
            const size_t index = (size_t) slot;
            runtimeLevel[index] = cl (oscV[index][OP_LEVEL]
                + (module.kind == OscillatorKind::wavetable ? mod[DST_ALEVEL]
                   : (module.kind == OscillatorKind::gravity ? mod[DST_BLEVEL] : 0.f)), 0.f, 1.f);
            runtimeWave[index] = cl (oscV[index][OP_WAVE] + mod[DST_WTPOS], 0.f, 1.f);
            runtimeWarp[index] = cl (oscV[index][OP_WARP] + mod[DST_WARP], 0.f, 1.f);
            runtimeDetune[index] = cl (oscV[index][OP_DETUNE] + mod[DST_DETUNE] * 0.5f, 0.f, 1.f);
            runtimeGravityPull[index] = cl (oscV[index][OP_WAVE] + mod[DST_GPULL] * 0.5f, 0.f, 1.f);
            runtimeGravityChaos[index] = cl (oscV[index][OP_WARP] + mod[DST_GCHAOS], 0.f, 1.f);
            runtimeGravityBright[index] = cl (oscV[index][OP_DETUNE] + mod[DST_GBRIGHT], 0.f, 1.f);
            runtimeGravitySwirl[index] = oscV[index][OP_SPREAD];
            const float semis = oscV[index][OP_OCT] * 12.f + oscV[index][OP_SEMI]
                              + oscV[index][OP_FINE] / 100.f + pitchMod;
            const float baseFrequency = juce::jmin ((float) freq * std::pow (2.f, semis / 12.f),
                                                     0.49f * sr);
            if (module.kind == OscillatorKind::wavetable)
            {
                const int count = juce::jlimit (1, MAXU, (int) oscV[index][OP_UNISON]);
                const float detune = runtimeDetune[index];
                for (int u = 0; u < count; ++u)
                {
                    const float position = count > 1 ? (float) u / (float) (count - 1) * 2.f - 1.f : 0.f;
                    const float oscillatorHz = juce::jmin (
                        baseFrequency * std::pow (2.f, position * detune * 60.f / 1200.f), 0.49f * sr);
                    oscIncrement[index][u] = oscillatorHz / sr;
                    const int maxHarmonic = (int) (0.45f * sr / juce::jmax (oscillatorHz, 1.f));
                    int mip = 0;
                    while (mip < WaveTable::LEVELS - 1 && (1024 >> mip) > maxHarmonic) ++mip;
                    oscLevel[index][u] = mip;
                }
            }
            else
                oscIncrement[index][0] = baseFrequency / sr;

            if (module.kind == OscillatorKind::sampler || module.kind == OscillatorKind::granular)
            {
                const auto* sample = oscSample[index];
                sampleIncrement[index] = sample != nullptr
                    ? (float) (sample->sampleRate / juce::jmax (getSampleRate(), 1.0))
                        * baseFrequency / 261.625565f
                    : 0.f;
            }
            if (module.kind == OscillatorKind::gravity)
            {
                const float pull = 0.3f + runtimeGravityPull[index] * 19.7f;
                const float chaos = runtimeGravityChaos[index];
                const float bright = runtimeGravityBright[index];
                const float swirl = runtimeGravitySwirl[index];
                const float dt = (float) CTRL / sr * 60.f;
                float slotEnergy = 0.f;
                for (int particle = 0; particle < 16; ++particle)
                {
                    const float x = gravityX[index][particle], y = gravityY[index][particle];
                    const float radiusSquared = x * x + y * y + 0.05f;
                    const float radius = std::sqrt (radiusSquared);
                    const float acceleration = pull * 0.5f / radiusSquared;
                    gravityVx[index][particle] += (-x / radius * acceleration - y / radius * acceleration * swirl) * dt
                                                  + (rng.nextFloat() - 0.5f) * chaos * 5.f * dt;
                    gravityVy[index][particle] += (-y / radius * acceleration + x / radius * acceleration * swirl) * dt
                                                  + (rng.nextFloat() - 0.5f) * chaos * 5.f * dt;
                    gravityVx[index][particle] = juce::jlimit (-6.f, 6.f, gravityVx[index][particle] * 0.9985f);
                    gravityVy[index][particle] = juce::jlimit (-6.f, 6.f, gravityVy[index][particle] * 0.9985f);
                    gravityX[index][particle] += gravityVx[index][particle] * dt;
                    gravityY[index][particle] += gravityVy[index][particle] * dt;
                    if (std::abs (gravityX[index][particle]) > 2.f)
                    {
                        gravityVx[index][particle] = -gravityVx[index][particle];
                        gravityX[index][particle] = juce::jlimit (-2.f, 2.f, gravityX[index][particle]);
                    }
                    if (std::abs (gravityY[index][particle]) > 2.f)
                    {
                        gravityVy[index][particle] = -gravityVy[index][particle];
                        gravityY[index][particle] = juce::jlimit (-2.f, 2.f, gravityY[index][particle]);
                    }
                    const float speed = std::hypot (gravityVx[index][particle], gravityVy[index][particle]);
                    slotEnergy += speed;
                    const float partialHz = baseFrequency * (float) (particle + 1)
                                          * (1.f + speed * chaos * 0.03f);
                    gravityTarget[index][particle] = partialHz > 0.45f * sr ? 0.f
                        : (1.f / (1.f + radius * 2.f))
                            / std::pow ((float) (particle + 1), 1.1f - bright * 0.9f);
                    gravityIncrement[index][particle] = 6.2831853f * partialHz / sr;
                    if (! visualisedGravity)
                    {
                        viz.x[particle].store (gravityX[index][particle], std::memory_order_relaxed);
                        viz.y[particle].store (gravityY[index][particle], std::memory_order_relaxed);
                        viz.a[particle].store (gravityTarget[index][particle] * 2.f, std::memory_order_relaxed);
                    }
                }
                gravityEnergy += slotEnergy;
                visualisedGravity = true;
            }
        }
        energy = juce::jlimit (0.f, 1.f, gravityEnergy / 48.f);
    }

    float renderSampler (size_t slot)
    {
        const auto* sample = oscSample[slot];
        if (sample == nullptr || samplerFinished[slot] || sample->audio.getNumSamples() < 2)
            return 0.f;
        const int frames = sample->audio.getNumSamples();
        const int first = juce::jlimit (0, frames - 1, (int) (oscV[slot][OP_SAMPLE_START] * (float) frames));
        const int last = juce::jlimit (first + 1, frames, (int) (oscV[slot][OP_SAMPLE_END] * (float) frames));
        if (samplePosition[slot] < first || samplePosition[slot] >= last)
            samplePosition[slot] = (double) first;
        const int index = (int) samplePosition[slot];
        const int next = juce::jmin (index + 1, last - 1);
        const float fraction = (float) (samplePosition[slot] - (double) index);
        float value = 0.f;
        for (int channel = 0; channel < 2; ++channel)
        {
            const float* data = sample->audio.getReadPointer (channel);
            value += data[index] + (data[next] - data[index]) * fraction;
        }
        value *= 0.5f;
        samplePosition[slot] += sampleIncrement[slot];
        if (samplePosition[slot] >= last)
        {
            if (oscV[slot][OP_LOOP] >= 0.5f)
                samplePosition[slot] = first + std::fmod (samplePosition[slot] - first, (double) (last - first));
            else
            {
                samplePosition[slot] = -1.0;
                samplerFinished[slot] = true;
            }
        }
        if (samplePosition[slot] < 0.0)
            return 0.f;
        return value;
    }

    float renderGranular (size_t slot)
    {
        const auto* sample = oscSample[slot];
        if (sample == nullptr || sample->audio.getNumSamples() < 2)
            return 0.f;
        const int frames = sample->audio.getNumSamples();
        const int first = juce::jlimit (0, frames - 1, (int) (oscV[slot][OP_SAMPLE_START] * (float) frames));
        const int last = juce::jlimit (first + 1, frames, (int) (oscV[slot][OP_SAMPLE_END] * (float) frames));
        const double sr = getSampleRate();
        const float density = juce::jlimit (1.f, 60.f, oscV[slot][OP_GRAIN_DENSITY]);
        const double period = sr / density;
        grainClock[slot] += 1.0;
        if (grainClock[slot] >= period)
        {
            grainClock[slot] -= period;
            auto& grain = grains[slot][(size_t) nextGrain[slot]];
            nextGrain[slot] = (nextGrain[slot] + 1) % GRAINS;
            const int length = juce::jmax (2, (int) (oscV[slot][OP_GRAIN_SIZE] * sr));
            const double range = (double) (last - first);
            const double centre = (double) first + range * oscV[slot][OP_GRAIN_POSITION];
            const double jitter = (rng.nextDouble() - 0.5) * juce::jmin (range, (double) length);
            grain.position = juce::jlimit ((double) first, (double) (last - 1), centre + jitter);
            grain.age = 0;
            grain.length = length;
            grain.active = true;
        }

        float sum = 0.f;
        int activeGrains = 0;
        for (auto& grain : grains[slot])
        {
            if (! grain.active)
                continue;
            const int index = (int) grain.position;
            if (index >= last || grain.age >= grain.length)
            {
                grain.active = false;
                continue;
            }
            const int next = juce::jmin (index + 1, last - 1);
            const float fraction = (float) (grain.position - (double) index);
            const float left = sample->audio.getReadPointer (0)[index]
                             + (sample->audio.getReadPointer (0)[next] - sample->audio.getReadPointer (0)[index]) * fraction;
            const float right = sample->audio.getReadPointer (1)[index]
                              + (sample->audio.getReadPointer (1)[next] - sample->audio.getReadPointer (1)[index]) * fraction;
            const float phase = (float) grain.age / (float) grain.length;
            sum += (left + right) * 0.5f * (0.5f - 0.5f * std::cos (6.2831853f * phase));
            grain.position += sampleIncrement[slot];
            ++grain.age;
            ++activeGrains;
            if (grain.position >= last)
                grain.active = false;
        }
        return activeGrains > 0 ? sum / std::sqrt ((float) activeGrains) : 0.f;
    }

    float renderGravity (size_t slot)
    {
        float value = 0.f;
        for (int particle = 0; particle < 16; ++particle)
        {
            gravityAmp[slot][particle] += (gravityTarget[slot][particle] - gravityAmp[slot][particle]) * 0.01f;
            value += std::sin (gravityPhase[slot][particle]) * gravityAmp[slot][particle];
            gravityPhase[slot][particle] += gravityIncrement[slot][particle];
            if (gravityPhase[slot][particle] > 6.2831853f)
                gravityPhase[slot][particle] -= 6.2831853f;
        }
        return value * 0.5f;
    }

    static float bassWave (float phase, int shape, float increment)
    {
        const float dt = juce::jlimit (0.000001f, 0.49f, increment);
        const auto polyBlep = [dt] (float t)
        {
            if (t < dt)
            {
                t /= dt;
                return t + t - t * t - 1.f;
            }
            if (t > 1.f - dt)
            {
                t = (t - 1.f) / dt;
                return t * t + t + t + 1.f;
            }
            return 0.f;
        };
        if (shape == 1)
            return 1.f - 4.f * std::abs (phase - 0.5f);
        if (shape == 2)
            return 2.f * phase - 1.f - polyBlep (phase);
        if (shape == 3)
            return (phase < 0.5f ? 1.f : -1.f) + polyBlep (phase)
                 - polyBlep (phase < 0.5f ? phase + 0.5f : phase - 0.5f);
        return std::sin (6.2831853f * phase);
    }
};
