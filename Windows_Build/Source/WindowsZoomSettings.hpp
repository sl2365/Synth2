#pragma once

// Global DEFAULT editor width only: existing windowsEditorWidth setting.
// Current width belongs to the individual VST3 instance, never to this file.

#include "EditorCore/Settings.hpp"

#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>

namespace oxo::winzoom {
namespace fs = std::filesystem;
constexpr std::string_view kKey = "windowsEditorWidth";
inline constexpr int kDefaultWidth = 700;
inline constexpr int kMinWidth = 578;  // 75% of the 770-pixel design width
inline constexpr int kMaxWidth = 2310; // 300%
inline constexpr bool ValidWidth(int64_t width) { return width >= kMinWidth && width <= kMaxWidth; }
inline constexpr int RestoredWidth(uint32_t saved, int current) {
    return ValidWidth(saved) ? int(saved) : current; // old state has no width
}

inline int LoadWidth(const fs::path& root, int fallback, int minimum, int maximum) {
    const std::optional<std::string> token = settings::Load(root, kKey);
    if (!token) return fallback;
    int width = 0;
    const char *end = token->data() + token->size();
    const auto result = std::from_chars(token->data(), end, width);
    if (result.ec != std::errc{} || result.ptr != end || (*token)[0] < '0' || (*token)[0] > '9' ||
        width < minimum || width > maximum) return fallback;
    return width;
}

inline bool SaveWidth(const fs::path& root, int width, int minimum, int maximum) {
    if (width < minimum || width > maximum) return false;
    return settings::Save(root, kKey, std::to_string(width));
}
// Populate the two existing defaults on a fresh Windows installation only.
// The program-change key is supplied by storage::kProgramChangeKey.
inline bool EnsureDefaultSettings(const fs::path& root, std::string_view programChangeKey) {
    return settings::EnsureFile(root, "{\n  \"" + std::string(programChangeKey) + "\": false,\n  \"" +
        std::string(kKey) + "\": " + std::to_string(kDefaultWidth) + "\n}\n");
}
inline int LoadDefaultWidth(const fs::path& root) {
    return LoadWidth(root, kDefaultWidth, kMinWidth, kMaxWidth);
}
inline bool SaveDefaultWidth(const fs::path& root, int width) {
    return SaveWidth(root, width, kMinWidth, kMaxWidth);
}
} // namespace oxo::winzoom
