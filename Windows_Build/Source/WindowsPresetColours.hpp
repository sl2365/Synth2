#pragma once
// Colour metadata only. Never decode/re-encode a preset or change its version.
#include "EditorCore/Themes.hpp"
#include <optional>
#include <string>
#include <string_view>
#include <fstream>
#include <filesystem>
#include <iterator>
#include <system_error>
#ifdef _WIN32
#include <windows.h>
#endif
namespace oxo::winpresetcolour {
inline constexpr uint32_t kUnread=0x1000000u,kDefault=0x1000001u;
inline uint32_t Parse(std::string_view s) {
    while(!s.empty() && (s.back()==' ' || s.back()=='\t'))s.remove_suffix(1);
    if(s=="red")return 0xFF7777; if(s=="blue")return 0x7FB8FF;
    if(s=="purple")return 0xC49BFA; if(s=="green")return 0x56E496;
    if(s=="cyan")return 0x64E6E6; if(s=="magenta")return 0xFF80DA;
    if(s=="yellow")return 0xF4A340;
    uint32_t rgb=0;
    return s.size()==7 && s.front()=='#' && themes::ParseHex(s,rgb)?rgb:kDefault;
}
// Iterate physical lines without changing encoding, BOM, or newline style.
struct Line {size_t start,end,next;};
inline Line Next(std::string_view s,size_t start) {
    size_t end=s.find_first_of("\r\n",start);if(end==s.npos)end=s.size();
    size_t next=end;
    if(next<s.size()) {const char c=s[next++];if(c=='\r' && next<s.size() && s[next]=='\n')++next;}
    return {start,end,next};
}
inline uint32_t ReadText(std::string_view s) {
    uint32_t rgb=kDefault;
    for(size_t pos=Next(s,0).next;pos<s.size();) {
        const auto l=Next(s,pos);const auto line=s.substr(l.start,l.end-l.start);
        if(line.substr(0,6)=="color=")rgb=Parse(line.substr(6));
        pos=l.next;
    }
    return rgb;
}
inline std::optional<std::string> Recolour(std::string_view s,uint32_t rgb) {
    if(s.empty() || s.find('\0')!=s.npos || (rgb>0xffffff && rgb!=kDefault))return std::nullopt;
    const auto first=Next(s,0);
    if(first.end==0 || first.next==first.end)return std::nullopt;
    const auto value=rgb==kDefault?std::string("default"):themes::Hex(rgb);
    std::string result(s.substr(0,first.next));
    bool found=false;
    for(size_t pos=first.next;pos<s.size();) {
        const auto l=Next(s,pos);const auto line=s.substr(l.start,l.end-l.start);
        if(line.substr(0,6)=="color=") {
            result+="color="+value; result+=s.substr(l.end,l.next-l.end); found=true;
        } else result+=s.substr(l.start,l.next-l.start);
        pos=l.next;
    }
    if(!found) result.insert(first.next,"color="+value+std::string(s.substr(first.end,first.next-first.end)));
    return result;
}
inline std::optional<std::string> ReadFile(const std::filesystem::path& path) {
    std::error_code ec;
    if(std::filesystem::is_symlink(path,ec)||ec||!std::filesystem::is_regular_file(path,ec)||ec||
       std::filesystem::file_size(path,ec)>1024*1024||ec)return std::nullopt;
    std::ifstream f(path,std::ios::binary);if(!f)return std::nullopt;
    std::string text(std::istreambuf_iterator<char>{f},{});
    if(f.bad()||text.empty())return std::nullopt;return text;
}
#ifdef _WIN32
inline bool Save(const std::filesystem::path& path,const std::string& expected,uint32_t colour) {
    const auto original=ReadFile(path);if(!original||*original!=expected)return false;
    auto revised=Recolour(*original,colour);if(!revised)return false;if(*revised==*original)return true;
    // Create a unique file beside the preset; never overwrite an unrelated temp.
    std::filesystem::path temp=path;temp+=L".colour-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64())+L".tmp";
    HANDLE out=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(out==INVALID_HANDLE_VALUE)return false;
    DWORD written=0;const DWORD size=static_cast<DWORD>(revised->size());
    const bool ok=WriteFile(out,revised->data(),size,&written,nullptr)&&written==size&&FlushFileBuffers(out);
    CloseHandle(out);
    // Recheck contents before replacing so an edit made while the picker was open isn't lost.
    const auto current=ReadFile(path);
    if(!ok||!current||*current!=expected||!ReplaceFileW(path.c_str(),temp.c_str(),nullptr,0,nullptr,nullptr)) {
        DeleteFileW(temp.c_str());return false;
    }
    return true;
}
#endif
}
