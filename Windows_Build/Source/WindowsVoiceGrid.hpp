#pragma once
// Windows-only grid and browser colours: current state is persisted in
// theme_current.json; named themes live only in Themes/[folder/]*.json files.
// There is no fallback to legacy themes.json or voice_grid_themes.json.
// The shared 13-colour Palette and Mac/iPad theme contract are unchanged.
#include "EditorCore/Themes.hpp"
#include "EditorCore/Json.hpp"
#include "WindowsThemePaths.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

namespace oxo::winvoice {
namespace fs = std::filesystem;
enum ExtraSlot { GridBorder, GridEmpty, GridPlaying, GridReleased, BrowserSelection, BrowserBackground, WriteButton, VersionDisplay, PresetName, PopupBackground, PopupText, PopupBorder, PopupHighlight, PopupHighlightText, ExtraCount };
using Palette = std::array<uint32_t,ExtraCount>;
inline constexpr std::array<const char*,ExtraCount> Keys={
    "voiceGridBorder","voiceGridEmpty","voiceGridPlaying","voiceGridReleased",
    "browserSelection","browserBackground",
    "writeButton","versionDisplay","presetName","popupBackground","popupText","popupBorder","popupHighlight","popupHighlightText"};
inline constexpr std::array<const wchar_t*,ExtraCount> Labels={
    L"Voice Grid Border",L"Voice Grid Empty",L"Voice Grid Playing",L"Voice Grid Released",
    L"Browser Selection",L"Browser Background",
    L"Write Button",L"Version Display",L"Preset Name",L"Dropdown Background",L"Dropdown Text",L"Dropdown Border",L"Dropdown Highlight",L"Dropdown Highlight Text"};
inline Palette Default(const themes::Palette& theme) {
    const uint32_t label=theme[themes::kLabel];
    const uint32_t border=(((label>>16)&255u)*17u/100u<<16)|
                          (((label>>8)&255u)*17u/100u<<8)|((label&255u)*17u/100u);
    return {border,0x000000,0xFFFFFF,0x999999,theme[themes::kDisplayText],
            theme[themes::kDisplayBottom],0xB81715,0xAD0F0C,0xE0FFFF,
            theme[themes::kDisplayBottom],theme[themes::kDisplayText],theme[themes::kHeader],
            theme[themes::kDisplayText],theme[themes::kDisplayBottom]};
}
inline bool ReadJson(const fs::path& path,json::Value& out) {
    std::error_code ec;
    if(!fs::is_regular_file(path,ec) || ec || fs::file_size(path,ec)>1024*1024 || ec)return false;
    std::ifstream f(path,std::ios::binary);
    if(!f)return false;
    std::string content(std::istreambuf_iterator<char>{f},{});
    return !f.bad() && json::Parse(content,out) && out.IsObject();
}
inline bool ReadExtras(const json::Value& obj,Palette& out) {
    if(!obj.IsObject())return false;
    Palette p=out;
    bool any=false;
    for(size_t i=0;i<Keys.size();i++){
        const auto* v=obj.Find(Keys[i]);uint32_t c=0;
        if(v && v->IsString() && themes::ParseHex(v->string,c)) {p[i]=c;any=true;}
    }
    if(any)out=p;
    return any;
}
inline bool FromCurrentState(const fs::path& file,const themes::Palette& theme,Palette& result) {
    json::Value data;
    if(!ReadJson(file,data))return false;
    const auto* current=data.Find("current");
    return current && current->IsObject() && themes::FromHexMap(*current)==theme &&
           ReadExtras(*current,result);
}
inline bool FromFiles(const fs::path& folder,const themes::Palette& theme,Palette& result) {
    for(const auto& file:winthemepaths::Files(folder)) {
        json::Value custom;
        if(ReadJson(file,custom) && themes::FromHexMap(custom)==theme && ReadExtras(custom,result))
            return true;
    }
    return false;
}
// A freshly selected factory theme uses its remembered live extras (if any)
// or its defaults. It does not borrow extras from similarly coloured files.
inline Palette LoadCurrent(const fs::path& root,const themes::Palette& theme) {
    Palette palette=Default(theme);
    FromCurrentState(root/"theme_current.json",theme,palette);
    return palette;
}
// Session restoration: prefer matching current unsaved state, then look for
// extras on a named theme file with the same base palette.
inline Palette Load(const fs::path& root,const themes::Palette& theme) {
    Palette palette=Default(theme);
    if(FromCurrentState(root/"theme_current.json",theme,palette))return palette;
    FromFiles(root/"Themes",theme,palette);
    return palette;
}
// Persist the live expanded colour selection in theme_current.json, separately
// from the standalone named theme files.
inline bool Remember(themes::Store& store,const Palette& palette) {
    themes::ExtraColors extras=store.CurrentExtras();
    for(size_t i=0;i<Keys.size();++i)extras[Keys[i]]=themes::Hex(palette[i]);
    return store.SetCurrentExtras(std::move(extras));
}
inline bool Save(themes::Store& store,const Palette& palette) {
    const themes::ExtraColors previous=store.CurrentExtras();
    Remember(store,palette);
    if(store.Write())return true;
    store.SetCurrentExtras(previous);
    return false;
}
} // namespace oxo::winvoice
