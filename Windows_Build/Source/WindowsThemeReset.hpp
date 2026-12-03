#pragma once
// The last loaded/saved theme, independent of its live editable colours.
#include "WindowsVoiceGrid.hpp"

namespace oxo::wintheme {
struct ResetSnapshot {
    themes::Palette standard;
    winvoice::Palette extra;
    uint32_t Colour(int slot) const {
        return slot < themes::kSlotCount ? standard[size_t(slot)]
            : extra[size_t(slot-themes::kSlotCount)];
    }
};
} // namespace oxo::wintheme
