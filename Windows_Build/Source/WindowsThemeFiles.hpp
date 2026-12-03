#pragma once

// Windows saved themes: only individual Themes/[folder/]<name>.json files.
// Current unsaved colours/preferences are stored in theme_current.json;
// this code never reads, writes, imports or deletes themes.json.
// File-safety helpers are cross-platform for standalone regression tests.

#include "EditorCore/Themes.hpp"
#include "WindowsVoiceGrid.hpp"
#include "WindowsThemePaths.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace oxo::winthemefiles {
namespace fs = std::filesystem;

struct Entry {
    themes::Named theme;
    bool file = true; // all user themes are individual files
};

inline bool SameName(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) return false;
    return true;
}

// Windows filename rules; reject invalid names instead of silently changing
// them (which could overwrite an unrelated existing theme file).
inline std::string SafeName(std::string name) {
    const auto first = name.find_first_not_of(" \t");
    if (first == std::string::npos) return {};
    const auto last = name.find_last_not_of(" \t");
    name = name.substr(first, last - first + 1);
    if (name.empty() || name.size() > 180 || name.front() == '.' || name.back() == '.' || name.back() == ' ') return {};
    for (unsigned char c : name)
        if (c < 32 || c == 127 || c == '<' || c == '>' || c == ':' || c == '"' || c == '/' ||
            c == '\\' || c == '|' || c == '?' || c == '*') return {};
    std::string base = name.substr(0, name.find('.'));
    std::transform(base.begin(), base.end(), base.begin(), [](unsigned char c) { return char(std::toupper(c)); });
    if (base == "CON" || base == "PRN" || base == "AUX" || base == "NUL" ||
        (base.size() == 4 && (base.substr(0, 3) == "COM" || base.substr(0, 3) == "LPT") &&
         base[3] >= '1' && base[3] <= '9')) return {};
    return name;
}

// A key is a relative UTF-8 path without the .json extension. Keep folder
// identity separate from the display label and reject traversal/absolute paths.
inline std::string SafeKey(std::string key) {
    std::replace(key.begin(),key.end(),'\\','/');
    size_t start=0, depth=0;
    std::string result;
    while(true) {
        const auto slash=key.find('/',start);
        const auto raw=key.substr(start,slash-start);
        const auto part=SafeName(raw);
        // Preserve the exact existing folder spelling; only trim the leaf
        // as the original Save dialog did.
        if(part.empty()||(slash!=std::string::npos&&part!=raw))return {};
        if(!result.empty())result+='/';
        result+=part;
        if(slash==std::string::npos)return result;
        if(++depth>winthemepaths::MaxDepth)return {};
        start=slash+1;
    }
}
inline bool ResolveKey(const fs::path& root,const std::string& key,fs::path& folder,std::string& leaf) {
    if(key.empty() || SafeKey(key)!=key)return false;
    folder=root;
    size_t start=0;
    while(true) {
        const auto slash=key.find('/',start);
        const auto part=key.substr(start,slash-start);
        if(slash==std::string::npos){leaf=part;return true;}
        folder/=fs::path(std::u8string(part.begin(),part.end()));
        if(!winthemepaths::Plain(folder,true))return false;
        start=slash+1;
    }
}
// Convert an absolute path chosen in the native Save dialog to a theme key.
// Canonicalise the existing parent directory to prevent writes outside Themes,
// including through directory links. Never silently rename the chosen leaf.
inline std::string KeyForSavePath(const fs::path& root,const fs::path& selected) {
    if(!selected.is_absolute() || !winthemepaths::JsonExtension(selected))return {};
    std::error_code ec;
    const auto base=fs::canonical(root,ec);if(ec)return {};
    const auto parent=fs::canonical(selected.parent_path(),ec);if(ec)return {};
    const auto relative=parent.lexically_relative(base);
    if(relative.empty() || relative.is_absolute())return {};
    for(const auto& part:relative)if(part=="..")return {};
    const auto stem=selected.stem();
    const auto key=winthemepaths::Utf8(relative=="."?stem:relative/stem);
    if(key.empty() || SafeKey(key)!=key)return {};
    fs::path folder;std::string leaf;
    return ResolveKey(base,key,folder,leaf)?key:std::string{};
}
// Preserve independent user files, even when their palette/name matches a
// factory theme. List nested files under their full relative keys.
inline std::vector<Entry> List(const fs::path &root) {
    std::vector<Entry> out;
    for(const auto& file:winthemepaths::Files(root)) {
        auto relative=file.lexically_relative(root);relative.replace_extension();
        const auto key=winthemepaths::Utf8(relative);
        if(key.empty()||SafeKey(key)!=key)continue;
        std::error_code ec;
        if(fs::file_size(file,ec)>64*1024||ec)continue;
        json::Value source;
        if(winvoice::ReadJson(file,source))out.push_back({{key,themes::FromHexMap(source)},true});
    }
    return out;
}

// Resolves an existing spelling, including .JSON and ASCII case differences.
// Do not take an arbitrary first match if a case-sensitive filesystem has
// two conflicting files; refuse to replace or delete either one.
inline fs::path ExistingLeaf(const fs::path &folder, const std::string &name, bool &ambiguous) {
    ambiguous = false;
    fs::path found;
    std::error_code ec;
    for (fs::directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec), end;
         !ec && it != end; it.increment(ec)) {
        const auto path = it->path();
        if (!winthemepaths::JsonExtension(path)) continue;
        const auto stem = path.stem().u8string();
        if (!SameName(std::string(stem.begin(), stem.end()), name)) continue;
        if (!found.empty() || !winthemepaths::Plain(path,false)) { ambiguous = true; return {}; }
        found = path;
    }
    if (ec) ambiguous = true;
    return found;
}

inline fs::path ExistingFile(const fs::path& root,const std::string& key,bool& ambiguous) {
    fs::path folder;std::string leaf;
    if(!ResolveKey(root,key,folder,leaf)){ambiguous=true;return {};}
    return ExistingLeaf(folder,leaf,ambiguous);
}

inline fs::path UnusedBackup(const fs::path &file, std::string_view suffix) {
    for (int i = 0; i < 10000; ++i) {
        fs::path candidate = file;
        candidate += std::string(suffix) + (i ? "." + std::to_string(i) : "");
        std::error_code ec;
        if (!fs::exists(candidate, ec) && !ec) return candidate;
    }
    return {};
}

// Save always writes a complete colour flat map. On replacing an existing
// file, make a uniquely named backup first. Keep the old file if any step
// fails.
inline bool Save(const fs::path &root, std::string name, const themes::Palette &palette,
                 const winvoice::Palette &voice) {
    name = SafeKey(std::move(name));
    fs::path folder;std::string leaf;
    if (!ResolveKey(root,name,folder,leaf)) return false;
    std::error_code ec;
    fs::create_directories(root, ec);
    if (ec) return false;
    bool ambiguous = false;
    fs::path target = ExistingLeaf(folder, leaf, ambiguous);
    if (ambiguous) return false;
    const bool replacing = !target.empty();
    if (!replacing) {
        const std::u8string utf8(leaf.begin(), leaf.end());
        target = folder / fs::path(utf8 + u8".json");
    }
    themes::ExtraColors extras;
    if (replacing) {
        if (fs::is_symlink(target, ec) || ec || !fs::is_regular_file(target, ec) || ec ||
            fs::file_size(target, ec) > 64 * 1024 || ec) return false;
        // An existing file must be readable before it can be replaced.
        std::ifstream in(target, std::ios::binary);
        std::string old((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        json::Value existing;
        if (in.bad() || !json::Parse(old, existing) || !existing.IsObject()) return false;
        extras = themes::ExtraHexColors(existing);
    }
    for (size_t i = 0; i < winvoice::Keys.size(); ++i) extras[winvoice::Keys[i]] = themes::Hex(voice[i]);
    const std::string next = themes::HexMapWithExtras(palette, extras) + "\n";
    if (replacing) {
        std::ifstream in(target, std::ios::binary);
        std::string old((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (!in.bad() && old == next) return true; // idempotent Save, no unnecessary backups
        const fs::path backup = UnusedBackup(target, ".bak");
        if (backup.empty() || !fs::copy_file(target, backup, fs::copy_options::none, ec) || ec) return false;
    }
    fs::path tmp = target;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out || !(out << next) || !out.flush()) {
            fs::remove(tmp, ec);
            return false;
        }
    }
#if defined(_WIN32)
    if (!MoveFileExW(tmp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        fs::remove(tmp, ec);
        return false;
    }
#else
    fs::rename(tmp, target, ec);
    if (ec) { fs::remove(tmp, ec); return false; }
#endif
    return true;
}

// Delete archives the original file rather than destroying it.
inline bool Archive(const fs::path &folder, const std::string &name) {
    if (name.empty() || SafeKey(name) != name) return false;
    bool ambiguous = false;
    const fs::path source = ExistingFile(folder, name, ambiguous);
    if (ambiguous || source.empty()) return false;
    std::error_code ec;
    if (fs::is_symlink(source, ec) || ec || !fs::is_regular_file(source, ec) || ec) return false;
    const fs::path backup = UnusedBackup(source, ".deleted.bak");
    if (backup.empty()) return false;
    fs::rename(source, backup, ec);
    return !ec;
}


// Load the extra Windows-specific colours by the SELECTED FILE NAME.
// Matching only the 13 base colours is insufficient: two themes can have
// identical base colours but different voice-grid/browser colours.
inline winvoice::Palette VoiceForFile(const fs::path &folder, const std::string &name,
                                      const themes::Palette &expected) {
    winvoice::Palette palette = winvoice::Default(expected);
    bool ambiguous = false;
    const fs::path file = ExistingFile(folder, name, ambiguous);
    if (ambiguous || file.empty()) return palette;
    json::Value source;
    if (winvoice::ReadJson(file, source) && themes::FromHexMap(source) == expected)
        winvoice::ReadExtras(source, palette);
    return palette;
}

// A menu tree contains labels and indices into the original choices, never
// renumbered file names. Factory and user choices remain separate.
struct MenuFolder {
    std::string name;
    std::vector<MenuFolder> folders;
    std::vector<size_t> leaves;
};
inline MenuFolder UserTree(const std::vector<themes::Named>& choices,size_t first) {
    MenuFolder root;
    for(size_t i=first;i<choices.size();++i) {
        const auto& key=choices[i].name;
        auto* node=&root;
        size_t start=0;
        for(auto slash=key.find('/');slash!=std::string::npos;slash=key.find('/',start)) {
            const auto name=key.substr(start,slash-start);
            auto it=std::find_if(node->folders.begin(),node->folders.end(),[&](const auto& folder){return folder.name==name;});
            if(it==node->folders.end()){node->folders.push_back({name,{},{}});it=std::prev(node->folders.end());}
            node=&*it;start=slash+1;
        }
        node->leaves.push_back(i);
    }
    return root;
}
inline std::string LeafLabel(const std::string& key) {
    const auto slash=key.find_last_of('/');
    return slash==std::string::npos?key:key.substr(slash+1);
}
#if defined(_WIN32)
inline std::wstring MenuLabel(const std::string& utf8) {
    const int n=MultiByteToWideChar(CP_UTF8,0,utf8.data(),int(utf8.size()),nullptr,0);
    if(n<=0)return L"?";
    std::wstring wide(size_t(n),L'\0'),result;
    MultiByteToWideChar(CP_UTF8,0,utf8.data(),int(utf8.size()),wide.data(),n);
    for(auto c:wide){result+=c;if(c==L'&')result+=c;}
    return result;
}
inline void AppendThemeLeaf(HMENU menu,const std::string& name,UINT command,bool checked) {
    const auto label=MenuLabel(name);
    AppendMenuW(menu,MF_STRING|(checked?MF_CHECKED:0),command,label.c_str());
}
inline void AppendUserTree(HMENU menu,const MenuFolder& tree,const std::vector<themes::Named>& choices,
                           UINT first,int active,bool root) {
    for(const auto& folder:tree.folders) {
        HMENU sub=CreatePopupMenu();if(!sub)continue;
        AppendUserTree(sub,folder,choices,first,active,false);
        const auto label=MenuLabel(root&&SameName(folder.name,"Factory")?folder.name+" (user)":folder.name);
        if(!AppendMenuW(menu,MF_POPUP,UINT_PTR(sub),label.c_str()))DestroyMenu(sub);
    }
    if(!tree.folders.empty()&&!tree.leaves.empty())AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    for(auto i:tree.leaves)AppendThemeLeaf(menu,LeafLabel(choices[i].name),first+UINT(i),int(i)==active);
}
inline void AppendChoices(HMENU menu,const std::vector<themes::Named>& choices,UINT first,int active=-1) {
    if(!menu)return;
    const size_t factoryCount=themes::Factory().size();
    HMENU factory=CreatePopupMenu();
    if(factory){
        for(size_t i=0;i<factoryCount;++i)AppendThemeLeaf(factory,choices[i].name+(i==0?" (default)":""),first+UINT(i),int(i)==active);
        if(!AppendMenuW(menu,MF_POPUP,UINT_PTR(factory),L"Factory"))DestroyMenu(factory);
    }
    if(choices.size()>factoryCount){
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        AppendUserTree(menu,UserTree(choices,factoryCount),choices,first,active,true);
    }
}
#endif

} // namespace oxo::winthemefiles
