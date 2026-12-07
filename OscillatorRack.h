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
    gravity = 1
};

struct OscillatorSlot
{
    std::uint8_t id = 0;
    OscillatorKind kind = OscillatorKind::wavetable;
    bool enabled = false;
};

struct OscillatorRackState
{
    static constexpr std::size_t maxSlots = 4;

    std::array<OscillatorSlot, maxSlots> slots {};
    std::uint8_t count = 2;
    std::uint8_t nextId = 3;
    std::uint16_t revision = 0;

    OscillatorRackState()
    {
        slots[0] = { 1, OscillatorKind::wavetable, true };
        slots[1] = { 2, OscillatorKind::gravity, true };
    }
};

struct OscillatorRackMix
{
    int wavetableSlots = 0;
    int gravitySlots = 0;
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
        if (slot.kind == OscillatorKind::wavetable) ++mix.wavetableSlots;
        else if (slot.kind == OscillatorKind::gravity) ++mix.gravitySlots;
    }
    return mix;
}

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
    OscillatorRack() : appliedState (pack (audioState)) {}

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

    OscillatorRackState getAppliedState() const noexcept
    {
        return unpack (appliedState.load (std::memory_order_acquire));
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
            appliedState.store (pack (audioState), std::memory_order_release);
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

    // Producer calls may come from both the UI and host state restore; audio only consumes the lock-free queue.
    mutable std::mutex producerMutex;
    BoundedSpscQueue<OscillatorRackState, queueCapacity> commands;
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
        return kind == OscillatorKind::wavetable || kind == OscillatorKind::gravity;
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

    static std::uint64_t pack (const OscillatorRackState& state) noexcept
    {
        std::uint64_t packed = static_cast<std::uint64_t> (state.count & 0x07)
                             | (static_cast<std::uint64_t> (state.nextId) << 3);
        packed |= static_cast<std::uint64_t> (state.revision & 0x1fff) << 51;
        for (std::size_t i = 0; i < OscillatorRackState::maxSlots; ++i)
        {
            const auto shift = 11 + i * 10;
            const auto slot = state.slots[i];
            packed |= static_cast<std::uint64_t> (slot.id) << shift;
            packed |= static_cast<std::uint64_t> (slot.kind == OscillatorKind::gravity) << (shift + 8);
            packed |= static_cast<std::uint64_t> (slot.enabled) << (shift + 9);
        }
        return packed;
    }

    static OscillatorRackState unpack (std::uint64_t packed) noexcept
    {
        OscillatorRackState state;
        state.count = static_cast<std::uint8_t> (packed & 0x07);
        state.nextId = static_cast<std::uint8_t> ((packed >> 3) & 0xff);
        state.revision = static_cast<std::uint16_t> ((packed >> 51) & 0x1fff);
        for (std::size_t i = 0; i < OscillatorRackState::maxSlots; ++i)
        {
            const auto shift = 11 + i * 10;
            state.slots[i].id = static_cast<std::uint8_t> ((packed >> shift) & 0xff);
            state.slots[i].kind = ((packed >> (shift + 8)) & 1) != 0
                                ? OscillatorKind::gravity : OscillatorKind::wavetable;
            state.slots[i].enabled = ((packed >> (shift + 9)) & 1) != 0;
        }
        return state;
    }
};
