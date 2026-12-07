#include "Processor.h"

#include <iostream>

namespace
{
    bool expect (bool condition, const char* message)
    {
        if (! condition)
            std::cerr << "FAIL: " << message << '\n';
        return condition;
    }

    bool oscillatorProducesAudio (OscillatorKind kind, int slot, const juce::File& sampleFile)
    {
        GravProc processor;
        if (kind == OscillatorKind::sampler || kind == OscillatorKind::granular)
        {
            juce::String error;
            if (! processor.loadOscillatorSample (slot, sampleFile, error))
                return false;
        }
        for (int i = 0; i < (int) OscillatorRackState::maxSlots; ++i)
            processor.setOscillatorSlotEnabled (i, i == slot);
        auto* level = processor.apvts.getParameter (oscillatorParamID (slot, OP_LEVEL));
        if (level != nullptr)
            level->setValueNotifyingHost (level->convertTo0to1 (0.7f));
        processor.prepareToPlay (48000.0, 512);

        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
        float peak = 0.f;
        const int blockCount = kind == OscillatorKind::granular ? 12 : 2;
        for (int block = 0; block < blockCount; ++block)
        {
            processor.processBlock (buffer, midi);
            midi.clear();
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                    peak = juce::jmax (peak, std::abs (buffer.getSample (channel, sample)));
        }
        return peak > 0.000001f;
    }

    float wavetablePeakWithFilterSend (bool filterSend)
    {
        GravProc processor;
        for (int i = 0; i < (int) OscillatorRackState::maxSlots; ++i)
            processor.setOscillatorSlotEnabled (i, i == 0);
        const auto setParameter = [&processor] (const juce::String& id, float value)
        {
            if (auto* parameter = processor.apvts.getParameter (id))
                parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
        };
        setParameter ("f_cut", 20.f);
        setParameter ("f_res", 0.f);
        setParameter ("f_type", 0.f);
        setParameter ("rv_mix", 0.f);
        setParameter ("dl_mix", 0.f);
        setParameter ("ch_mix", 0.f);
        setParameter (oscillatorParamID (0, OP_FILTER), filterSend ? 1.f : 0.f);
        processor.prepareToPlay (48000.0, 512);

        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
        float peak = 0.f;
        for (int block = 0; block < 2; ++block)
        {
            processor.processBlock (buffer, midi);
            midi.clear();
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                    peak = juce::jmax (peak, std::abs (buffer.getSample (channel, sample)));
        }
        return peak;
    }
}

int main()
{
    juce::File sampleFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
        .getChildFile ("core-synth-test-" + juce::Uuid().toString() + ".wav");
    juce::WavAudioFormat wavFormat;
    std::unique_ptr<juce::OutputStream> output (sampleFile.createOutputStream());
    if (output == nullptr)
        return 1;
    std::unique_ptr<juce::AudioFormatWriter> writer (
        wavFormat.createWriterFor (output.release(), 48000.0, 1, 16, {}, 0));
    if (writer == nullptr)
        return 1;
    juce::AudioBuffer<float> sampleAudio (1, 8192);
    for (int i = 0; i < sampleAudio.getNumSamples(); ++i)
        sampleAudio.setSample (0, i, 0.6f * std::sin (6.2831853f * 220.f * (float) i / 48000.f));
    if (! writer->writeFromAudioSampleBuffer (sampleAudio, 0, sampleAudio.getNumSamples()))
        return 1;
    writer.reset();

    if (! expect (oscillatorProducesAudio (OscillatorKind::wavetable, 0, sampleFile),
                  "wavetable source produces MIDI-triggered audio")
        || ! expect (oscillatorProducesAudio (OscillatorKind::sampler, 1, sampleFile),
                     "sampler source produces MIDI-triggered audio")
        || ! expect (oscillatorProducesAudio (OscillatorKind::granular, 2, sampleFile),
                     "granular source produces MIDI-triggered audio")
        || ! expect (oscillatorProducesAudio (OscillatorKind::gravity, 3, sampleFile),
                     "gravity source produces MIDI-triggered audio")
        || ! expect (oscillatorProducesAudio (OscillatorKind::bass, 4, sampleFile),
                     "bass source produces MIDI-triggered audio"))
        return 1;
    const float filteredPeak = wavetablePeakWithFilterSend (true);
    const float bypassedPeak = wavetablePeakWithFilterSend (false);
    if (! expect (bypassedPeak > filteredPeak * 5.f,
                  "per-oscillator filter send switches between filtered and dry signal paths"))
        return 1;

    GravProc topology;
    juce::String topologyError;
    if (! topology.loadOscillatorSample (1, sampleFile, topologyError))
        return 1;
    auto* samplerLevel = topology.apvts.getParameter (oscillatorParamID (1, OP_LEVEL));
    samplerLevel->setValueNotifyingHost (samplerLevel->convertTo0to1 (0.23f));
    if (! expect (topology.duplicateOscillatorSlot (1), "duplicate a configured sampler module"))
        return 1;
    const auto duplicateLevel = topology.apvts.getRawParameterValue (oscillatorParamID (2, OP_LEVEL))->load();
    if (! expect (std::abs (duplicateLevel - 0.23f) < 0.001f
                  && topology.getOscillatorSample (2) != nullptr,
                  "duplicating copies the module controls and sample source"))
        return 1;
    if (! expect (topology.moveOscillatorSlot (2, 0), "reorder a configured oscillator module"))
        return 1;
    if (! expect (topology.getOscillatorSample (0) != nullptr
                  && topology.getOscillatorSample (2) != nullptr
                  && std::abs (topology.apvts.getRawParameterValue (
                      oscillatorParamID (0, OP_LEVEL))->load() - 0.23f) < 0.001f,
                  "reordering keeps settings and sample sources attached to modules"))
        return 1;

    GravProc source;
    juce::String sampleError;
    if (! expect (source.loadOscillatorSample (1, sampleFile, sampleError),
                  "sampler accepts and decodes a WAV file"))
        return 1;
    const auto* loadedSample = source.getOscillatorSample (1);
    if (! expect (loadedSample != nullptr && loadedSample->audio.getNumChannels() == 2
                  && loadedSample->audio.getNumSamples() > 0,
                  "loaded sample is published as immutable stereo audio"))
        return 1;

    source.setOscillatorSlotEnabled (0, false);
    source.setOscillatorSlotEnabled (2, false);
    source.setOscillatorSlotEnabled (3, false);
    source.setOscillatorSlotEnabled (4, false);
    source.prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> sampleBuffer (2, 512);
    juce::MidiBuffer sampleMidi;
    sampleMidi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
    source.processBlock (sampleBuffer, sampleMidi);
    float samplerPeak = 0.f;
    for (int channel = 0; channel < sampleBuffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < sampleBuffer.getNumSamples(); ++sample)
            samplerPeak = juce::jmax (samplerPeak, std::abs (sampleBuffer.getSample (channel, sample)));
    if (! expect (samplerPeak > 0.000001f, "loaded sampler produces audio from MIDI input"))
        return 1;
    source.setOscillatorSlotEnabled (0, true);
    source.setOscillatorSlotEnabled (2, true);
    source.setOscillatorSlotEnabled (3, true);
    source.setOscillatorSlotEnabled (4, true);
    sampleMidi.clear();
    source.processBlock (sampleBuffer, sampleMidi);
    source.releaseResources();

    if (! source.setOscillatorSlotEnabled (1, false))
        return 1;
    while (source.getDesiredOscillatorRackState().count < OscillatorRackState::maxSlots)
        if (! source.addOscillatorSlot())
            return 1;

    juce::MemoryBlock savedState;
    source.getStateInformation (savedState);
    if (! expect (savedState.getSize() > 0, "host state contains serialized rack topology"))
        return 1;

    GravProc restored;
    restored.setStateInformation (savedState.getData(), (int) savedState.getSize());
    if (! expect (restored.getOscillatorSample (1) != nullptr,
                  "host state restores the sample source path and decoded sample"))
        return 1;
    restored.prepareToPlay (48000.0, 64);
    juce::AudioBuffer<float> buffer (2, 64);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
    restored.processBlock (buffer, midi);

    const auto applied = restored.getOscillatorRackState();
    float peak = 0.f;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            peak = juce::jmax (peak, std::abs (buffer.getSample (channel, sample)));
    restored.releaseResources();
    if (! expect (applied.count == OscillatorRackState::maxSlots,
                  "host state restores all 32 rack slots through the audio handoff"))
        return 1;
    if (! expect (peak > 0.000001f, "a MIDI note produces audible oscillator output"))
        return 1;

    GravProc legacySource;
    legacySource.removeOscillatorSlot (4);
    legacySource.removeOscillatorSlot (3);
    legacySource.removeOscillatorSlot (2);
    juce::MemoryBlock legacyState;
    legacySource.getStateInformation (legacyState);
    auto legacyXml = juce::AudioProcessor::getXmlFromBinary (
        legacyState.getData(), (int) legacyState.getSize());
    if (legacyXml == nullptr)
        return 1;
    auto legacyTree = juce::ValueTree::fromXml (*legacyXml);
    legacyTree.setProperty ("rackVersion", 1, nullptr);
    legacyTree.setProperty ("rackSlot1Kind", 1, nullptr);
    legacyXml = legacyTree.createXml();
    juce::MemoryBlock migratedState;
    juce::AudioProcessor::copyXmlToBinary (*legacyXml, migratedState);
    GravProc migrated;
    migrated.setStateInformation (migratedState.getData(), (int) migratedState.getSize());
    migrated.prepareToPlay (48000.0, 64);
    juce::AudioBuffer<float> migrationBuffer (2, 64);
    juce::MidiBuffer migrationMidi;
    migrated.processBlock (migrationBuffer, migrationMidi);
    const auto migratedRack = migrated.getOscillatorRackState();
    migrated.releaseResources();
    if (! expect (migratedRack.count == 2, "short legacy rack state restores its actual slot count")
        || ! expect (migrated.getDesiredOscillatorRackState().slots[1].kind == OscillatorKind::gravity,
                     "legacy oscillator type value 1 still restores as Gravity"))
        return 1;

    return expect (applied.mix.wavetableSlots == 28 && applied.mix.samplerSlots == 0
                       && applied.mix.granularSlots == 1 && applied.mix.gravitySlots == 1
                       && applied.mix.bassSlots == 1,
                   "host state preserves the disabled sampler and all other source types")
         ? (sampleFile.deleteFile() ? 0 : 1) : 1;
}
