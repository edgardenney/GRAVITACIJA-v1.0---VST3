#include "OscillatorRack.h"

#include <atomic>
#include <iostream>
#include <thread>

namespace
{
    bool expect (bool condition, const char* message)
    {
        if (! condition)
            std::cerr << "FAIL: " << message << '\n';
        return condition;
    }

    bool rackOperations()
    {
        OscillatorRack rack;
        auto state = rack.getDesiredState();
        if (! expect (state.count == 5, "rack starts with five oscillator modules")
            || ! expect (state.slots[0].kind == OscillatorKind::wavetable, "first slot is wavetable")
            || ! expect (state.slots[1].kind == OscillatorKind::sampler, "second slot is sampler")
            || ! expect (state.slots[2].kind == OscillatorKind::granular, "third slot is granular")
            || ! expect (state.slots[3].kind == OscillatorKind::gravity, "fourth slot is gravity")
            || ! expect (state.slots[4].kind == OscillatorKind::bass, "fifth slot is bass")
            || ! expect (! rack.hasPendingChanges(), "initial rack state is applied"))
            return false;

        if (! expect (rack.duplicateSlot (0), "duplicate existing slot"))
            return false;
        if (! expect (rack.hasPendingChanges(), "queued edits are distinguished from applied audio state"))
            return false;
        state = rack.getDesiredState();
        if (! expect (state.count == 6, "duplicate increases slot count")
            || ! expect (state.slots[1].kind == state.slots[0].kind, "duplicate copies oscillator kind")
            || ! expect (state.slots[1].id != state.slots[0].id, "duplicate receives a unique id"))
            return false;

        if (! expect (rack.moveSlot (3, 0), "move slot to the top"))
            return false;
        state = rack.getDesiredState();
        if (! expect (state.slots[0].kind == OscillatorKind::granular, "move preserves slot identity and kind")
            || ! expect (rack.setEnabled (0, false), "disable slot")
            || ! expect (rack.setKind (1, OscillatorKind::gravity), "change slot type"))
            return false;

        rack.applyPending();
        const auto applied = rack.getAppliedState();
        const auto& appliedTopology = rack.getAudioState();
        const auto mix = applied.mix;
        if (! expect (applied.count == 6, "audio thread applies the latest queued topology")
            || ! expect (! rack.hasPendingChanges(), "pending state clears after audio applies the topology")
            || ! expect (! appliedTopology.slots[0].enabled, "applied enabled state matches the queued state")
            || ! expect (appliedTopology.slots[1].kind == OscillatorKind::gravity,
                         "applied type matches the queued state")
            || ! expect (mix.wavetableSlots == 1 && mix.samplerSlots == 1
                         && mix.granularSlots == 0 && mix.gravitySlots == 2 && mix.bassSlots == 1,
                         "the audio mix counts only enabled slots of each source type"))
            return false;

        if (! expect (rack.removeSlot (1), "remove slot"))
            return false;
        while (rack.getDesiredState().count > 0)
            if (! rack.removeSlot (0))
                return false;
        if (! expect (! rack.removeSlot (0), "cannot remove a nonexistent slot")
            || ! expect (rack.addSlot(), "add slot to an empty rack"))
            return false;

        rack.applyPending();
        while (rack.getDesiredState().count < OscillatorRackState::maxSlots)
            if (! rack.addSlot())
                return false;
        if (! expect (! rack.addSlot(), "rack rejects additions beyond its resource ceiling")
            || ! expect (rack.getDesiredState().count == OscillatorRackState::maxSlots,
                         "rack never exceeds its resource ceiling"))
            return false;

        auto invalid = rack.getDesiredState();
        invalid.count = static_cast<std::uint8_t> (OscillatorRackState::maxSlots + 1);
        if (! expect (! rack.restore (invalid), "reject invalid restored topology"))
            return false;
        invalid = rack.getDesiredState();
        invalid.slots[1].id = invalid.slots[0].id;
        if (! expect (! rack.restore (invalid), "reject duplicate slot identities"))
            return false;

        OscillatorRack restoredRack;
        const auto saved = rack.getDesiredState();
        if (! expect (restoredRack.restore (saved), "accept a valid restored topology"))
            return false;
        restoredRack.applyPending();
        const auto restored = restoredRack.getAppliedState();
        const auto& restoredTopology = restoredRack.getAudioState();
        return expect (restored.count == saved.count, "restored topology reaches the audio thread")
            && expect (restoredTopology.slots[OscillatorRackState::maxSlots - 1].kind
                           == saved.slots[OscillatorRackState::maxSlots - 1].kind
                       && restoredTopology.slots[OscillatorRackState::maxSlots - 1].enabled
                           == saved.slots[OscillatorRackState::maxSlots - 1].enabled,
                       "restored slot settings are preserved");
    }

    bool rackExpandsToResourceLimit()
    {
        OscillatorRack rack;
        while (rack.getDesiredState().count < 5)
            if (! rack.addSlot())
                return false;
        if (! expect (rack.getDesiredState().count == 5, "rack expands beyond the former four-slot limit"))
            return false;

        while (rack.getDesiredState().count < OscillatorRackState::maxSlots)
            if (! rack.addSlot())
                return false;
        if (! expect (rack.getDesiredState().count == OscillatorRackState::maxSlots,
                     "rack expands to its documented resource ceiling")
            || ! expect (! rack.addSlot(), "rack rejects additions beyond its resource ceiling"))
            return false;

        const auto beforeOverflow = rack.getDesiredState();
        rack.applyPending();
        auto overflowCommandRejected = false;
        for (int i = 0; i < 32; ++i)
            overflowCommandRejected = ! rack.setEnabled (0, (i & 1) == 0);
        const auto afterOverflow = rack.getDesiredState();
        return expect (overflowCommandRejected, "full command queue rejects updates without blocking")
            && expect (afterOverflow.revision == beforeOverflow.revision + 31,
                       "rejected command does not change the desired rack state");
    }

    bool queueIsBoundedAndFifo()
    {
        BoundedSpscQueue<int, 4> queue;
        if (! expect (queue.push (1) && queue.push (2) && queue.push (3), "queue accepts capacity minus one values")
            || ! expect (! queue.push (4), "queue rejects overflow without blocking"))
            return false;

        int value = 0;
        return expect (queue.pop (value) && value == 1, "queue preserves FIFO order")
            && expect (queue.pop (value) && value == 2, "queue preserves the second FIFO value")
            && expect (queue.pop (value) && value == 3, "queue preserves the final FIFO value")
            && expect (! queue.pop (value), "empty queue returns immediately");
    }

    bool queueTransfersBetweenThreads()
    {
        constexpr int itemCount = 50000;
        BoundedSpscQueue<int, 64> queue;
        std::atomic<bool> failed { false };

        std::thread producer ([&]
        {
            for (int i = 0; i < itemCount; ++i)
                while (! queue.push (i))
                    std::this_thread::yield();
        });

        for (int expected = 0; expected < itemCount; ++expected)
        {
            int value = -1;
            while (! queue.pop (value))
                std::this_thread::yield();
            if (value != expected)
                failed.store (true, std::memory_order_relaxed);
        }

        producer.join();
        return expect (! failed.load(), "SPSC queue transfers ordered commands across threads");
    }
}

int main()
{
    const bool passed = rackOperations() && rackExpandsToResourceLimit()
                     && queueIsBoundedAndFifo() && queueTransfersBetweenThreads();
    return passed ? 0 : 1;
}
