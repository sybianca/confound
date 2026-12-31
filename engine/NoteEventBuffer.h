// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "Engine.h"

namespace confound
{

// Events arrive in sample order. If a block overflows, end its accepted
// prefix with an all-notes-off so a dropped release cannot leave a repeat on.
class NoteEventBuffer
{
public:
    static constexpr std::size_t capacity = 512;

    void clear() noexcept
    {
        count_ = 0;
        overflowed_ = false;
    }

    void add (int offset, int note, bool down) noexcept
    {
        if (count_ < events_.size())
            events_[count_++] = { offset, note, down };
        else if (! overflowed_)
        {
            events_.back() = { offset, -1, false };
            overflowed_ = true;
        }
    }

    std::span<const NoteEvent> events() const noexcept { return { events_.data(), count_ }; }

private:
    std::array<NoteEvent, capacity> events_ {};
    std::size_t count_ = 0;
    bool overflowed_ = false;
};

} // namespace confound
