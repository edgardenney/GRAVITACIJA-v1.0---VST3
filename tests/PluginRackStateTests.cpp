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
}

int main()
{
    GravProc source;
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
    restored.prepareToPlay (48000.0, 64);
    juce::AudioBuffer<float> buffer (2, 64);
    juce::MidiBuffer midi;
    restored.processBlock (buffer, midi);

    const auto applied = restored.getOscillatorRackState();
    restored.releaseResources();
    if (! expect (applied.count == OscillatorRackState::maxSlots,
                  "host state restores all 32 rack slots through the audio handoff"))
        return 1;
    return expect (applied.mix.wavetableSlots == 31 && applied.mix.gravitySlots == 0,
                   "host state preserves the disabled gravity slot and 31 enabled wavetable slots")
         ? 0 : 1;
}
