#pragma once
#include "Params.h"

struct Preset
{
    const char* name;
    const char* cat;
    std::vector<std::pair<int, float>> v;   // only values that differ from defaults
};

#define SL(n, s, d, a) { MS##n##_SRC, (float) (s) }, { MS##n##_DST, (float) (d) }, { MS##n##_AMT, (float) (a) }

inline const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p = {
        { "Init", "Init", {} },

        // ---------------------------------------------------------------- PADS
        { "Orbit Pad", "Pads", {
            { A_WAVE, .2f }, { A_UNI, 5 }, { A_DETUNE, .35f }, { AE_A, 1.2f }, { AE_R, 2.5f }, { AE_S, .9f },
            { F_CUT, 2500 }, { B_LEVEL, .35f }, { B_PULL, 4 }, { B_BRIGHT, .4f }, { CH_MIX, .3f }, { RV_MIX, .35f },
            { L1_RATE, .2f }, SL(1, SRC_LFO1, DST_WTPOS, .15f) } },
        { "Event Horizon", "Pads", {
            { A_WAVE, .6f }, { A_UNI, 7 }, { A_DETUNE, .5f }, { A_LEVEL, .5f }, { B_LEVEL, .6f }, { B_PULL, 12 },
            { B_CHAOS, .35f }, { AE_A, .8f }, { AE_R, 3.5f }, { F_CUT, 1800 }, { RV_MIX, .45f }, { DL_MIX, .25f },
            { L1_RATE, .3f }, SL(1, SRC_GRAV, DST_CUTOFF, .5f), SL(2, SRC_LFO1, DST_WARP, .3f), SL(3, SRC_ENV2, DST_WTPOS, .4f) } },
        { "Silk Strings", "Pads", {
            { A_WAVE, .286f }, { A_UNI, 6 }, { A_DETUNE, .3f }, { AE_A, .9f }, { AE_R, 1.8f }, { F_CUT, 3200 },
            { CH_MIX, .45f }, { RV_MIX, .3f }, { L1_RATE, .15f }, SL(1, SRC_LFO1, DST_WTPOS, .1f) } },
        { "Deep Space Drone", "Pads", {
            { A_WAVE, .5f }, { A_UNI, 5 }, { AE_A, 3 }, { AE_R, 5 }, { SUB_LEVEL, .4f }, { B_LEVEL, .5f }, { B_PULL, 3 },
            { F_CUT, 700 }, { L1_RATE, .08f }, { L2_RATE, .13f }, { RV_MIX, .6f },
            SL(1, SRC_LFO1, DST_WTPOS, .5f), SL(2, SRC_LFO2, DST_CUTOFF, .3f) } },
        { "Glass Choir", "Pads", {
            { A_WAVE, .714f }, { A_UNI, 3 }, { AE_A, .3f }, { AE_R, 1.5f }, { B_LEVEL, .25f }, { B_BRIGHT, .8f },
            { CH_MIX, .4f }, { RV_MIX, .4f }, { F_CUT, 6000 } } },

        // ---------------------------------------------------------------- LEADS
        { "Gravity Lead", "Leads", {
            { A_WAVE, .286f }, { A_UNI, 3 }, { A_DETUNE, .2f }, { B_LEVEL, .3f }, { B_PULL, 8 }, { B_CHAOS, .3f },
            { F_CUT, 3500 }, { F_RES, .3f }, { L1_RATE, 5.5f }, { DL_MIX, .22f }, { RV_MIX, .2f },
            SL(1, SRC_LFO1, DST_PITCH, .012f), SL(2, SRC_WHEEL, DST_CUTOFF, .4f) } },
        { "Supernova Stack", "Leads", {
            { A_WAVE, .3f }, { A_UNI, 7 }, { A_DETUNE, .6f }, { A_SPREAD, 1 }, { F_CUT, 6000 }, { AE_R, .6f },
            { CH_MIX, .3f }, { DL_MIX, .2f }, { RV_MIX, .3f }, SL(1, SRC_MAC1, DST_CUTOFF, .7f), SL(2, SRC_MAC2, DST_DETUNE, .5f) } },
        { "Hyper Saw", "Leads", {
            { A_WAVE, .286f }, { A_UNI, 7 }, { A_DETUNE, .45f }, { F_CUT, 9000 }, { F_RES, .15f }, { AE_R, .3f },
            { DL_MIX, .15f }, { RV_MIX, .2f } } },

        // ---------------------------------------------------------------- BASS
        { "Rubber Bass", "Bass", {
            { A_WAVE, .286f }, { A_OCT, -1 }, { SUB_LEVEL, .6f }, { F_CUT, 400 }, { F_RES, .4f }, { F_DRIVE, .4f },
            { ME_D, .25f }, { ME_S, .1f }, { AE_A, .002f }, { AE_S, .9f }, { RV_MIX, 0 }, SL(1, SRC_ENV2, DST_CUTOFF, .6f) } },
        { "Wobble Core", "Bass", {
            { A_WAVE, .286f }, { A_OCT, -1 }, { A_UNI, 3 }, { A_DETUNE, .15f }, { SUB_LEVEL, .5f }, { F_CUT, 300 },
            { F_RES, .5f }, { F_DRIVE, .5f }, { L1_RATE, 4 }, { RV_MIX, 0 }, SL(1, SRC_LFO1, DST_CUTOFF, .6f), SL(2, SRC_MAC1, DST_DRIVE, .5f) } },
        { "Mono Acid", "Bass", {
            { A_WAVE, .286f }, { A_OCT, -1 }, { F_RES, .85f }, { F_CUT, 500 }, { F_DRIVE, .3f }, { ME_D, .18f }, { ME_S, 0 },
            { AE_A, .001f }, { AE_D, .2f }, { AE_S, .7f }, { RV_MIX, 0 }, SL(1, SRC_ENV2, DST_CUTOFF, .75f) } },

        // ---------------------------------------------------------------- PLUCKS & KEYS
        { "Neon Pluck", "Plucks", {
            { A_WAVE, .43f }, { AE_S, 0 }, { AE_D, .35f }, { AE_R, .3f }, { F_CUT, 900 }, { F_RES, .35f },
            { ME_D, .3f }, { ME_S, 0 }, { DL_MIX, .25f }, SL(1, SRC_ENV2, DST_CUTOFF, .55f) } },
        { "Quantum Drip", "Plucks", {
            { A_WAVE, .143f }, { A_UNI, 2 }, { AE_S, 0 }, { AE_D, .25f }, { AE_R, .4f }, { B_LEVEL, .5f }, { B_CHAOS, .7f },
            { B_PULL, 15 }, { DL_TIME, 330 }, { DL_FB, .55f }, { DL_MIX, .35f }, { RV_MIX, .25f } } },
        { "Plasma Keys", "Keys", {
            { A_WAVE, .4f }, { A_UNI, 2 }, { A_DETUNE, .15f }, { AE_D, .8f }, { AE_S, .3f }, { F_CUT, 3000 },
            { ME_D, .5f }, { ME_S, .2f }, { CH_MIX, .35f }, { RV_MIX, .25f }, SL(1, SRC_ENV2, DST_WTPOS, .2f), SL(2, SRC_VEL, DST_CUTOFF, .3f) } },
        { "Vapor Brass", "Keys", {
            { A_WAVE, .286f }, { A_UNI, 4 }, { A_DETUNE, .2f }, { AE_A, .12f }, { ME_A, .15f }, { ME_D, .6f }, { ME_S, .5f },
            { F_CUT, 800 }, { RV_MIX, .2f }, SL(1, SRC_ENV2, DST_CUTOFF, .5f) } },

        // ---------------------------------------------------------------- BELLS
        { "Cosmic Bell", "Bells", {
            { A_WAVE, 0 }, { B_LEVEL, .8f }, { A_LEVEL, .4f }, { B_PULL, 2 }, { B_CHAOS, .1f }, { B_BRIGHT, .9f },
            { AE_A, .001f }, { AE_D, 2.5f }, { AE_S, 0 }, { AE_R, 3 }, { F_CUT, 12000 }, { RV_MIX, .4f }, { DL_MIX, .2f } } },
        { "Crystal Rain", "Bells", {
            { A_WAVE, .143f }, { A_UNI, 2 }, { B_LEVEL, .6f }, { B_BRIGHT, 1 }, { B_PULL, 3 }, { AE_A, .001f }, { AE_D, 1.8f },
            { AE_S, 0 }, { AE_R, 2 }, { F_CUT, 14000 }, { DL_MIX, .35f }, { RV_MIX, .5f }, SL(1, SRC_RAND, DST_PITCH, .0f) } },

        // ---------------------------------------------------------------- FX & DEMOS
        { "Dust Storm", "FX", {
            { NOISE_LEVEL, .5f }, { A_LEVEL, .2f }, { F_TYPE, 1 }, { F_CUT, 1500 }, { F_RES, .6f }, { L1_RATE, .15f },
            { L1_SHAPE, 4 }, { AE_A, 1.5f }, { AE_R, 3 }, { RV_MIX, .5f }, SL(1, SRC_LFO1, DST_CUTOFF, .5f), SL(2, SRC_LFO2, DST_RES, .3f) } },
        { "Black Hole", "FX", {
            { B_PULL, 20 }, { B_CHAOS, .9f }, { B_LEVEL, .9f }, { A_LEVEL, 0 }, { AE_A, 2 }, { AE_R, 4 }, { L1_RATE, .2f },
            { RV_MIX, .6f }, SL(1, SRC_GRAV, DST_CUTOFF, .6f), SL(2, SRC_LFO1, DST_GCHAOS, .4f) } },
        { "Macro Morph", "Demo", {
            { A_UNI, 4 }, { B_LEVEL, .4f }, { F_CUT, 1500 }, { CH_MIX, .3f }, { RV_MIX, .3f },
            SL(1, SRC_MAC1, DST_WTPOS, .8f), SL(2, SRC_MAC2, DST_CUTOFF, .7f), SL(3, SRC_MAC3, DST_GCHAOS, .8f), SL(4, SRC_MAC4, DST_DRIVE, .6f) } },
    };
    return p;
}
