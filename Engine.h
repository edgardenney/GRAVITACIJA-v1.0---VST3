#pragma once
#include "Params.h"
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
    juce::String name, path;
    double sampleRate = 44100.0;
    juce::AudioBuffer<float> audio;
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
               std::atomic<float>& wh, std::atomic<float>& bd,
               std::atomic<const SampleData*>& sample)
        : viz (vz), wheel (wh), bend (bd), sampleSource (sample)
    {
        for (int i = 0; i < P_COUNT; ++i) raw[i] = s.getRawParameterValue (kSpecs[i].id);
    }

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<GravSound*> (s) != nullptr; }

    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int) override
    {
        refreshParams();
        noteNum = midiNote;
        freq = juce::MidiMessage::getMidiNoteInHertz (midiNote);
        vel = velocity;
        ctr = 0;
        noteSample = sampleSource.load (std::memory_order_acquire);
        sampleLength = noteSample != nullptr ? noteSample->audio.getNumSamples() : 0;
        sampleLeft = noteSample != nullptr ? noteSample->audio.getReadPointer (0) : nullptr;
        sampleRight = noteSample != nullptr ? noteSample->audio.getReadPointer (1) : nullptr;
        samplePos = 0.0;
        grainCountdown = 0.0;
        samplerEnded = false;
        for (auto& grain : grains) grain.active = false;
        rnd = rng.nextFloat() * 2.f - 1.f;
        for (int u = 0; u < MAXU; ++u) phA[u] = rng.nextFloat();
        for (int i = 0; i < 16; ++i)
        {
            px[i] = rng.nextFloat() * 4.f - 2.f; py[i] = rng.nextFloat() * 4.f - 2.f;
            vx[i] = vy[i] = 0.f; phB[i] = 0.f; ampS[i] = 0.f; ampT[i] = 0.f; spd[i] = 0.f; incB[i] = 0.f;
        }
        subPh = 0.f;
        for (int i = 0; i < 3; ++i) { lph[i] = 0.f; lsh[i] = 0.f; }
        env2 = 0.f; energy = 0.f;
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

        const WaveTable& wt = wavetable();
        float* L = out.getWritePointer (0, start);
        float* R = out.getNumChannels() > 1 ? out.getWritePointer (1, start) : nullptr;
        const float twoPi = 6.2831853f;

        for (int s = 0; s < num; ++s)
        {
            if (ctr-- <= 0) { ctr = CTRL; controlTick(); }

            float aL = 0.f, aR = 0.f;
            if (sourceMode == 0)
            {
                for (int u = 0; u < nUni; ++u)
                {
                    const float p = phA[u];
                    const float pw = warp > 0.001f ? std::pow (p, 1.f + 3.f * warp) : p;
                    const float w = wt.read (lvl[u], wtpos, pw);
                    aL += w * gL[u]; aR += w * gR[u];
                    phA[u] += incA[u];
                    if (phA[u] >= 1.f) phA[u] -= 1.f;
                }
                aL *= aLevel * uniNorm; aR *= aLevel * uniNorm;
            }
            else if (sourceMode == 1)
            {
                renderGranular (aL, aR);
                aL *= aLevel; aR *= aLevel;
            }
            else
            {
                renderSampler (aL, aR);
                aL *= aLevel; aR *= aLevel;
            }

            float bm = 0.f;
            if (bLevel > 0.001f)
            {
                for (int i = 0; i < 16; ++i)
                {
                    bm += std::sin (phB[i]) * ampS[i];
                    ampS[i] += (ampT[i] - ampS[i]) * 0.01f;
                    phB[i] += incB[i];
                    if (phB[i] > twoPi) phB[i] -= twoPi;
                }
                bm *= bLevel * 0.5f;
            }

            float sub = 0.f;
            if (subLevel > 0.001f)
            {
                sub = std::sin (subPh) * subLevel * 0.6f;
                subPh += incSub; if (subPh > twoPi) subPh -= twoPi;
            }
            const float nz = noiseLevel > 0.001f ? (rng.nextFloat() * 2.f - 1.f) * noiseLevel * 0.5f : 0.f;

            const float mono = bm + sub + nz;
            float xl = aL + mono, xr = aR + mono;
            if (drive > 0.001f) { xl = std::tanh (xl * dg) * dgc; xr = std::tanh (xr * dg) * dgc; }

            const float yl = fl.process (xl, fa1, fa2, fa3, fk, ftype) * fcomp;
            const float yr = fr.process (xr, fa1, fa2, fa3, fk, ftype) * fcomp;

            const float e = ampEnv.getNextSample();
            env2 = modEnv.getNextSample();
            if (! ampEnv.isActive()) { clearCurrentNote(); break; }

            const float g = e * gain;
            L[s] += yl * g;
            if (R != nullptr) R[s] += yr * g;
        }
    }

private:
    static constexpr int CTRL = 16, MAXU = 7;

    SharedViz& viz;
    std::atomic<float>& wheel;
    std::atomic<float>& bend;
    std::atomic<const SampleData*>& sampleSource;
    const std::atomic<float>* raw[P_COUNT];
    float v[P_COUNT] = {};
    juce::Random rng;
    juce::ADSR ampEnv, modEnv;
    SVF fl, fr;
    struct Grain
    {
        double position = 0.0, increment = 1.0;
        int age = 0, length = 1;
        float pan = 0.f;
        bool active = false;
    };
    static constexpr int MAX_GRAINS = 32;
    Grain grains[MAX_GRAINS];
    const SampleData* noteSample = nullptr;
    const float* sampleLeft = nullptr;
    const float* sampleRight = nullptr;

    int noteNum = 60, ctr = 0, nUni = 1, ftype = 0;
    int sourceMode = 0, grainLength = 1, sampleLength = 0;
    double freq = 440.0, samplePos = 0.0;
    float grainPeriod = 1.f, grainCountdown = 0.f, grainPosition = 0.5f,
          grainJitter = 0.f, sampleIncrement = 1.f;
    bool samplerEnded = false;
    float vel = 1.f, rnd = 0.f, env2 = 0.f, energy = 0.f;
    float phA[MAXU] = {}, incA[MAXU] = {}, gL[MAXU] = {}, gR[MAXU] = {};
    int lvl[MAXU] = {};
    float px[16] = {}, py[16] = {}, vx[16] = {}, vy[16] = {}, phB[16] = {}, incB[16] = {},
          ampS[16] = {}, ampT[16] = {}, spd[16] = {};
    float subPh = 0.f, incSub = 0.f, lph[3] = {}, lsh[3] = {};
    float wtpos = 0.f, warp = 0.f, aLevel = 0.f, bLevel = 0.f, subLevel = 0.f, noiseLevel = 0.f,
          aSpread = 0.6f, drive = 0.f, dg = 1.f, dgc = 1.f, gain = 0.f, uniNorm = 1.f,
          fa1 = 0.f, fa2 = 0.f, fa3 = 0.f, fk = 1.f, fcomp = 1.f;

    void refreshParams() { for (int i = 0; i < P_COUNT; ++i) v[i] = raw[i]->load(); }

    static float cl (float x, float a, float b) { return juce::jlimit (a, b, x); }

    static float readSample (const float* data, int length, double position, bool loop)
    {
        if (data == nullptr || length <= 0) return 0.f;
        if (loop)
        {
            if (position >= (double) length || position < 0.0)
            {
                position = std::fmod (position, (double) length);
                if (position < 0.0) position += (double) length;
            }
        }
        else
            position = juce::jlimit (0.0, (double) (length - 1), position);

        const int index = (int) position;
        const int next = loop ? (index + 1) % length : juce::jmin (index + 1, length - 1);
        const float fraction = (float) (position - (double) index);
        return data[(size_t) index] + (data[(size_t) next] - data[(size_t) index]) * fraction;
    }

    void startGrain()
    {
        if (noteSample == nullptr || sampleLength <= 0) return;
        Grain* grain = nullptr;
        for (auto& candidate : grains)
            if (! candidate.active) { grain = &candidate; break; }
        if (grain == nullptr) return;

        const double length = (double) sampleLength;
        const double centre = (double) grainPosition * (length - 1.0);
        const double jitter = (double) (rng.nextFloat() * 2.f - 1.f)
                            * (double) grainJitter * length * 0.5;
        grain->position = std::fmod (centre + jitter + length, length);
        grain->increment = (double) sampleIncrement;
        grain->age = 0;
        grain->length = grainLength;
        grain->pan = (rng.nextFloat() * 2.f - 1.f) * aSpread;
        grain->active = true;
    }

    void renderSampler (float& outL, float& outR)
    {
        if (noteSample == nullptr || sampleLength <= 0 || samplePos >= (double) sampleLength)
            return;

        outL = readSample (sampleLeft, sampleLength, samplePos, false);
        outR = readSample (sampleRight, sampleLength, samplePos, false);
        samplePos += (double) sampleIncrement;
        if (samplePos >= (double) sampleLength && ! samplerEnded)
        {
            ampEnv.noteOff();
            modEnv.noteOff();
            samplerEnded = true;
        }
    }

    void renderGranular (float& outL, float& outR)
    {
        if (noteSample == nullptr || sampleLength <= 0) return;
        grainCountdown -= 1.f;
        if (grainCountdown <= 0.f)
        {
            startGrain();
            grainCountdown += grainPeriod;
        }

        float sumL = 0.f, sumR = 0.f;
        int active = 0;
        for (auto& grain : grains)
        {
            if (! grain.active) continue;
            if (grain.age >= grain.length) { grain.active = false; continue; }

            const float phase = (float) grain.age / (float) juce::jmax (1, grain.length - 1);
            const float window = 0.5f - 0.5f * std::cos (6.2831853f * phase);
            const float leftGain = std::sqrt (0.5f * (1.f - grain.pan));
            const float rightGain = std::sqrt (0.5f * (1.f + grain.pan));
            sumL += readSample (sampleLeft, sampleLength, grain.position, true) * window * leftGain;
            sumR += readSample (sampleRight, sampleLength, grain.position, true) * window * rightGain;
            ++active;

            grain.position += grain.increment;
            if (grain.position >= (double) sampleLength)
                grain.position = std::fmod (grain.position, (double) sampleLength);
            ++grain.age;
            if (grain.age >= grain.length) grain.active = false;
        }

        if (active > 0)
        {
            const float norm = 1.f / std::sqrt ((float) active);
            outL = sumL * norm;
            outR = sumR * norm;
        }
    }

    void controlTick()
    {
        const float sr = (float) getSampleRate();
        const float dtc = (float) CTRL / sr;

        // LFOs
        const int rateParams[3] = { L1_RATE, L2_RATE, L3_RATE };
        const int shapeParams[3] = { L1_SHAPE, L2_SHAPE, L3_SHAPE };
        float lfo[3];
        for (int k = 0; k < 3; ++k)
        {
            lph[k] += v[rateParams[k]] * dtc;
            if (lph[k] >= 1.f) { lph[k] -= 1.f; lsh[k] = rng.nextFloat() * 2.f - 1.f; }
            const float ph = lph[k];
            switch ((int) v[shapeParams[k]])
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
        src[SRC_LFO1] = lfo[0]; src[SRC_LFO2] = lfo[1]; src[SRC_LFO3] = lfo[2];
        src[SRC_ENV2] = env2; src[SRC_VEL] = vel;
        src[SRC_KEY] = cl (((float) noteNum - 60.f) / 36.f, -1.f, 1.f);
        src[SRC_WHEEL] = wheel.load();
        src[SRC_MAC1] = v[MAC1]; src[SRC_MAC2] = v[MAC2]; src[SRC_MAC3] = v[MAC3]; src[SRC_MAC4] = v[MAC4];
        src[SRC_GRAV] = energy; src[SRC_RAND] = rnd;

        // modulation matrix
        float mod[DST_COUNT] = {};
        for (int i = 0; i < 12; ++i)
        {
            const int s = (int) v[MS1_SRC + 3 * i], d = (int) v[MS1_DST + 3 * i];
            if (s > 0 && s < SRC_COUNT && d > 0 && d < DST_COUNT)
                mod[d] += src[s] * v[MS1_AMT + 3 * i];
        }

        wtpos = cl (v[A_WAVE] + mod[DST_WTPOS], 0.f, 1.f);
        warp = cl (v[A_WARP] + mod[DST_WARP], 0.f, 1.f);
        aLevel = cl (v[A_LEVEL] + mod[DST_ALEVEL], 0.f, 1.f);
        bLevel = cl (v[B_LEVEL] + mod[DST_BLEVEL], 0.f, 1.f);
        subLevel = cl (v[SUB_LEVEL] + mod[DST_SUB], 0.f, 1.f);
        noiseLevel = cl (v[NOISE_LEVEL] + mod[DST_NOISE], 0.f, 1.f);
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

        // oscillator A (wavetable + unison)
        const float semis = v[A_OCT] * 12.f + v[A_SEMI] + v[A_FINE] / 100.f
                          + pitchMod + mod[DST_AOCT] * 24.f;
        sourceMode = juce::jlimit (0, 2, (int) v[A_MODE]);
        const float playbackPitch = (float) freq / 261.625565f * std::pow (2.f, semis / 12.f);
        sampleIncrement = noteSample != nullptr
                        ? (float) (noteSample->sampleRate / (double) sr) * playbackPitch : playbackPitch;
        grainLength = juce::jmax (2, juce::roundToInt (v[GR_SIZE] * 0.001f * sr));
        grainPeriod = sr / juce::jmax (1.f, v[GR_DENSITY]);
        grainPosition = cl (v[GR_POS], 0.f, 1.f);
        grainJitter = cl (v[GR_JITTER], 0.f, 1.f);
        const float frA = (float) freq * std::pow (2.f, semis / 12.f);
        nUni = juce::jlimit (1, MAXU, (int) v[A_UNI]);
        uniNorm = 1.f / std::sqrt ((float) nUni);
        const float det = cl (v[A_DETUNE] + mod[DST_DETUNE] * 0.5f, 0.f, 1.f);
        aSpread = cl (v[A_SPREAD] + mod[DST_SPREAD], 0.f, 1.f);
        for (int u = 0; u < nUni; ++u)
        {
            const float pos = nUni > 1 ? ((float) u / (float) (nUni - 1)) * 2.f - 1.f : 0.f;
            const float f = juce::jmin (frA * std::pow (2.f, pos * det * 60.f / 1200.f), 0.49f * sr);
            incA[u] = f / sr;
            const int maxH = (int) (0.45f * sr / juce::jmax (f, 1.f));
            int l = 0;
            while (l < WaveTable::LEVELS - 1 && (1024 >> l) > maxH) ++l;
            lvl[u] = l;
            const float ang = (pos * aSpread + 1.f) * 0.7853982f;
            gL[u] = std::cos (ang); gR[u] = std::sin (ang);
        }
        incSub = 6.2831853f * (float) freq * 0.5f * std::pow (2.f, pitchMod / 12.f) / sr;

        // oscillator B: the gravity engine
        const float pull = juce::jmax (0.3f, v[B_PULL] + mod[DST_GPULL] * 10.f);
        const float chaos = cl (v[B_CHAOS] + mod[DST_GCHAOS], 0.f, 1.f);
        const float bright = cl (v[B_BRIGHT] + mod[DST_GBRIGHT], 0.f, 1.f);
        const float frB = (float) freq * std::pow (2.f, (v[B_OCT] * 12.f + pitchMod
                                                         + mod[DST_BOCT] * 24.f) / 12.f);
        const float swirl = cl (v[B_SWIRL] + mod[DST_SWIRL], 0.f, 1.f);
        gravityStep (pull, chaos, bright, swirl, frB, sr);

        for (int i = 0; i < 16; ++i)
        {
            viz.x[i].store (px[i]); viz.y[i].store (py[i]); viz.a[i].store (ampT[i] * 2.f);
        }
    }

    void gravityStep (float pull, float chaos, float bright, float swirl, float frB, float sr)
    {
        const float dt = (float) CTRL / sr * 60.f;
        float tot = 0.f;
        for (int i = 0; i < 16; ++i)
        {
            const float r2 = px[i] * px[i] + py[i] * py[i] + 0.05f;
            const float r = std::sqrt (r2);
            const float a = pull * 0.5f / r2;
            vx[i] += (-px[i] / r * a - py[i] / r * a * swirl) * dt + (rng.nextFloat() - 0.5f) * chaos * 5.f * dt;
            vy[i] += (-py[i] / r * a + px[i] / r * a * swirl) * dt + (rng.nextFloat() - 0.5f) * chaos * 5.f * dt;
            vx[i] = juce::jlimit (-6.f, 6.f, vx[i] * 0.9985f);
            vy[i] = juce::jlimit (-6.f, 6.f, vy[i] * 0.9985f);
            px[i] += vx[i] * dt; py[i] += vy[i] * dt;
            if (std::abs (px[i]) > 2.f) { vx[i] = -vx[i]; px[i] = juce::jlimit (-2.f, 2.f, px[i]); }
            if (std::abs (py[i]) > 2.f) { vy[i] = -vy[i]; py[i] = juce::jlimit (-2.f, 2.f, py[i]); }
            spd[i] = std::hypot (vx[i], vy[i]);
            tot += spd[i];

            const float pf = frB * (float) (i + 1) * (1.f + spd[i] * chaos * 0.03f);
            ampT[i] = pf > 0.45f * sr ? 0.f
                    : (1.f / (1.f + r * 2.f)) / std::pow ((float) (i + 1), 1.1f - bright * 0.9f);
            incB[i] = 6.2831853f * pf / sr;
        }
        energy = juce::jlimit (0.f, 1.f, tot / 48.f);
    }
};
