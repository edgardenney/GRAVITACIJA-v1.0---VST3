#include "Processor.h"
#include "Editor.h"

GravProc::GravProc()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", makeLayout())
{
    wavetable();   // build tables up-front, not on the audio thread
    synth.addSound (new GravSound());
    for (int i = 0; i < 10; ++i)
        synth.addVoice (new GravVoice (apvts, viz, wheel, bend));
    for (int i = 0; i < P_COUNT; ++i)
        raw[i] = apvts.getRawParameterValue (kSpecs[i].id);
    setPreset (1);
}

void GravProc::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxBlock = juce::jmax (64, samplesPerBlock);
    synth.setCurrentPlaybackSampleRate (sampleRate);
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 2 };
    chorus.prepare (spec);
    chorus.reset();
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    for (auto& d : dly) d.assign ((size_t) (sampleRate * 2.5), 0.f);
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

    // ---- chorus
    const float chMix = raw[CH_MIX]->load();
    if (chMix > 0.001f)
    {
        chorus.setMix (chMix);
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
    }

    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);

    // ---- ping-pong delay
    const float dMix = raw[DL_MIX]->load();
    if (dMix > 0.001f && ! dly[0].empty())
    {
        const int size = (int) dly[0].size();
        const int d = juce::jlimit (1, size - 1, (int) (raw[DL_TIME]->load() * 0.001 * sr));
        const float fb = raw[DL_FB]->load();
        for (int i = 0; i < n; ++i)
        {
            const int rp = (wp + size - d) % size;
            const float dl = dly[0][(size_t) rp], dr = dly[1][(size_t) rp];
            dly[0][(size_t) wp] = l[i] + dr * fb;
            dly[1][(size_t) wp] = r[i] + dl * fb;
            l[i] += dl * dMix; r[i] += dr * dMix;
            wp = (wp + 1) % size;
        }
    }

    // ---- reverb
    const float rMix = raw[RV_MIX]->load();
    if (rMix > 0.001f)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = raw[RV_SIZE]->load();
        rp.damping = raw[RV_DAMP]->load();
        rp.wetLevel = rMix * 0.6f;
        rp.dryLevel = 1.f - rMix * 0.3f;
        rp.width = 1.f;
        rp.freezeMode = 0.f;
        reverb.setParameters (rp);
        reverb.processStereo (l, r, n);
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
        }
}

juce::AudioProcessorEditor* GravProc::createEditor() { return new GravEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GravProc(); }
