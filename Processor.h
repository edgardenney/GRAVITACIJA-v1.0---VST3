#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Params.h"
#include "Engine.h"
#include "OscillatorRack.h"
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
    const juce::String getName() const override { return "CORE//SYNTH"; }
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
    bool addOscillatorSlot() { return rack.addSlot(); }
    bool removeOscillatorSlot (int index) { return rack.removeSlot (index); }
    bool duplicateOscillatorSlot (int index) { return rack.duplicateSlot (index); }
    bool moveOscillatorSlot (int from, int to) { return rack.moveSlot (from, to); }
    bool setOscillatorSlotEnabled (int index, bool enabled) { return rack.setEnabled (index, enabled); }
    bool setOscillatorSlotKind (int index, OscillatorKind kind) { return rack.setKind (index, kind); }
    OscillatorRackAppliedState getOscillatorRackState() const { return rack.getAppliedState(); }
    OscillatorRackState getDesiredOscillatorRackState() const { return rack.getDesiredState(); }
    bool hasPendingOscillatorRackChanges() const { return rack.hasPendingChanges(); }

    juce::AudioProcessorValueTreeState apvts;
    SharedViz viz;
    std::atomic<int> currentPreset { 0 };

private:
    OscillatorRack rack;
    juce::Synthesiser synth;
    std::atomic<float> wheel { 0.f }, bend { 0.f };
    juce::dsp::Chorus<float> chorus;
    juce::Reverb reverb;
    std::vector<float> dly[2];
    int wp = 0, maxBlock = 512;
    double sr = 44100.0;
    const std::atomic<float>* raw[P_COUNT];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GravProc)
};
