#include "Processor.h"
#include "Editor.h"
#include <cmath>
#include <limits>

GravProc::GravProc()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", makeLayout())
{
    wavetable();   // build tables up-front, not on the audio thread
    audioFormats.registerBasicFormats();
    synth.addSound (new GravSound());
    for (int i = 0; i < 10; ++i)
        synth.addVoice (new GravVoice (apvts, viz, wheel, bend, sampleData));
    for (int i = 0; i < P_COUNT; ++i)
        raw[i] = apvts.getRawParameterValue (kSpecs[i].id);
    setPreset (1);
}

bool GravProc::loadSampleFile (const juce::File& file, juce::String& error)
{
    const juce::ScopedLock lock (sampleStateLock);
    if (! file.existsAsFile())
    {
        error = "The selected file does not exist.";
        return false;
    }

    std::unique_ptr<juce::AudioFormatReader> reader (audioFormats.createReaderFor (file));
    if (reader == nullptr)
    {
        error = "Unsupported or unreadable audio file. Use WAV, AIFF, FLAC, or Ogg.";
        return false;
    }
    if (! std::isfinite (reader->sampleRate) || reader->sampleRate <= 0.0
        || reader->numChannels <= 0 || reader->lengthInSamples <= 0
        || reader->lengthInSamples > std::numeric_limits<int>::max()
        || (double) reader->lengthInSamples > reader->sampleRate * 300.0)
    {
        error = "Audio file must be valid and no longer than five minutes.";
        return false;
    }

    constexpr size_t maxRetainedSampleBytes = 128u * 1024u * 1024u;
    const auto sampleBytes = (size_t) reader->lengthInSamples * 2u * sizeof (float);
    if (sampleBytes > maxRetainedSampleBytes - retainedSampleBytes)
    {
        error = "Sample cache is full. Restart the plugin before loading more audio.";
        return false;
    }

    auto sample = std::make_unique<SampleData>();
    const int numSamples = (int) reader->lengthInSamples;
    sample->audio.setSize (2, numSamples);
    if (! reader->read (&sample->audio, 0, numSamples, 0, true, reader->numChannels > 1))
    {
        error = "Could not decode the selected audio file.";
        return false;
    }
    if (reader->numChannels == 1)
        sample->audio.copyFrom (1, 0, sample->audio, 0, 0, numSamples);

    sample->name = file.getFileName();
    sample->path = file.getFullPathName();
    sample->sampleRate = reader->sampleRate;

    loadedSamples.push_back (std::move (sample));
    retainedSampleBytes += sampleBytes;
    samplePath = file.getFullPathName();
    sampleData.store (loadedSamples.back().get(), std::memory_order_release);
    error.clear();
    return true;
}

void GravProc::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxBlock = juce::jmax (64, samplesPerBlock);
    synth.setCurrentPlaybackSampleRate (sampleRate);
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 2 };
    chorus.prepare (spec);
    chorus.reset();
    phaser.prepare (spec);
    phaser.reset();
    phaserActive = false;
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    for (auto& d : dly) d.assign ((size_t) (sampleRate * 2.5), 0.f);
    distToneState[0] = distToneState[1] = 0.f;
    wp = 0;
}

bool GravProc::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void GravProc::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) return;

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isController() && m.getControllerNumber() == 1) wheel = (float) m.getControllerValue() / 127.f;
        else if (m.isPitchWheel()) bend = (float) (m.getPitchWheelValue() - 8192) / 8192.f;
    }

    synth.renderNextBlock (buffer, midi, 0, n);

    int active = 0;
    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (synth.getVoice (i)->isVoiceActive()) ++active;
    viz.active = active;

    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);

    const auto processChorus = [&]
    {
        const float mix = raw[CH_MIX]->load();
        if (mix <= 0.001f) return;
        chorus.setMix (mix);
        chorus.setRate (raw[CH_RATE]->load());
        chorus.setDepth (raw[CH_DEPTH]->load());
        chorus.setCentreDelay (8.f);
        chorus.setFeedback (0.1f);
        for (int pos = 0; pos < n; pos += maxBlock)
        {
            const int len = juce::jmin (maxBlock, n - pos);
            juce::dsp::AudioBlock<float> blk (buffer);
            auto sub = blk.getSubBlock ((size_t) pos, (size_t) len);
            juce::dsp::ProcessContextReplacing<float> ctx (sub);
            chorus.process (ctx);
        }
    };

    const auto processSaturation = [&]
    {
        const float mix = raw[FX_DIST_MIX]->load();
        if (mix > 0.001f)
        {
            const float drive = juce::Decibels::decibelsToGain (raw[FX_DIST_DRIVE]->load());
            const float tone = juce::jlimit (20.f, (float) sr * 0.45f, raw[FX_DIST_TONE]->load());
            const float toneCoeff = 1.f - std::exp (-2.f * juce::MathConstants<float>::pi * tone / (float) sr);
            float* channels[] { l, r };
            for (int channel = 0; channel < 2; ++channel)
                for (int i = 0; i < n; ++i)
                {
                    const float dry = channels[channel][i];
                    const float saturated = std::tanh (dry * drive);
                    distToneState[channel] += toneCoeff * (saturated - distToneState[channel]);
                    channels[channel][i] = dry + (distToneState[channel] - dry) * mix;
                }
        }
        else if (n > 0)
        {
            distToneState[0] = l[n - 1];
            distToneState[1] = r[n - 1];
        }
    };

    const auto processPhaser = [&]
    {
        const float mix = raw[FX_PH_MIX]->load();
        if (mix > 0.001f)
        {
            if (! phaserActive) phaser.reset();
            phaserActive = true;
            phaser.setRate (raw[FX_PH_RATE]->load());
            phaser.setDepth (raw[FX_PH_DEPTH]->load());
            phaser.setCentreFrequency (900.f);
            phaser.setFeedback (0.25f);
            phaser.setMix (mix);
            for (int pos = 0; pos < n; pos += maxBlock)
            {
                const int len = juce::jmin (maxBlock, n - pos);
                juce::dsp::AudioBlock<float> blk (buffer);
                auto sub = blk.getSubBlock ((size_t) pos, (size_t) len);
                juce::dsp::ProcessContextReplacing<float> ctx (sub);
                phaser.process (ctx);
            }
        }
        else if (phaserActive)
        {
            phaser.reset();
            phaserActive = false;
        }
    };

    const auto processDelay = [&]
    {
        const float mix = raw[DL_MIX]->load();
        if (mix <= 0.001f || dly[0].empty()) return;
        const int size = (int) dly[0].size();
        const int delaySamples = juce::jlimit (1, size - 1,
                                               (int) (raw[DL_TIME]->load() * 0.001 * sr));
        const float feedback = raw[DL_FB]->load();
        for (int i = 0; i < n; ++i)
        {
            const int rp = (wp + size - delaySamples) % size;
            const float dl = dly[0][(size_t) rp], dr = dly[1][(size_t) rp];
            dly[0][(size_t) wp] = l[i] + dr * feedback;
            dly[1][(size_t) wp] = r[i] + dl * feedback;
            l[i] += dl * mix; r[i] += dr * mix;
            wp = (wp + 1) % size;
        }
    };

    const auto processReverb = [&]
    {
        const float mix = raw[RV_MIX]->load();
        if (mix <= 0.001f) return;
        juce::Reverb::Parameters rp;
        rp.roomSize = raw[RV_SIZE]->load();
        rp.damping = raw[RV_DAMP]->load();
        rp.wetLevel = mix * 0.6f;
        rp.dryLevel = 1.f - mix * 0.3f;
        rp.width = 1.f;
        rp.freezeMode = 0.f;
        reverb.setParameters (rp);
        reverb.processStereo (l, r, n);
    };

    switch ((int) raw[FX_CHAIN]->load())
    {
        case 1: // Space: put saturation after the time-based effects.
            processChorus(); processPhaser(); processDelay(); processReverb(); processSaturation();
            break;
        case 2: // Drive: saturate before modulation and ambience.
            processSaturation(); processPhaser(); processChorus(); processDelay(); processReverb();
            break;
        default: // Orbit: preserve the original effect order.
            processChorus(); processSaturation(); processPhaser(); processDelay(); processReverb();
            break;
    }

    // ---- stereo width
    const float width = raw[FX_WIDTH]->load();
    if (std::abs (width - 1.f) > 0.001f)
        for (int i = 0; i < n; ++i)
        {
            const float mid = (l[i] + r[i]) * 0.5f;
            const float side = (l[i] - r[i]) * (0.5f * width);
            l[i] = mid + side;
            r[i] = mid - side;
        }

    // ---- master + soft clip
    const float vol = raw[M_VOL]->load();
    for (int i = 0; i < n; ++i)
    {
        l[i] = std::tanh (l[i] * vol * 1.6f);
        r[i] = std::tanh (r[i] * vol * 1.6f);
    }
}

void GravProc::setPreset (int index)
{
    const auto& ps = factoryPresets();
    if (index < 0 || index >= (int) ps.size()) return;
    currentPreset = index;

    std::vector<float> vals (P_COUNT);
    for (int i = 0; i < P_COUNT; ++i) vals[(size_t) i] = kSpecs[i].df;
    for (const auto& kv : ps[(size_t) index].v) vals[(size_t) kv.first] = kv.second;

    for (int i = 0; i < P_COUNT; ++i)
        if (auto* p = apvts.getParameter (kSpecs[i].id))
            p->setValueNotifyingHost (p->convertTo0to1 (vals[(size_t) i]));
}

void GravProc::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset.load(), nullptr);
    {
        const juce::ScopedLock lock (sampleStateLock);
        state.setProperty ("samplePath", samplePath, nullptr);
    }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void GravProc::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            currentPreset = (int) vt.getProperty ("preset", 0);
            apvts.replaceState (vt);
            const auto restoredSamplePath = vt.getProperty ("samplePath").toString();
            {
                const juce::ScopedLock lock (sampleStateLock);
                samplePath = restoredSamplePath;
                if (restoredSamplePath.isEmpty())
                    sampleData.store (nullptr, std::memory_order_release);
            }
            if (restoredSamplePath.isNotEmpty())
            {
                juce::String error;
                if (! loadSampleFile (juce::File (restoredSamplePath), error))
                    sampleData.store (nullptr, std::memory_order_release);
            }
        }
}

juce::AudioProcessorEditor* GravProc::createEditor() { return new GravEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GravProc(); }
