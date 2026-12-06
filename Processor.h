#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Params.h"
#include "Engine.h"
#include "Presets.h"

class GravProc : public juce::AudioProcessor
{
public:
    GravProc();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Astraeon"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void setPreset (int index);
    bool loadSampleFile (const juce::File& file, juce::String& error);
    const SampleData* getCurrentSample() const { return sampleData.load (std::memory_order_acquire); }

    juce::AudioProcessorValueTreeState apvts;
    SharedViz viz;
    std::atomic<int> currentPreset { 0 };

private:
    juce::AudioFormatManager audioFormats;
    juce::CriticalSection sampleStateLock;
    std::vector<std::unique_ptr<SampleData>> loadedSamples;
    size_t retainedSampleBytes = 0;
    std::atomic<const SampleData*> sampleData { nullptr };
    juce::String samplePath;
    juce::Synthesiser synth;
    std::atomic<float> wheel { 0.f }, bend { 0.f };
    juce::dsp::Chorus<float> chorus;
    juce::dsp::Phaser<float> phaser;
    bool phaserActive = false;
    juce::Reverb reverb;
    std::vector<float> dly[2];
    float distToneState[2] { 0.f, 0.f };
    int wp = 0, maxBlock = 512;
    double sr = 44100.0;
    const std::atomic<float>* raw[P_COUNT];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GravProc)
};
