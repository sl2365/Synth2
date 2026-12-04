#include "Windows_Build/Source/StorageSelection.hpp"
#include "Windows_Build/Source/WindowsManualPaths.hpp"
#include "OxoSynth2VST3/source/VoiceStateProxy.hpp"
#include "Windows_Build/Source/WindowsVoiceActivity.hpp"
#include "Windows_Build/Source/WindowsZoomSettings.hpp"
#include "EditorCore/State.hpp"
#include <filesystem>
#include <chrono>
#include <iostream>
#include <fstream>
#include <string>
#include <system_error>

namespace fs = std::filesystem;
namespace paths = oxo::storage::paths;

int main() {
    const fs::path staging = fs::temp_directory_path() /
        ("oxo_synth2_storage_test_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const fs::path bundleDirectory = staging / "Plugins";
    const fs::path local = bundleDirectory / "Synth2_Data";
    const fs::path moduleDirectory = bundleDirectory / "Synth2+.vst3" / "Contents" / "x86_64-win";
    const fs::path moduleLocal = moduleDirectory / "Synth2_Data";
    const fs::path standardData = staging / "Roaming" / "Synth2_Data";
    const fs::path standardLibrary = staging / "Documents" / "Synth2_Data";
    std::error_code ec;
    fs::create_directories(bundleDirectory, ec);
    if (ec) return 1;
    auto select = [&] { return paths::Choose(moduleDirectory, bundleDirectory, standardData, standardLibrary,
                                            [](const fs::path &p) { std::error_code error;
                                                return fs::is_directory(p, error); }); };
    auto fail = [&](const char *message) { std::cerr << "FAIL " << message << '\n'; fs::remove_all(staging, ec); return 1; };
    auto normal = select();
    if (normal.portable || normal.data != standardData || normal.library != standardLibrary)
        return fail("normal mode must not be changed");
    std::cout << "PASS normal folders without portable data\n";

    fs::create_directories(local, ec);
    if (ec) return fail("create temporary local data folder");
    auto portable = select();
    if (!portable.portable || portable.data != local || portable.library != local / "Presets")
        return fail("portable location detection");
    if (portable.standardData != standardData || portable.standardLibrary != standardLibrary)
        return fail("fork-specific standard paths must remain accessible");
    std::cout << "PASS portable selection and configured standard paths retained\n";

    fs::create_directories(moduleLocal, ec);
    if (ec) return fail("create binary-adjacent portable data folder");
    auto nearest = select();
    if (!nearest.portable || nearest.data != moduleLocal || nearest.library != moduleLocal / "Presets")
        return fail("binary-adjacent folder must take precedence over bundle-adjacent folder");
    std::cout << "PASS binary-adjacent portable folder takes precedence\n";

    fs::remove_all(moduleLocal, ec);
    auto fallback = select();
    if (!fallback.portable || fallback.data != local)
        return fail("fall back to bundle-adjacent portable folder");
    std::cout << "PASS falls back to bundle-adjacent portable folder\n";

    fs::remove_all(local, ec);
    auto restored = select();
    if (restored.portable || restored.data != standardData || restored.library != standardLibrary)
        return fail("normal mode after removing portable folder");
    std::cout << "PASS return to normal mode when folder removed\n";
    // Manual lookup never changes storage mode or writes user data.
    const fs::path bundle = bundleDirectory / "Synth2+.vst3";
    const fs::path plainManualInBinary = moduleDirectory / "Synth2_Manual.pdf";
    const fs::path manualInBinary = moduleDirectory / "Synth2_Manual_v1.1.5.25.pdf";
    const fs::path manualBesideBundle = bundleDirectory / "Synth2_Manual.pdf";
    const fs::path manualInAppData = standardData / "Synth2_Manual.pdf";
    const std::vector<fs::path> manualSearch = {
        moduleDirectory, bundle / "Contents" / "Resources", bundle,
        bundleDirectory, standardData, standardLibrary
    };
    if (!oxo::winmanual::Find(manualSearch,L"1.1.5.27").empty())
        return fail("missing manual should not resolve");
    std::cout << "PASS missing manual returns no path\n";

    // The stable unversioned filename must work beside the plugin binary.
    { std::ofstream output(plainManualInBinary); output << "test"; }
    if (oxo::winmanual::Find(manualSearch,L"1.1.5.27") != plainManualInBinary)
        return fail("find plain Synth2_Manual.pdf beside binary");
    fs::remove(plainManualInBinary,ec);
    std::cout << "PASS plain Synth2_Manual.pdf beside binary\n";

    // An older versioned PDF must still open after the plugin version bumps.
    { std::ofstream output(manualInBinary); output << "test"; }
    if (oxo::winmanual::Find(manualSearch,L"1.1.5.27") != manualInBinary)
        return fail("find older versioned manual in binary folder");
    std::cout << "PASS find existing versioned manual beside binary\n";

    { std::ofstream output(manualBesideBundle); output << "test"; }
    if (oxo::winmanual::Find(manualSearch,L"1.1.5.27") != manualInBinary)
        return fail("binary folder must take priority");
    fs::remove(manualInBinary,ec);
    if (oxo::winmanual::Find(manualSearch,L"1.1.5.27") != manualBesideBundle)
        return fail("find manual beside VST3 bundle");
    std::cout << "PASS bundled plugin search precedence and fallback\n";

    fs::remove(manualBesideBundle,ec);
    fs::create_directories(standardData,ec);
    if (ec) return fail("create AppData folder for manual test");
    { std::ofstream output(manualInAppData); output << "test"; }
    if (oxo::winmanual::Find(manualSearch,L"1.1.5.27") != manualInAppData)
        return fail("AppData Synth2_Data fallback");
    std::cout << "PASS standard Synth2_Data manual fallback\n";

    // The VST3 hidden grid proxies must transmit Release with a large,
    // unambiguous value, not a tiny fraction easily lost by a host.
    for (int voice = 0; voice < oxo::voiceproxy::kCount; ++voice) {
        for (int state = 0; state <= 2; ++state) {
            const uint64_t original = uint64_t(state) << (2 * voice);
            const double value = oxo::voiceproxy::Normalized(oxo::voiceproxy::State(original, voice));
            if (value != state / 2.0 || oxo::voiceproxy::BitsForVoice(voice, value) != original)
                return fail("voice proxy state roundtrip (Idle, Releasing, Playing)");
        }
    }
    std::cout << "PASS voice grid transport preserves each of 32 voices and Release\n";
    // The GUI must display Release even when host/controller polling skips
    // a short intermediate state. This is ONLY a display treatment.
    {
        oxo::winvoice::ActivityDisplay grid;
        if(grid.Update(2u,1000) != 2u) return fail("voice grid Playing state");
        if(grid.Update(0u,1033) != 1u) return fail("voice grid missed Release fallback");
        if(grid.Update(0u,1120) != 1u) return fail("voice grid Release visible across refreshes");
        if(grid.Update(0u,1153) != 0u) return fail("voice grid Release expires");
        if(grid.Update(1u,2000) != 1u) return fail("voice grid real Release state");
        if(grid.Update(1u,2300) != 1u) return fail("voice grid long actual Release persists");
        if(grid.Update(2u,2350) != 2u) return fail("voice grid retrigger takes precedence");
        if(grid.Update(0u,2370) != 1u) return fail("voice grid retrigger then Release");
        if(grid.Update(0u,2500) != 0u) return fail("voice grid returns to Idle");
        oxo::winvoice::ActivityDisplay high;
        constexpr uint64_t lastVoice = 2ull << 62;
        if(high.Update(lastVoice,1000) != lastVoice ||
           high.Update(0,1030) != (1ull << 62) || high.Update(0,1200) != 0)
            return fail("voice grid 32nd voice transition");
    }
    std::cout << "PASS voice grid Release drawing survives missed/brief transitions\n";
    // First-run settings are created at the selected data root, without
    // overwriting existing settings or enabling portable mode automatically.
    {
        namespace settings = oxo::settings;
        namespace zoom = oxo::winzoom;
        const auto ensure = [](const fs::path &root) {
            return zoom::EnsureDefaultSettings(root, "programChange");
        };
        const auto fresh = staging / "fresh" / "AppData" / "Synth2_Data";
        std::string contents;
        if (fs::exists(fresh) || !ensure(fresh) ||
            !settings::ReadFile(fresh / settings::kFileName, contents) ||
            settings::Load(fresh,"programChange") != "false" ||
            zoom::LoadDefaultWidth(fresh) != zoom::kDefaultWidth)
            return fail("first-run settings with both existing defaults");
        const std::string defaults = contents;
        if (!ensure(fresh) || !settings::ReadFile(fresh / settings::kFileName, contents) || contents != defaults)
            return fail("repeat initialization must leave settings unchanged");
        std::cout << "PASS first-run settings creation and repeat initialization\n";

        const auto existing = staging / "existing";
        fs::create_directories(existing, ec);
        const std::string custom = "{\r\n  \"programChange\": true, \"windowsEditorWidth\": 1155, \"future\": {\"enabled\": true}\r\n}\r\n";
        { std::ofstream f(existing / settings::kFileName, std::ios::binary); f << custom; }
        if (!ensure(existing) || !settings::ReadFile(existing / settings::kFileName, contents) || contents != custom ||
            !settings::LoadBool(existing,"programChange",false) || zoom::LoadDefaultWidth(existing) != 1155)
            return fail("existing settings byte preservation");
        if (settings::WriteFile(existing / settings::kFileName, defaults, false) ||
            !settings::ReadFile(existing / settings::kFileName, contents) || contents != custom)
            return fail("first-run commit must not replace an existing file");
        std::cout << "PASS existing settings and no-replace commit\n";

        const std::string older = "{\"programChange\":true}\n";
        { std::ofstream f(existing / settings::kFileName, std::ios::binary); f << older; }
        if (!ensure(existing) || !settings::ReadFile(existing / settings::kFileName, contents) || contents != older ||
            zoom::LoadDefaultWidth(existing) != zoom::kDefaultWidth)
            return fail("old settings without zoom preserved");
        const std::string malformed = "not JSON";
        { std::ofstream f(existing / settings::kFileName, std::ios::binary); f << malformed; }
        if (!ensure(existing) || !settings::ReadFile(existing / settings::kFileName, contents) || contents != malformed)
            return fail("malformed existing settings must not be replaced");
        std::cout << "PASS old and malformed existing settings preserved\n";

        if (ensure({})) return fail("empty root must not write settings");
        const auto blocked = staging / "blocked";
        { std::ofstream f(blocked); f << "keep"; }
        if (ensure(blocked) || !settings::ReadFile(blocked, contents) || contents != "keep")
            return fail("unusable data root must fail without replacement");
        const auto collision = staging / "collision";
        fs::create_directories(collision / settings::kFileName, ec);
        if (ec || ensure(collision) || !fs::is_directory(collision / settings::kFileName))
            return fail("settings filename occupied by directory");
        std::cout << "PASS invalid and blocked data locations fail safely\n";

        // Simulate both selected roots using the actual storage chooser.
        if (!ensure(select().data) || !fs::is_regular_file(standardData / settings::kFileName) || fs::exists(local))
            return fail("standard initialization does not create portable folder");
        fs::create_directories(local, ec);
        if (ec || !ensure(select().data) || !fs::is_regular_file(local / settings::kFileName) ||
            !settings::ReadFile(standardData / settings::kFileName, contents) || contents != defaults)
            return fail("portable initialization is independent of standard settings");
        if (!zoom::SaveDefaultWidth(local, 770) || !settings::SaveBool(local,"programChange",true) ||
            !ensure(local) || zoom::LoadDefaultWidth(local) != 770 || !settings::LoadBool(local,"programChange",false) ||
            zoom::LoadDefaultWidth(standardData) != zoom::kDefaultWidth || settings::LoadBool(standardData,"programChange",true))
            return fail("normal settings saves remain independent after initialization");
        std::cout << "PASS portable and standard settings initialized and saved independently\n";
    }
    // Default is read once per instance; accepted resize affects the state,
    // not settings.json. Explicit default save does not resize existing instances.
    {
        namespace zoom = oxo::winzoom;
        namespace state = oxo::vst3;
        const fs::path root = staging / "zoom";
        if(zoom::LoadDefaultWidth(root) != 700 || !zoom::SaveDefaultWidth(root,770))
            return fail("initial zoom default");
        state::PluginState a,b;
        a.editorWidth=uint32_t(zoom::LoadDefaultWidth(root));
        b.editorWidth=uint32_t(zoom::LoadDefaultWidth(root));
        a.editorWidth=1155;
        if(b.editorWidth!=770 || zoom::LoadDefaultWidth(root)!=770)
            return fail("instance zoom does not change default or another instance");
        if(!zoom::SaveDefaultWidth(root,int(a.editorWidth)) || b.editorWidth!=770 || zoom::LoadDefaultWidth(root)!=1155)
            return fail("explicit default only changes future instance width");
        std::cout << "PASS independent instance widths and explicit default setting\n";

        a.patch.name="Zoom test"; a.patch.values[0]=1; a.volume=42;
        a.program={"test bank",12}; a.theme="{\"panel\":\"#123456\"}";
        const auto patchText=oxo::s2::WriteSy1(a.patch);
        const auto blob=state::EncodeState(a);
        state::PluginState decoded;
        if(blob[4]!=5 || !state::DecodeState(blob.data(),blob.size(),decoded) ||
           decoded.editorWidth!=1155 || decoded.volume!=42 || decoded.program.bank!=a.program.bank ||
           decoded.program.slot!=12 || decoded.theme!=a.theme ||
           oxo::s2::WriteSy1(decoded.patch)!=patchText)
            return fail("VST3 state zoom roundtrip with original patch/program/theme/volume");
        std::cout << "PASS zoom stored in VST3 state without changing patch data\n";

        a.editorWidth=0;
        const auto legacy=state::EncodeState(a);
        if(legacy[4]!=4 || !state::DecodeState(legacy.data(),legacy.size(),decoded) || decoded.editorWidth!=0 ||
           zoom::RestoredWidth(decoded.editorWidth,770)!=770 || oxo::s2::WriteSy1(decoded.patch)!=patchText)
            return fail("legacy v4 state remains readable, missing zoom uses current/default");
        for(uint32_t version=1;version<=3;++version) {
            std::vector<uint8_t> old{'O','X','S','2'};
            const auto append=[&](uint32_t v) {
                for(int i=0;i<4;++i) old.push_back(uint8_t(v>>(8*i)));
            };
            append(version);
            if(version>=2) append(uint32_t(a.volume));
            if(version>=3) {
                append(uint32_t(a.program.slot)); append(uint32_t(a.program.bank.size()));
                old.insert(old.end(),a.program.bank.begin(),a.program.bank.end());
            }
            old.insert(old.end(),patchText.begin(),patchText.end());
            if(!state::DecodeState(old.data(),old.size(),decoded) || decoded.editorWidth!=0 ||
               oxo::s2::WriteSy1(decoded.patch)!=patchText || !decoded.theme.empty() ||
               decoded.volume!=(version>=2?a.volume:oxo::s2::kVolumeParam.def) ||
               decoded.program.slot!=(version>=3?a.program.slot:-1))
                return fail("legacy v1-v3 state compatibility");
        }
        if(zoom::RestoredWidth(577,770)!=770 || zoom::RestoredWidth(2311,770)!=770 ||
           zoom::RestoredWidth(0xffffffffu,770)!=770 || zoom::RestoredWidth(578,770)!=578 ||
           zoom::RestoredWidth(2310,770)!=2310)
            return fail("zoom validation");
        // Header truncated immediately before its new uint32 width.
        const size_t widthOffset=24+a.program.bank.size()+a.theme.size();
        if(state::DecodeState(blob.data(),widthOffset+3,decoded)) return fail("truncated zoom state");
        std::cout << "PASS old state compatibility and zoom bounds/truncation validation\n";
    }
    fs::remove_all(staging, ec);
    std::cout << "20 tests, 0 failed\n";
    return 0;
}
