#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <type_traits>

enum class OscillatorKind : std::uint8_t
{
    wavetable = 0,
    sampler = 1,
    granular = 2,
    gravity = 3,
    bass = 4
};

struct OscillatorSlot
{
    std::uint8_t id = 0;
    OscillatorKind kind = OscillatorKind::wavetable;
    bool enabled = false;
};

struct OscillatorRackState
{
    static constexpr std::size_t maxSlots = 32;
    static constexpr std::size_t maxPolyphony = 10;
    static constexpr std::size_t maxSlotChecksPerAudioBlock = maxSlots * maxPolyphony;

    std::array<OscillatorSlot, maxSlots> slots {};
    std::uint8_t count = 5;
    std::uint8_t nextId = 6;
    std::uint16_t revision = 0;

    OscillatorRackState()
    {
        slots[0] = { 1, OscillatorKind::wavetable, true };
        slots[1] = { 2, OscillatorKind::sampler, true };
        slots[2] = { 3, OscillatorKind::granular, true };
        slots[3] = { 4, OscillatorKind::gravity, true };
        slots[4] = { 5, OscillatorKind::bass, true };
    }
};

struct OscillatorRackMix
{
    int wavetableSlots = 0;
    int samplerSlots = 0;
    int granularSlots = 0;
    int gravitySlots = 0;
    int bassSlots = 0;
};

inline OscillatorRackMix countEnabledOscillators (const OscillatorRackState& state) noexcept
{
    OscillatorRackMix mix;
    const auto count = state.count < OscillatorRackState::maxSlots
                     ? state.count : OscillatorRackState::maxSlots;
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto& slot = state.slots[i];
        if (! slot.enabled)
            continue;
        switch (slot.kind)
        {
            case OscillatorKind::wavetable: ++mix.wavetableSlots; break;
            case OscillatorKind::sampler: ++mix.samplerSlots; break;
            case OscillatorKind::granular: ++mix.granularSlots; break;
            case OscillatorKind::gravity: ++mix.gravitySlots; break;
            case OscillatorKind::bass: ++mix.bassSlots; break;
        }
    }
    return mix;
}

struct OscillatorRackAppliedState
{
    std::uint8_t count = 0;
    std::uint16_t revision = 0;
    OscillatorRackMix mix;
};

template <typename Value, std::size_t Capacity>
class BoundedSpscQueue
{
    static_assert (Capacity > 1, "The queue needs at least two entries");
    static_assert (std::is_trivially_copyable<Value>::value, "Queue values must be trivially copyable");
    static_assert (std::atomic<std::size_t>::is_always_lock_free, "Queue indices must be lock-free");

public:
    bool push (const Value& value) noexcept
    {
        const auto write = writeIndex.load (std::memory_order_relaxed);
        const auto next = (write + 1) % Capacity;
        if (next == readIndex.load (std::memory_order_acquire))
            return false;

        values[write] = value;
        writeIndex.store (next, std::memory_order_release);
        return true;
    }

    bool pop (Value& value) noexcept
    {
        const auto read = readIndex.load (std::memory_order_relaxed);
        if (read == writeIndex.load (std::memory_order_acquire))
            return false;

        value = values[read];
        readIndex.store ((read + 1) % Capacity, std::memory_order_release);
        return true;
    }

private:
    std::array<Value, Capacity> values {};
    std::atomic<std::size_t> writeIndex { 0 };
    std::atomic<std::size_t> readIndex { 0 };
};

class OscillatorRack
{
    static_assert (std::atomic<std::uint64_t>::is_always_lock_free, "Rack state publication must be lock-free");

public:
    OscillatorRack() : appliedState (packApplied (audioState)) {}

    bool addSlot()
    {
        std::lock_guard<std::mutex> lock (producerMutex);
        if (desiredState.count >= OscillatorRackState::maxSlots)
            return false;

        auto next = desiredState;
        const auto index = next.count;
        const auto id = allocateId (next);
        next.slots[index] = { id, OscillatorKind::wavetable, true };
        ++next.count;
        return publish (next);
    }

    bool removeSlot (int index)
    {
        std::lock_guard<std::mutex> lock (producerMutex);
        if (! isValidIndex (desiredState, index))
            return false;

        auto next = desiredState;
        for (auto i = static_cast<std::size_t> (index); i + 1 < next.count; ++i)
            next.slots[i] = next.slots[i + 1];
        next.slots[--next.count] = {};
        return publish (next);
    }

    bool duplicateSlot (int index)
    {
        std::lock_guard<std::mutex> lock (producerMutex);
        if (! isValidIndex (desiredState, index) || desiredState.count >= OscillatorRackState::maxSlots)
            return false;

        auto next = desiredState;
        const auto insertAt = static_cast<std::size_t> (index + 1);
        auto duplicate = next.slots[static_cast<std::size_t> (index)];
        duplicate.id = allocateId (next);
        for (auto i = static_cast<std::size_t> (next.count); i > insertAt; --i)
            next.slots[i] = next.slots[i - 1];
        next.slots[insertAt] = duplicate;
        ++next.count;
        return publish (next);
    }

    bool moveSlot (int from, int to)
    {
        std::lock_guard<std::mutex> lock (producerMutex);
        if (! isValidIndex (desiredState, from) || ! isValidIndex (desiredState, to))
            return false;
        if (from == to)
            return true;

        auto next = desiredState;
        const auto slot = next.slots[static_cast<std::size_t> (from)];
        if (from < to)
            for (auto i = from; i < to; ++i)
                next.slots[static_cast<std::size_t> (i)] = next.slots[static_cast<std::size_t> (i + 1)];
        else
            for (auto i = from; i > to; --i)
                next.slots[static_cast<std::size_t> (i)] = next.slots[static_cast<std::size_t> (i - 1)];
        next.slots[static_cast<std::size_t> (to)] = slot;
        return publish (next);
    }

    bool setEnabled (int index, bool enabled)
    {
        std::lock_guard<std::mutex> lock (producerMutex);
        if (! isValidIndex (desiredState, index))
            return false;

        auto next = desiredState;
        next.slots[static_cast<std::size_t> (index)].enabled = enabled;
        return publish (next);
    }

    bool setKind (int index, OscillatorKind kind)
    {
        std::lock_guard<std::mutex> lock (producerMutex);
        if (! isValidIndex (desiredState, index) || ! isValidKind (kind))
            return false;

        auto next = desiredState;
        next.slots[static_cast<std::size_t> (index)].kind = kind;
        return publish (next);
    }

    bool restore (const OscillatorRackState& state)
    {
        std::lock_guard<std::mutex> lock (producerMutex);
        if (! isValidState (state))
            return false;
        return publish (state);
    }

    OscillatorRackState getDesiredState() const
    {
        std::lock_guard<std::mutex> lock (producerMutex);
        return desiredState;
    }

    OscillatorRackAppliedState getAppliedState() const noexcept
    {
        return unpackApplied (appliedState.load (std::memory_order_acquire));
    }

    bool hasPendingChanges() const
    {
        std::lock_guard<std::mutex> lock (producerMutex);
        return desiredState.revision != getAppliedState().revision;
    }

    const OscillatorRackState& getAudioState() const noexcept { return audioState; }

    void applyPending() noexcept
    {
        OscillatorRackState next;
        while (commands.pop (next))
        {
            audioState = next;
            appliedState.store (packApplied (audioState), std::memory_order_release);
        }
    }

    static bool isValidState (const OscillatorRackState& state) noexcept
    {
        if (state.count > OscillatorRackState::maxSlots)
            return false;

        for (std::size_t i = 0; i < state.count; ++i)
        {
            if (! isValidKind (state.slots[i].kind))
                return false;
            for (std::size_t j = 0; j < i; ++j)
                if (state.slots[i].id == state.slots[j].id)
                    return false;
        }
        return true;
    }

private:
    static constexpr std::size_t queueCapacity = 32;
    static constexpr std::size_t maxCommandQueueBytes = 4096;
    using CommandQueue = BoundedSpscQueue<OscillatorRackState, queueCapacity>;
    static_assert (sizeof (CommandQueue) <= maxCommandQueueBytes,
                   "The fixed rack command queue must stay within its memory budget");

    // Producer calls may come from both the UI and host state restore; audio only consumes the lock-free queue.
    mutable std::mutex producerMutex;
    CommandQueue commands;
    OscillatorRackState desiredState;
    OscillatorRackState audioState;
    std::atomic<std::uint64_t> appliedState;

    bool publish (const OscillatorRackState& next)
    {
        auto revised = next;
        revised.revision = (std::uint16_t) ((desiredState.revision + 1) & 0x1fff);
        if (! commands.push (revised))
            return false;
        desiredState = revised;
        return true;
    }

    static bool isValidKind (OscillatorKind kind) noexcept
    {
        return static_cast<unsigned int> (kind) <= static_cast<unsigned int> (OscillatorKind::bass);
    }

    static bool isValidIndex (const OscillatorRackState& state, int index) noexcept
    {
        return index >= 0 && static_cast<std::size_t> (index) < state.count;
    }

    static std::uint8_t allocateId (OscillatorRackState& state) noexcept
    {
        for (int attempt = 0; attempt < 256; ++attempt)
        {
            const auto candidate = state.nextId++;
            bool inUse = false;
            for (std::size_t i = 0; i < state.count; ++i)
                inUse = inUse || state.slots[i].id == candidate;
            if (! inUse)
                return candidate;
        }
        return 0;
    }

    static std::uint64_t packApplied (const OscillatorRackState& state) noexcept
    {
        const auto mix = countEnabledOscillators (state);
        std::uint64_t packed = static_cast<std::uint64_t> (state.count & 0x3f)
                             | (static_cast<std::uint64_t> (state.revision & 0x1fff) << 6)
                             | (static_cast<std::uint64_t> (mix.wavetableSlots & 0x3f) << 19)
                             | (static_cast<std::uint64_t> (mix.samplerSlots & 0x3f) << 25)
                             | (static_cast<std::uint64_t> (mix.granularSlots & 0x3f) << 31)
                             | (static_cast<std::uint64_t> (mix.gravitySlots & 0x3f) << 37)
                             | (static_cast<std::uint64_t> (mix.bassSlots & 0x3f) << 43);
        return packed;
    }

    static OscillatorRackAppliedState unpackApplied (std::uint64_t packed) noexcept
    {
        OscillatorRackAppliedState state;
        state.count = static_cast<std::uint8_t> (packed & 0x3f);
        state.revision = static_cast<std::uint16_t> ((packed >> 6) & 0x1fff);
        state.mix.wavetableSlots = static_cast<int> ((packed >> 19) & 0x3f);
        state.mix.samplerSlots = static_cast<int> ((packed >> 25) & 0x3f);
        state.mix.granularSlots = static_cast<int> ((packed >> 31) & 0x3f);
        state.mix.gravitySlots = static_cast<int> ((packed >> 37) & 0x3f);
        state.mix.bassSlots = static_cast<int> ((packed >> 43) & 0x3f);
        return state;
    }
};
