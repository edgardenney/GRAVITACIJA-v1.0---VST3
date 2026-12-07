#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

// ---------------------------------------------------------------- modulation
enum ModSrc { SRC_NONE = 0, SRC_LFO1, SRC_LFO2, SRC_ENV2, SRC_VEL, SRC_KEY, SRC_WHEEL,
              SRC_MAC1, SRC_MAC2, SRC_MAC3, SRC_MAC4, SRC_GRAV, SRC_RAND, SRC_COUNT };
enum ModDst { DST_NONE = 0, DST_CUTOFF, DST_RES, DST_WTPOS, DST_WARP, DST_PITCH, DST_DETUNE,
              DST_GPULL, DST_GCHAOS, DST_GBRIGHT, DST_ALEVEL, DST_BLEVEL, DST_DRIVE, DST_VOL, DST_COUNT };

#define SRC_NAMES "None|LFO 1|LFO 2|Mod Env|Velocity|Key|Mod Wheel|Macro 1|Macro 2|Macro 3|Macro 4|Gravity|Random"
#define DST_NAMES "None|Cutoff|Resonance|WT Position|WT Warp|Pitch|Uni Detune|Gravity Pull|Gravity Chaos|Gravity Bright|Osc A Level|Osc B Level|Drive|Volume"

// ---------------------------------------------------------------- parameters
enum Prm {
    A_WAVE, A_WARP, A_OCT, A_SEMI, A_FINE, A_LEVEL, A_UNI, A_DETUNE, A_SPREAD,
    B_LEVEL, B_PULL, B_CHAOS, B_BRIGHT, B_OCT, B_SWIRL, SUB_LEVEL, NOISE_LEVEL,
    F_TYPE, F_CUT, F_RES, F_DRIVE, F_KEY,
    AE_A, AE_D, AE_S, AE_R, ME_A, ME_D, ME_S, ME_R,
    L1_RATE, L1_SHAPE, L2_RATE, L2_SHAPE,
    MAC1, MAC2, MAC3, MAC4,
    MS1_SRC, MS1_DST, MS1_AMT, MS2_SRC, MS2_DST, MS2_AMT, MS3_SRC, MS3_DST, MS3_AMT,
    MS4_SRC, MS4_DST, MS4_AMT, MS5_SRC, MS5_DST, MS5_AMT, MS6_SRC, MS6_DST, MS6_AMT,
    MS7_SRC, MS7_DST, MS7_AMT, MS8_SRC, MS8_DST, MS8_AMT,
    CH_MIX, CH_RATE, CH_DEPTH, DL_TIME, DL_FB, DL_MIX, RV_SIZE, RV_DAMP, RV_MIX, M_VOL,
    P_COUNT
};

enum OscillatorParam
{
    OP_LEVEL, OP_OCT, OP_SEMI, OP_FINE, OP_DETUNE, OP_PAN, OP_PHASE, OP_WAVE, OP_WARP,
    OP_UNISON, OP_SPREAD, OP_SAMPLE_START, OP_SAMPLE_END, OP_GRAIN_SIZE, OP_GRAIN_DENSITY,
    OP_GRAIN_POSITION, OP_BASS_SHAPE, OP_LOOP, OP_FILTER, OSC_PARAM_COUNT
};

struct OscillatorParamSpec
{
    const char* id;
    const char* name;
    float mn, mx, df, skew;
    int kind;
    const char* choices;
};

inline const OscillatorParamSpec kOscillatorParamSpecs[OSC_PARAM_COUNT] = {
    { "level",          "Level",          0.f, 1.f, 0.65f, 1.f, 0, "" },
    { "oct",            "Octave",        -4.f, 4.f, 0.f,   1.f, 1, "" },
    { "semi",           "Semitone",     -12.f, 12.f, 0.f,  1.f, 1, "" },
    { "fine",           "Fine",        -100.f, 100.f, 0.f, 1.f, 0, "" },
    { "detune",         "Detune",        0.f, 1.f, 0.2f,  1.f, 0, "" },
    { "pan",            "Pan",          -1.f, 1.f, 0.f,   1.f, 0, "" },
    { "phase",          "Phase",         0.f, 1.f, 0.f,   1.f, 0, "" },
    { "wave",           "Wave",          0.f, 1.f, 0.25f, 1.f, 0, "" },
    { "warp",           "Warp",          0.f, 1.f, 0.f,   1.f, 0, "" },
    { "unison",         "Unison",        1.f, 7.f, 1.f,   1.f, 1, "" },
    { "spread",         "Spread",        0.f, 1.f, 0.6f, 1.f, 0, "" },
    { "sample_start",   "Start",         0.f, 1.f, 0.f,   1.f, 0, "" },
    { "sample_end",     "End",           0.f, 1.f, 1.f,   1.f, 0, "" },
    { "grain_size",     "Grain Size",  0.01f, 0.5f, 0.12f, 0.4f, 0, "" },
    { "grain_density",  "Density",       1.f, 60.f, 12.f, 0.4f, 0, "" },
    { "grain_position", "Position",      0.f, 1.f, 0.5f,  1.f, 0, "" },
    { "bass_shape",     "Waveform",      0.f, 3.f, 0.f,   1.f, 2, "Sine|Triangle|Saw|Square" },
    { "loop",           "Loop Sample",   0.f, 1.f, 0.f,   1.f, 3, "" },
    { "filter",         "Filter Send",   0.f, 1.f, 1.f,   1.f, 3, "" }
};

inline juce::String oscillatorParamID (int slot, int param)
{
    jassert (slot >= 0 && slot < 32 && param >= 0 && param < OSC_PARAM_COUNT);
    return "osc" + juce::String (slot + 1) + "_" + kOscillatorParamSpecs[param].id;
}

struct Spec { const char* id; const char* name; float mn, mx, df, skew; int kind; const char* choices; };
// kind: 0 = float, 1 = int, 2 = choice

#define MSLOT(n) \
    { "ms" #n "_src", "Source", 0.f, (float) (SRC_COUNT - 1), 0.f, 1.f, 2, SRC_NAMES }, \
    { "ms" #n "_dst", "Dest",   0.f, (float) (DST_COUNT - 1), 0.f, 1.f, 2, DST_NAMES }, \
    { "ms" #n "_amt", "Amount", -1.f, 1.f, 0.f, 1.f, 0, "" },

inline const Spec kSpecs[] = {
    { "a_wave",   "Osc A WT Position", 0.f, 1.f, 0.25f, 1.f, 0, "" },
    { "a_warp",   "Osc A Warp",        0.f, 1.f, 0.f,   1.f, 0, "" },
    { "a_oct",    "Osc A Octave",     -2.f, 2.f, 0.f,   1.f, 1, "" },
    { "a_semi",   "Osc A Semitone",  -12.f, 12.f, 0.f,  1.f, 1, "" },
    { "a_fine",   "Osc A Fine",     -100.f, 100.f, 0.f, 1.f, 0, "" },
    { "a_level",  "Osc A Level",       0.f, 1.f, 0.7f,  1.f, 0, "" },
    { "a_uni",    "Osc A Unison",      1.f, 7.f, 1.f,   1.f, 1, "" },
    { "a_detune", "Osc A Detune",      0.f, 1.f, 0.25f, 1.f, 0, "" },
    { "a_spread", "Osc A Spread",      0.f, 1.f, 0.6f,  1.f, 0, "" },

    { "b_level",  "Gravity Level",     0.f, 1.f, 0.f,   1.f, 0, "" },
    { "b_pull",   "Gravity Pull",      0.5f, 20.f, 6.f, 0.6f, 0, "" },
    { "b_chaos",  "Gravity Chaos",     0.f, 1.f, 0.2f,  1.f, 0, "" },
    { "b_bright", "Gravity Bright",    0.f, 1.f, 0.5f,  1.f, 0, "" },
    { "b_oct",    "Gravity Octave",   -2.f, 2.f, 0.f,   1.f, 1, "" },
    { "b_swirl",  "Gravity Swirl",     0.f, 1.f, 0.3f,  1.f, 0, "" },
    { "sub_level",   "Sub Level",      0.f, 1.f, 0.f,   1.f, 0, "" },
    { "noise_level", "Noise Level",    0.f, 1.f, 0.f,   1.f, 0, "" },

    { "f_type",  "Filter Type",   0.f, 3.f, 0.f, 1.f, 2, "Low Pass|Band Pass|High Pass|Notch" },
    { "f_cut",   "Filter Cutoff", 20.f, 20000.f, 8000.f, 0.3f, 0, "" },
    { "f_res",   "Filter Resonance", 0.f, 1.f, 0.2f, 1.f, 0, "" },
    { "f_drive", "Filter Drive",  0.f, 1.f, 0.f, 1.f, 0, "" },
    { "f_key",   "Filter Key Track", 0.f, 1.f, 0.3f, 1.f, 0, "" },

    { "ae_a", "Amp Attack",  0.001f, 5.f, 0.005f, 0.4f, 0, "" },
    { "ae_d", "Amp Decay",   0.001f, 5.f, 0.4f,   0.4f, 0, "" },
    { "ae_s", "Amp Sustain", 0.f, 1.f, 0.8f, 1.f, 0, "" },
    { "ae_r", "Amp Release", 0.001f, 8.f, 0.4f,   0.4f, 0, "" },
    { "me_a", "Mod Attack",  0.001f, 5.f, 0.005f, 0.4f, 0, "" },
    { "me_d", "Mod Decay",   0.001f, 5.f, 0.5f,   0.4f, 0, "" },
    { "me_s", "Mod Sustain", 0.f, 1.f, 0.2f, 1.f, 0, "" },
    { "me_r", "Mod Release", 0.001f, 8.f, 0.5f,   0.4f, 0, "" },

    { "l1_rate",  "LFO 1 Rate",  0.05f, 30.f, 2.f,  0.4f, 0, "" },
    { "l1_shape", "LFO 1 Shape", 0.f, 4.f, 0.f, 1.f, 2, "Sine|Triangle|Saw|Square|Random" },
    { "l2_rate",  "LFO 2 Rate",  0.05f, 30.f, 0.5f, 0.4f, 0, "" },
    { "l2_shape", "LFO 2 Shape", 0.f, 4.f, 0.f, 1.f, 2, "Sine|Triangle|Saw|Square|Random" },

    { "mac1", "Macro 1", 0.f, 1.f, 0.f, 1.f, 0, "" },
    { "mac2", "Macro 2", 0.f, 1.f, 0.f, 1.f, 0, "" },
    { "mac3", "Macro 3", 0.f, 1.f, 0.f, 1.f, 0, "" },
    { "mac4", "Macro 4", 0.f, 1.f, 0.f, 1.f, 0, "" },

    MSLOT(1) MSLOT(2) MSLOT(3) MSLOT(4) MSLOT(5) MSLOT(6) MSLOT(7) MSLOT(8)

    { "ch_mix",   "Chorus Mix",   0.f, 1.f, 0.f,  1.f, 0, "" },
    { "ch_rate",  "Chorus Rate",  0.1f, 5.f, 0.8f, 1.f, 0, "" },
    { "ch_depth", "Chorus Depth", 0.f, 1.f, 0.4f, 1.f, 0, "" },
    { "dl_time",  "Delay Time",   20.f, 1200.f, 380.f, 0.6f, 0, "" },
    { "dl_fb",    "Delay Feedback", 0.f, 0.95f, 0.4f, 1.f, 0, "" },
    { "dl_mix",   "Delay Mix",    0.f, 1.f, 0.f,  1.f, 0, "" },
    { "rv_size",  "Reverb Size",  0.f, 1.f, 0.5f, 1.f, 0, "" },
    { "rv_damp",  "Reverb Damp",  0.f, 1.f, 0.5f, 1.f, 0, "" },
    { "rv_mix",   "Reverb Mix",   0.f, 1.f, 0.15f, 1.f, 0, "" },
    { "m_vol",    "Master Volume", 0.f, 1.f, 0.7f, 1.f, 0, "" },
};
static_assert (sizeof (kSpecs) / sizeof (Spec) == P_COUNT, "Spec table must match enum");

inline juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (int i = 0; i < P_COUNT; ++i)
    {
        const Spec& s = kSpecs[i];
        juce::String nm = s.name;
        if (i >= MS1_SRC && i < MS1_SRC + 24)
            nm = "Mod " + juce::String ((i - MS1_SRC) / 3 + 1) + " " + nm;

        if (s.kind == 2)
            l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { s.id, 1 }, nm,
                       juce::StringArray::fromTokens (s.choices, "|", ""), (int) s.df));
        else if (s.kind == 1)
            l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { s.id, 1 }, nm,
                       (int) s.mn, (int) s.mx, (int) s.df));
        else
        {
            juce::NormalisableRange<float> r (s.mn, s.mx);
            r.skew = s.skew;
            l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { s.id, 1 }, nm, r, s.df));
        }
    }

    for (int slot = 0; slot < 32; ++slot)
        for (int index = 0; index < OSC_PARAM_COUNT; ++index)
        {
            const auto& spec = kOscillatorParamSpecs[index];
            const auto id = oscillatorParamID (slot, index);
            const auto name = "OSC " + juce::String (slot + 1) + " " + spec.name;
            if (spec.kind == 2)
                l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name,
                           juce::StringArray::fromTokens (spec.choices, "|", ""), (int) spec.df));
            else if (spec.kind == 1)
                l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { id, 1 }, name,
                           (int) spec.mn, (int) spec.mx, (int) spec.df));
            else if (spec.kind == 3)
                l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name,
                           spec.df >= 0.5f));
            else
            {
                juce::NormalisableRange<float> range (spec.mn, spec.mx);
                range.skew = spec.skew;
                l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
                           range, spec.df));
            }
        }
    return l;
}
