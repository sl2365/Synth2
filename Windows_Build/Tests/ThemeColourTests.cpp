// Standalone portable regression test: no DAW or Win32 GUI needed.
#include "Windows_Build/Source/WindowsPresetColours.hpp"
#include "Windows_Build/Source/WindowsThemeFiles.hpp"
#include "Windows_Build/Source/WindowsThemeReset.hpp"
#include <iostream>
#include <cstdlib>
#include <chrono>
using namespace oxo;
int count=0;
void check(bool ok,const char* name){++count;if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}std::cout<<"PASS: "<<name<<'\n';}
int main(){
    using namespace winpresetcolour;
    check(Parse("red")==0xFF7777 && Parse("blue")==0x7FB8FF && Parse("purple")==0xC49BFA && Parse("green")==0x56E496 && Parse("cyan")==0x64E6E6 && Parse("magenta")==0xFF80DA && Parse("yellow")==0xF4A340,"legacy named colours");
    check(Parse("#Ab12cD")==0xAB12CD && Parse("#000000")==0 && Parse("#FFFFFF")==0xFFFFFF,"custom RGB including black and white");
    check(Parse("default")==kDefault && Parse("unrecognised")==kDefault,"default and unknown fallback");
    const std::string original="Legacy name\r\ncolor=red\r\nver=105\r\n0,127\r\n2,5\r\nmetadata=keep\r\n";
    auto changed=Recolour(original,0x123456);
    check(changed && *changed=="Legacy name\r\ncolor=#123456\r\nver=105\r\n0,127\r\n2,5\r\nmetadata=keep\r\n","only colour metadata changes, CRLF and version preserved");
    check(changed && ReadText(*changed)==0x123456,"custom colour readback");
    auto reset=Recolour(*changed,kDefault);
    check(reset && *reset=="Legacy name\r\ncolor=default\r\nver=105\r\n0,127\r\n2,5\r\nmetadata=keep\r\n","reset uses default tag only");
    auto missing=Recolour("Name\nver=100\n0,1\n",0x112233);
    check(missing && *missing=="Name\ncolor=#112233\nver=100\n0,1\n","insert missing colour header without conversion");
    auto cr=Recolour("Name\rcolor=blue\rver=107\r0,19",0xFEDCBA);
    check(cr && *cr=="Name\rcolor=#FEDCBA\rver=107\r0,19","CR-only files and missing terminal newline");
    auto duplicate=Recolour("Name\ncolor=blue\ncolor=red\n0,2\n",0x009999);
    check(duplicate && *duplicate=="Name\ncolor=#009999\ncolor=#009999\n0,2\n","duplicate tags consistently updated");
    check(!Recolour("",0) && !Recolour("Name",0) && !Recolour(std::string("a\0b",3),0) && !Recolour(original,kUnread),"reject malformed or unsupported input");
    auto extras=winvoice::Default(themes::Synth2());
    check(extras.size()==14 && extras[winvoice::WriteButton]==0xB81715 && extras[winvoice::VersionDisplay]==0xAD0F0C && extras[winvoice::PresetName]==0xE0FFFF,"theme defaults and 14 extra roles");
    auto defaults=extras;json::Value oldTheme;
    check(json::Parse("{\"voiceGridBorder\":\"#ABCDEF\",\"browserBackground\":\"#123456\"}",oldTheme) && winvoice::ReadExtras(oldTheme,extras) && extras[0]==0xABCDEF && extras[5]==0x123456 && extras[winvoice::PopupText]==defaults[winvoice::PopupText],"old theme values retained, new roles defaulted");
    auto dir=std::filesystem::temp_directory_path()/ ("synth2-theme-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    extras[winvoice::PopupBorder]=0x999ABC;extras[winvoice::PresetName]=0x336699;
    check(winthemefiles::Save(dir,"Test",themes::Synth2(),extras),"save standalone expanded theme");
    check(winthemefiles::VoiceForFile(dir,"Test",themes::Synth2())==extras,"roundtrip all 14 extra roles");
    themes::Store store(dir/"theme_current.json");winvoice::Remember(store,extras);
    check(store.Write() && winvoice::LoadCurrent(dir,themes::Synth2())==extras,"current theme JSON roundtrip");
    namespace fs=std::filesystem;
    using namespace winthemefiles;
    auto root=dir/"Themes";
    fs::create_directories(root/"Artvera"/"Dark");
    fs::create_directories(root/"My Themes");
    fs::create_directories(root/"Factory");
    fs::create_directories(root/"Empty");
    check(KeyForSavePath(root,root/"New Theme.json")=="New Theme" && KeyForSavePath(root,root/"Artvera/Dark/New Theme.JSON")=="Artvera/Dark/New Theme","native Save path converts to exact root or nested theme key");
    check(KeyForSavePath(root,dir/"Outside.json").empty() && KeyForSavePath(root,root/"../Outside.json").empty() && KeyForSavePath(root,root/"Missing/New.json").empty(),"native Save rejects outside or missing folder");
    check(KeyForSavePath(root,root/"Wrong.txt").empty() && KeyForSavePath(root,root/"CON.json").empty() && KeyForSavePath(root,root/" Blue.json").empty() && KeyForSavePath(root,fs::path("Blue.json")).empty(),"native Save rejects invalid extension, reserved name, silent rename or relative path");
    auto alternate=extras;alternate[winvoice::PresetName]=0xABC123;
    auto distinct=themes::Synth2();distinct[themes::kPanel]=0x123456;
    check(Save(root,"Blue",themes::Synth2(),extras) && Save(root,"Artvera/Blue",themes::Synth2(),alternate) && Save(root,"Artvera/Dark/Blue",distinct,alternate) && Save(root,"My Themes/Blue",themes::Synth2(),extras) && Save(root,"Factory/Synth2",themes::Synth2(),extras),"save duplicate leaf names in independent folders");
    {std::ofstream invalid(root/"bad.json");invalid<<"broken";}
    {std::ofstream backup(root/"Blue.json.bak");backup<<"{}";}
    auto entries=List(root);
    std::vector<std::string> names;for(const auto& e:entries)names.push_back(e.theme.name);
    check(names==std::vector<std::string>{"Blue","Artvera/Blue","Artvera/Dark/Blue","Factory/Synth2","My Themes/Blue"},"recursive list, valid JSON only, deterministic order");
    auto picks=themes::Factory();const auto first=picks.size();for(const auto& e:entries)picks.push_back(e.theme);
    const auto tree=UserTree(picks,first);
    check(tree.leaves==std::vector<size_t>{first} && tree.folders.size()==3 && tree.folders[0].name=="Artvera" && tree.folders[1].name=="Factory" && tree.folders[2].name=="My Themes","root files and folders; factory user folder remains separate");
    check(tree.folders[0].leaves==std::vector<size_t>{first+1} && tree.folders[0].folders.size()==1 && tree.folders[0].folders[0].name=="Dark" && tree.folders[0].folders[0].leaves==std::vector<size_t>{first+2} && LeafLabel(picks[first+2].name)=="Blue","nested menu indices preserve full theme identity");
    check(VoiceForFile(root,"Blue",themes::Synth2())==extras && VoiceForFile(root,"Artvera/Blue",themes::Synth2())==alternate,"same palette and name load exact folder-specific extras");
    auto fallback=winvoice::Default(distinct);
    check(winvoice::FromFiles(root,distinct,fallback)&&fallback==alternate,"session fallback finds nested theme extras");
    check(Save(root,"Artvera/Blue",themes::Synth2(),extras) && fs::exists(root/"Artvera/Blue.json.bak") && !fs::exists(root/"Blue.json.bak.1") && VoiceForFile(root,"Artvera/Blue",themes::Synth2())==extras,"save selected folder and retain backup");
    bool ambiguous=false;
    check(ExistingFile(root,"Artvera/Dark/Blue",ambiguous)==root/"Artvera/Dark/Blue.json" && !ambiguous,"delete lookup resolves exact nested file");
    check(Archive(root,"Artvera/Dark/Blue") && !fs::exists(root/"Artvera/Dark/Blue.json") && fs::exists(root/"Artvera/Dark/Blue.json.deleted.bak") && fs::exists(root/"Blue.json") && fs::exists(root/"Artvera/Blue.json"),"archive helper only touches selected nested file");
    check(SafeKey("Artvera\\Blue")=="Artvera/Blue" && SafeKey("../Blue").empty() && SafeKey("Artvera/../Blue").empty() && SafeKey("C:/Blue").empty() && SafeKey("/Blue").empty() && SafeKey("Artvera//Blue").empty(),"normalize Windows separators and reject unsafe keys");
    check(!Save(root,"../Outside",distinct,extras) && !Save(root,"Missing/Blue",distinct,extras) && !fs::exists(dir/"Outside.json") && !fs::exists(root/"Missing"),"no traversal or silent folder creation");
#if !defined(_WIN32)
    fs::create_directories(dir/"Outside");
    check(Save(dir/"Outside","Hidden",distinct,extras),"external test file");
    fs::create_directory_symlink(dir/"Outside",root/"Link");
    fs::create_symlink(dir/"Outside/Hidden.json",root/"Linked.json");
    check(KeyForSavePath(root,root/"Link/New.json").empty(),"native Save rejects link outside Themes");
    check(List(root).size()==4 && !Save(root,"Link/Hidden",distinct,extras) && !Archive(root,"Linked"),"directory and file links are neither listed nor modified");
#endif
    // Reset snapshots capture the complete loaded/saved theme, not the factory default.
    const auto loaded=themes::Factory().back().palette; // Synth1
    auto savedExtras=winvoice::Default(loaded);
    savedExtras[winvoice::PresetName]=0x13579B;
    savedExtras[winvoice::PopupBorder]=0x2468AC;
    wintheme::ResetSnapshot baseline{loaded,savedExtras};
    auto live=loaded;auto liveExtras=savedExtras;
    live[themes::kPanel]=0x123456;live[themes::kLabel]=0xABCDEF;
    liveExtras[winvoice::PresetName]=0x654321;liveExtras[winvoice::PopupBorder]=0x987654;
    live[themes::kPanel]=baseline.Colour(themes::kPanel);
    check(live[themes::kPanel]==loaded[themes::kPanel] && live[themes::kPanel]!=themes::Synth2()[themes::kPanel] && live[themes::kLabel]==0xABCDEF,"reset standard slot to loaded Synth1 without touching another edit");
    liveExtras[winvoice::PresetName]=baseline.Colour(themes::kSlotCount+int(winvoice::PresetName));
    check(liveExtras[winvoice::PresetName]==0x13579B && liveExtras[winvoice::PopupBorder]==0x987654,"reset custom extra slot without touching another edit");
    bool allSlots=true;
    for(int i=0;i<themes::kSlotCount;++i)allSlots&=baseline.Colour(i)==loaded[size_t(i)];
    for(int i=0;i<winvoice::ExtraCount;++i)allSlots&=baseline.Colour(themes::kSlotCount+i)==savedExtras[size_t(i)];
    check(allSlots,"all standard and extra reset slots map correctly");
    live=baseline.standard;liveExtras=baseline.extra;
    check(live==loaded && liveExtras==savedExtras,"reset all restores both palettes");
    live[themes::kPanel]=0x224466;liveExtras[winvoice::PresetName]=0x112233;
    check(Save(root,"ResetTest",live,liveExtras),"save a new reset baseline");
    baseline={live,VoiceForFile(root,"ResetTest",live)};
    live[themes::kPanel]=0xFFFFFF;liveExtras[winvoice::PresetName]=0;
    check(baseline.Colour(themes::kPanel)==0x224466 && baseline.Colour(themes::kSlotCount+int(winvoice::PresetName))==0x112233,"new saved palette becomes independent reset target");
    std::filesystem::remove_all(dir);
    std::cout<<count<<" checks passed\n";
}
