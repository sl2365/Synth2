#pragma once
// Shared Windows-only named-theme traversal. Do not follow directory links or
// reparse points (including junctions). No changes to the shared theme format.
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>
#include <vector>
#if defined(_WIN32)
#include <windows.h>
#endif

namespace oxo::winthemepaths {
namespace fs = std::filesystem;
inline std::string Utf8(const fs::path& p) {
    const auto s=p.generic_u8string(); return {s.begin(),s.end()};
}
inline bool Less(const std::string& a,const std::string& b) {
    auto lower=[](unsigned char c){return std::tolower(c);};
    if(std::lexicographical_compare(a.begin(),a.end(),b.begin(),b.end(),[&](auto x,auto y){return lower(x)<lower(y);}))return true;
    if(std::lexicographical_compare(b.begin(),b.end(),a.begin(),a.end(),[&](auto x,auto y){return lower(x)<lower(y);}))return false;
    return a<b;
}
inline bool Plain(const fs::path& path,bool directory) {
    std::error_code ec;
    const auto s=fs::symlink_status(path,ec);
    if(ec || (directory?!fs::is_directory(s):!fs::is_regular_file(s)))return false;
#if defined(_WIN32)
    const DWORD attrs=GetFileAttributesW(path.c_str());
    if(attrs==INVALID_FILE_ATTRIBUTES || (attrs&FILE_ATTRIBUTE_REPARSE_POINT))return false;
#endif
    return true;
}
inline bool JsonExtension(const fs::path& p) {
    auto ext=Utf8(p.extension());
    std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return char(std::tolower(c));});
    return ext==".json";
}
inline constexpr size_t MaxDepth=32;
inline constexpr size_t MaxFiles=10000;
inline void Collect(const fs::path& dir,std::vector<fs::path>& out,size_t depth=0) {
    std::vector<fs::path> folders,files;
    std::error_code ec;
    for(fs::directory_iterator it(dir,fs::directory_options::skip_permission_denied,ec),end; !ec && it!=end;it.increment(ec)) {
        const auto p=it->path(); const auto name=Utf8(p.filename());
        if(name.empty()||name.front()=='.')continue;
        if(depth<MaxDepth && Plain(p,true))folders.push_back(p);
        else if(JsonExtension(p)&&Plain(p,false))files.push_back(p);
    }
    const auto less=[](const auto& a,const auto& b){return Less(Utf8(a.filename()),Utf8(b.filename()));};
    std::sort(files.begin(),files.end(),less);std::sort(folders.begin(),folders.end(),less);
    // Root files first preserves priority for older session palette fallback.
    for(const auto& p:files){if(out.size()>=MaxFiles)return;out.push_back(p);}
    for(const auto& p:folders){if(out.size()>=MaxFiles)return;Collect(p,out,depth+1);}
}
inline std::vector<fs::path> Files(const fs::path& root) {
    std::vector<fs::path> out;Collect(root,out);return out;
}
} // namespace oxo::winthemepaths
