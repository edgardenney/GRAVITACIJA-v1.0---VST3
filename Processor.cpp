#include "Processor.h"
#include "Editor.h"

GravProc::GravProc()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", makeLayout())
{
    wavetable();   // build tables up-front, not on the audio thread
    formats.registerBasicFormats();
    for (auto& sample : samplePointers)
        sample.store (nullptr, std::memory_order_relaxed);
    synth.addSound (new GravSound());
    for (size_t i = 0; i < OscillatorRackState::maxPolyphony; ++i)
        synth.addVoice (new GravVoice (apvts, viz, wheel, bend, rack, samplePointers));
    for (int i = 0; i < P_COUNT; ++i)
        raw[i] = apvts.getRawParameterValue (kSpecs[i].id);
    setPreset (1);
}

bool GravProc::addOscillatorSlot()
{
    const auto before = rack.getDesiredState();
    if (! rack.addSlot())
        return false;
    synchronizeOscillatorSlotSettings (before, rack.getDesiredState());
    return true;
}

bool GravProc::removeOscillatorSlot (int index)
{
    const auto before = rack.getDesiredState();
    if (index < 0 || index >= before.count || ! rack.removeSlot (index))
        return false;
    synchronizeOscillatorSlotSettings (before, rack.getDesiredState());
    return true;
}

bool GravProc::duplicateOscillatorSlot (int index)
{
    const auto before = rack.getDesiredState();
    if (index < 0 || index >= before.count || ! rack.duplicateSlot (index))
        return false;
    const auto after = rack.getDesiredState();
    synchronizeOscillatorSlotSettings (before, after, after.slots[(size_t) index + 1].id,
                                       before.slots[(size_t) index].id);
    return true;
}

bool GravProc::moveOscillatorSlot (int from, int to)
{
    const auto before = rack.getDesiredState();
    if (! rack.moveSlot (from, to))
        return false;
    synchronizeOscillatorSlotSettings (before, rack.getDesiredState());
    return true;
}

GravProc::OscillatorSlotSettings GravProc::getOscillatorSlotSettings (int slot) const
{
    OscillatorSlotSettings settings;
    for (int param = 0; param < OSC_PARAM_COUNT; ++param)
        if (const auto* value = apvts.getRawParameterValue (oscillatorParamID (slot, param)))
            settings.parameters[(size_t) param] = value->load (std::memory_order_relaxed);
    settings.sample = samplePointers[(size_t) slot].load (std::memory_order_acquire);
    {
        const std::lock_guard<std::mutex> lock (sampleMutex);
        settings.samplePath = samplePaths[(size_t) slot];
    }
    return settings;
}

void GravProc::setOscillatorSlotSettings (int slot, const OscillatorSlotSettings& settings)
{
    for (int param = 0; param < OSC_PARAM_COUNT; ++param)
        if (auto* parameter = apvts.getParameter (oscillatorParamID (slot, param)))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (settings.parameters[(size_t) param]));
    samplePointers[(size_t) slot].store (settings.sample, std::memory_order_release);
    const std::lock_guard<std::mutex> lock (sampleMutex);
    samplePaths[(size_t) slot] = settings.samplePath;
}

void GravProc::resetOscillatorSlotSettings (int slot)
{
    OscillatorSlotSettings settings;
    for (int param = 0; param < OSC_PARAM_COUNT; ++param)
        settings.parameters[(size_t) param] = kOscillatorParamSpecs[param].df;
    setOscillatorSlotSettings (slot, settings);
}

void GravProc::synchronizeOscillatorSlotSettings (const OscillatorRackState& before,
                                                   const OscillatorRackState& after,
                                                   int duplicateTargetId,
                                                   int duplicateSourceId)
{
    std::array<OscillatorSlotSettings, OscillatorRackState::maxSlots> oldSettings {};
    for (size_t i = 0; i < before.count; ++i)
        oldSettings[i] = getOscillatorSlotSettings ((int) i);

    for (size_t newIndex = 0; newIndex < after.count; ++newIndex)
    {
        int oldIndex = -1;
        for (size_t i = 0; i < before.count; ++i)
            if (before.slots[i].id == after.slots[newIndex].id)
            {
                oldIndex = (int) i;
                break;
            }
        if (oldIndex < 0 && after.slots[newIndex].id == duplicateTargetId)
            for (size_t i = 0; i < before.count; ++i)
                if (before.slots[i].id == duplicateSourceId)
                {
                    oldIndex = (int) i;
                    break;
                }
        if (oldIndex >= 0)
            setOscillatorSlotSettings ((int) newIndex, oldSettings[(size_t) oldIndex]);
        else
            resetOscillatorSlotSettings ((int) newIndex);
    }
    for (size_t i = after.count; i < OscillatorRackState::maxSlots; ++i)
        resetOscillatorSlotSettings ((int) i);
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

    rack.applyPending();
    synth.renderNextBlock (buffer, midi, 0, n);

    int active = 0;
    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (synth.getVoice (i)->isVoiceActive()) ++active;
    const auto& rackState = rack.getAudioState();
    const bool gravityEnabled = [&]
    {
        for (int i = 0; i < rackState.count; ++i)
            if (rackState.slots[(size_t) i].enabled
                && rackState.slots[(size_t) i].kind == OscillatorKind::gravity)
                return true;
        return false;
    }();
    viz.active = gravityEnabled ? active : 0;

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

    syncLegacyOscillatorParameters();
}

void GravProc::syncLegacyOscillatorParameters()
{
    const auto set = [this] (int slot, int param, int legacyParam, float scale = 1.f, float offset = 0.f)
    {
        const float value = raw[legacyParam]->load (std::memory_order_relaxed) * scale + offset;
        if (auto* parameter = apvts.getParameter (oscillatorParamID (slot, param)))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    };
    set (0, OP_LEVEL, A_LEVEL);
    set (0, OP_OCT, A_OCT);
    set (0, OP_SEMI, A_SEMI);
    set (0, OP_FINE, A_FINE);
    set (0, OP_WAVE, A_WAVE);
    set (0, OP_WARP, A_WARP);
    set (0, OP_UNISON, A_UNI);
    set (0, OP_DETUNE, A_DETUNE);
    set (0, OP_SPREAD, A_SPREAD);
    set (3, OP_LEVEL, B_LEVEL);
    set (3, OP_OCT, B_OCT);
    set (3, OP_WAVE, B_PULL, 1.f / 19.7f, -0.3f / 19.7f);
    set (3, OP_WARP, B_CHAOS);
    set (3, OP_DETUNE, B_BRIGHT);
    set (3, OP_SPREAD, B_SWIRL);
    set (4, OP_LEVEL, SUB_LEVEL);
}

void GravProc::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset.load(), nullptr);
    state.setProperty ("rackVersion", 2, nullptr);
    const auto rackState = rack.getDesiredState();
    state.setProperty ("rackCount", (int) rackState.count, nullptr);
    state.setProperty ("rackNextId", (int) rackState.nextId, nullptr);
    for (size_t i = 0; i < rackState.count; ++i)
    {
        const auto prefix = "rackSlot" + juce::String ((int) i);
        state.setProperty (prefix + "Id", (int) rackState.slots[i].id, nullptr);
        state.setProperty (prefix + "Kind", (int) rackState.slots[i].kind, nullptr);
        state.setProperty (prefix + "Enabled", rackState.slots[i].enabled, nullptr);
    }
    {
        const std::lock_guard<std::mutex> lock (sampleMutex);
        for (size_t i = 0; i < samplePaths.size(); ++i)
            if (samplePaths[i].isNotEmpty())
                state.setProperty ("oscSample" + juce::String ((int) i), samplePaths[i], nullptr);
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
            const int rackVersion = (int) vt.getProperty ("rackVersion", 1);
            if (vt.hasProperty ("rackCount"))
            {
                OscillatorRackState rackState;
                const int count = (int) vt.getProperty ("rackCount", -1);
                const int nextId = (int) vt.getProperty ("rackNextId", -1);
                bool valid = count >= 0 && count <= (int) OscillatorRackState::maxSlots
                          && nextId >= 0 && nextId <= 255;
                if (valid)
                {
                    rackState.count = (uint8_t) count;
                    rackState.nextId = (uint8_t) nextId;
                    for (size_t i = 0; i < (size_t) count; ++i)
                    {
                        const auto prefix = "rackSlot" + juce::String ((int) i);
                        const int id = (int) vt.getProperty (prefix + "Id", -1);
                        int kind = (int) vt.getProperty (prefix + "Kind", -1);
                        if (rackVersion < 2 && kind == 1)
                            kind = (int) OscillatorKind::gravity;
                        valid = valid && id >= 0 && id <= 255 && kind >= 0 && kind <= 4
                             && vt.hasProperty (prefix + "Enabled");
                        if (! valid)
                            break;
                        rackState.slots[i].id = (uint8_t) id;
                        rackState.slots[i].kind = (OscillatorKind) kind;
                        rackState.slots[i].enabled = (bool) vt.getProperty (prefix + "Enabled", false);
                    }
                }
                if (! valid || ! rack.restore (rackState))
                    juce::Logger::writeToLog ("CORE//SYNTH: ignored invalid or unavailable oscillator rack state");
            }
            else if (! rack.restore (OscillatorRackState()))
                juce::Logger::writeToLog ("CORE//SYNTH: could not queue the default oscillator rack state");
            apvts.replaceState (vt);
            if (rackVersion < 2)
                syncLegacyOscillatorParameters();
            {
                const std::lock_guard<std::mutex> lock (sampleMutex);
                for (auto& samplePath : samplePaths)
                    samplePath.clear();
                for (auto& sample : samplePointers)
                    sample.store (nullptr, std::memory_order_release);
            }
            for (int i = 0; i < (int) OscillatorRackState::maxSlots; ++i)
            {
                const auto path = vt.getProperty ("oscSample" + juce::String (i)).toString();
                if (path.isNotEmpty())
                {
                    juce::String error;
                    if (! loadOscillatorSample (i, juce::File (path), error))
                        juce::Logger::writeToLog ("CORE//SYNTH: could not restore sample for OSC "
                                                  + juce::String (i + 1) + ": " + error);
                }
            }
        }
}

bool GravProc::loadOscillatorSample (int slot, const juce::File& file, juce::String& error)
{
    constexpr int64_t maxRetainedBytes = 128LL * 1024LL * 1024LL;
    constexpr double maxDurationSeconds = 120.0;
    const std::lock_guard<std::mutex> loadLock (sampleLoadMutex);
    if (slot < 0 || slot >= (int) OscillatorRackState::maxSlots)
    {
        error = "Invalid oscillator slot.";
        return false;
    }
    if (! file.existsAsFile())
    {
        error = "The selected file does not exist.";
        return false;
    }

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
    {
        error = "Unsupported or unreadable audio file.";
        return false;
    }
    if (reader->sampleRate <= 0.0 || reader->numChannels == 0 || reader->lengthInSamples <= 0)
    {
        error = "The audio file has no readable samples.";
        return false;
    }

    const auto frameLimit = (int64_t) (reader->sampleRate * maxDurationSeconds);
    const int frames = (int) juce::jmin (reader->lengthInSamples, frameLimit);
    const int64_t allocationBytes = (int64_t) frames * 2 * (int64_t) sizeof (float);
    {
        const std::lock_guard<std::mutex> lock (sampleMutex);
        if (allocationBytes > maxRetainedBytes - retainedSampleBytes)
        {
            error = "Loaded sample memory is limited to 128 MiB per plugin instance.";
            return false;
        }
    }

    auto sample = std::make_unique<SampleData>();
    sample->sampleRate = reader->sampleRate;
    sample->audio.setSize (2, frames);
    sample->audio.clear();
    if (! reader->read (&sample->audio, 0, frames, 0, true, reader->numChannels > 1))
    {
        error = "The audio file could not be decoded.";
        return false;
    }
    if (reader->numChannels == 1)
        sample->audio.copyFrom (1, 0, sample->audio, 0, 0, frames);

    const auto* sampleAddress = sample.get();
    {
        const std::lock_guard<std::mutex> lock (sampleMutex);
        if (allocationBytes > maxRetainedBytes - retainedSampleBytes)
        {
            error = "Loaded sample memory is limited to 128 MiB per plugin instance.";
            return false;
        }
        retainedSamples.push_back (std::move (sample));
        retainedSampleBytes += allocationBytes;
        samplePaths[(size_t) slot] = file.getFullPathName();
        samplePointers[(size_t) slot].store (sampleAddress, std::memory_order_release);
    }
    return true;
}

juce::String GravProc::getOscillatorSampleName (int slot) const
{
    if (slot < 0 || slot >= (int) samplePaths.size())
        return {};
    const std::lock_guard<std::mutex> lock (sampleMutex);
    return samplePaths[(size_t) slot].isNotEmpty()
         ? juce::File (samplePaths[(size_t) slot]).getFileName()
         : juce::String ("LOAD SAMPLE");
}

const SampleData* GravProc::getOscillatorSample (int slot) const noexcept
{
    if (slot < 0 || slot >= (int) samplePointers.size())
        return nullptr;
    return samplePointers[(size_t) slot].load (std::memory_order_acquire);
}

juce::AudioProcessorEditor* GravProc::createEditor() { return new GravEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GravProc(); }
