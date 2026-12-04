# Synth2+

<div align="center">

[![Release](https://img.shields.io/github/v/release/sl2365/Synth2?style=for-the-badge-square&logo=github&logoColor=white&color=C7C786)](https://github.com/sl2365/Synth2/releases/latest/download/Synth2.rar)
[![Release Date](https://img.shields.io/github/release-date/sl2365/Synth2?style=for-the-badge-square&logo=github&logoColor=white&color=yellow)](https://github.com/sl2365/Synth2/releases)

[![Latest Asset Downloads](https://img.shields.io/github/downloads/sl2365/Synth2/latest/Synth2.rar?style=for-the-badge-square&logo=github&logoColor=white&label=downloads-latest&displayAssetName=false&color=blue)](https://github.com/sl2365/Synth2/releases/latest)
[![Total Downloads](https://img.shields.io/github/downloads/sl2365/Synth2/total?style=for-the-badge-square&logo=github&logoColor=white&label=downloads-total&color=blue)](https://github.com/sl2365/Synth2/releases)

</div>

<p align="center"><img src="docs/images/synth2_preview.jpg" width="450" alt="The Synth2+ panel"></p>

### IMPORTANT:
**Synth2+** is a Windows x64 VST3 fork of Chab's Synth2, developed by sl23 (Dead Channel Audio). It retains compatibility with Synth1 presets and the original synthesis architecture, while expanding the interface, preset browser, theme customisation and portable-data features. It adds a resonant Notch filter and reduces clicking when a square LFO modulates amplitude.

| Feature | Chab's Synth2 | Synth2+ (sl23) |
|---|---|---|
| Filter types | 5 types: LP12, LP24, HP12, BP12, LPDL | 6 types, adding a resonant Notch filter with adjustable peaks |
| Arpeggiator | 4 modes: Up, Down, Up & Down, Random | Adds As Played, following the order notes are pressed |
| Square LFO to Amp | Original square-wave amplitude modulation | Short transitions to reduce audible clicks |
| GUI layout editor | Fixed interface layout | Built-in editor to move controls, resize sections, save custom layouts, undo and redo changes |
| Custom layouts | Factory layout only | Custom layouts stored in `layout.json`, separately from factory positions |
| GUI zoom | Original zoom handling | Per-instance zoom retained when reopening the GUI and saved with the DAW project; Set as Default for new instances |
| Preset favourites | Standard preset browser | Virtual Favourites bank with Go to bank for locating the original preset |
| Bank sorting | Standard preset order | Sort by Name or Number, with case-insensitive natural sorting and unchanged preset slot numbers |
| Preset reload | Standard preset controls | Dedicated button to reload the original saved preset |
| Preset colour display | Standard browser colouring | Individual preset colours editable through a dedicated colour picker, with an option to enable or disable them |
| Theme storage | Central `themes.json`, plus individual theme files | Individual JSON files in `Themes`, with separate current-theme state and support for nested folders |
| Theme Editor | Standard palette editor | Redesigned visual editor with colour swatches, interactive colour picker, RGB sliders, hexadecimal entry and colour Copy/Paste |
| Theme customisation | Standard palette options | Additional colours for the voice grid, preset browser, selection display, Write button, version display, preset names and dropdown menus |
| Theme management | Standard theme selection | Factory submenu, user-defined folders, folder-based Load and Save menus, reset to loaded theme colours, overwrite confirmation and Recycle Bin deletion |
| GUI interaction | Original Windows control behaviour | Themed parameter dropdowns, graphical LFO waveform menus, knob hover readouts in the main display, improved LED double-click reset and control positioning |
| Voice grid | Original voice display | Release indication follows the amplitude envelope release time |
| Portable data | `Synth2_Data` beside the VST3 bundle | Also supports `Synth2_Data` beside the internal VST3 binary |
| Standard data folders | Oxo Music\Oxo Synth2 under AppData and Documents | Independent `Synth2_Data` folders under AppData and Documents; automatic creation of missing `settings.json` |
| Plugin identity | Oxo Synth2 / Oxo Music | Synth2+ / Dead Channel Audio, with distinct VST3 processor and controller IDs |
| Version numbering | Standard three-part version | Four-part version, following Chab's first three version components, with native Windows File Version and Product Version metadata |

Both versions retain the original synthesis architecture, including oscillators, envelopes, LFOs, effects, delay, chorus, unison and Synth1 preset support.

This fork deliberately preserves the sound of the five original filter algorithms. The additional Notch filter is the principal new DSP feature; square-wave amplitude modulation also includes a targeted de-clicking improvement. Other enhancements primarily affect the GUI, workflow and data management.

Chab's upstream also supports Windows VST3, so the Windows port itself isn't a fork-only feature.

**Plugin identity and compatibility:** From v1.1.5.49, the Windows fork is named Synth2+ and is distributed as `Synth2+.vst3`. Its new VST3 IDs distinguish it from both Chab's version and earlier sl23 releases. Existing DAW projects using the previous Synth2 plugin will still require that version; keep it installed if needed. Existing preset formats and `Synth2_Data` folder names are unchanged.

## Theme Editor

The redesigned Theme Editor provides live colour editing and a scrollable list of theme components. Colours can be reset individually or together to the currently loaded or last saved theme, rather than the factory palette.

Themes can be organised into subfolders within `Synth2_Data\Themes`. These appear as submenus throughout the interface, with built-in themes grouped under **Factory**. Save lets you select an existing user theme to overwrite or choose **New Theme** to open the Windows Save dialogue. Factory themes are protected from overwriting and deletion.

Individual preset name colours can be edited separately using **Set Colour...** in the preset browser. These are stored as preset metadata without changing synthesis parameters. Custom hexadecimal preset colours may not be recognised by the original Synth1.

See the Synth2 manual for detailed operation.

## Original info

The following describes Chab's original Synth2 project. Synth2+ is the Windows x64 VST3 fork described above.

A free, open-source recreation of **Synth1**, the classic freeware synthesizer by Daichi Laboratory ([website](https://daichilab.sakura.ne.jp/softsynth/index.html)).

Synth1 has been my go-to synth for years, as it has for many musicians, with thousands of patches on the web.
Sadly, it seems to have been abandoned in recent years. No updates, no email replies. Mac users can keep it on life support with Rosetta, but Rosetta will be gone in macOS 28 (see [this article](https://developer.apple.com/news/?id=w5ngl9k2)).

Synth2 aims to keep those sounds playable on modern computers. Open source, so that anyone can keep the project alive in the future.


- **Same parameters, same UI:** Some UX improvements (MIDI Learn, themes, etc.), but nothing was changed in the synth engine.
- **Import patches:** All Synth1 patches (`.sy1` files and zip banks) load just like in Synth1.
- **Carefully modeled with Claude:** Opus 5.5 generated ~ 3 GB of measurement data before modeling every parameter one by one.

Note: the original Synth1 was studied only through its audio output. The binary was never disassembled or decompiled (see the clean-room rule in [AGENTS.md](AGENTS.md#rules)).

Formats: macOS VST3 + AUv2, iPad AUv3, Windows VST3 (x64).

## Relationship to Synth1

Synth2 is an independent recreation of Synth1 by Daichi Laboratory. It is
**not affiliated with or endorsed by** Daichi Laboratory. No Synth1 code,
binaries or artwork are used. The sound was matched only by measuring the
original plugin's audio output (clean-room; see `tools/s1ref`).

Chab emailed Daichi in January 2025 and October 2026 to propose
open-sourcing or supporting Synth1, and even offered to raise funds for their
time, but got no reply.

Synth1 is a trademark/work of its respective owner. Patches (`.sy1`) are
loaded for compatibility only; no Synth1 banks are distributed.

> Dear Daichi, if you're reading this: I hope you're well. I'm not trying to take over your project; I'd just love to keep Synth1 patches playable for future generations. Please [contact me](https://oxo-music.com/support/): if you'd rather this project didn't exist, I'll take it down. Above all, I would love to see YOUR original code released under an open-source license. I'd be happy to maintain it if you're open to it.

#### Where the Windows version keeps your files

The **Windows Synth2+ (sl23) fork** uses its own `Synth2_Data` folders,
separate from the official Oxo Synth2 installation. The built-in data-folder
name is the same in portable and non-portable configurations.

**Without portable mode:**

- **Settings and user data:** `%APPDATA%\Synth2_Data\` (normally
  `C:\Users\<WindowsUsername>\AppData\Roaming\Synth2_Data\`). This is
  where `settings.json`, `theme_current.json`, `Themes\*.json`,
  `midi_mappings.json`, layout and other user-state/index files live.
  Custom themes are individual files in `Themes` or its subfolders; **`themes.json` is not used**. Missing `settings.json` files are created automatically with default settings.
- **Preset bank library:** `Documents\Synth2_Data\` (your Windows
  *Documents* known folder; it can be redirected, so it is not necessarily
  under `C:\Users`). Imported bank folders live under this library root.

**With portable mode:** create a folder named `Synth2_Data` in either of these
locations (no installation or registry changes required):

1. **Beside the loaded VST3 binary:**
   `Synth2+.vst3\Contents\x86_64-win\Synth2_Data\` (inside the VST3 bundle).
2. **Beside the outer VST3 bundle:**
   `<VST3 installation directory>\Synth2_Data\`.

If both portable folders exist, **the binary-adjacent folder takes precedence**.
Portable mode stores settings, individual themes and other user files in that
`Synth2_Data` folder; preset banks live in its `Presets\` subfolder. When
neither portable folder exists, Synth2+ uses the two Windows user folders
listed above. Restart your DAW after adding, removing or relocating a portable
folder so all plugin instances use the same selection.

**Existing data is not migrated or deleted automatically.** Older data in
`%APPDATA%\Oxo Music\Oxo Synth2\` and
`Documents\Oxo Music\Oxo Synth2\` is not read by this Windows fork.
Keep a backup and manually copy any desired settings, themes or bank folders
to the new locations before relying on them. When switching to portable mode,
place bank folders under `Synth2_Data\Presets\`, not beside the settings
files. This Windows-only folder change does not alter the macOS/iPad storage
locations or preset formats. The separate Windows identity change is described above.

## Building the Windows fork

See [build.md](build.md) for build requirements. Double-click `build_windows.bat` in the project root. Build caches, intermediate files and logs are stored in the root `build/` folder, and the finished `Synth2+.vst3` bundle is placed in `dist/` after a successful build. Both folders are excluded from source control.

## License

The code is under the [MIT License](LICENSE).

Third-party: Steinberg VST3 SDK (MIT), Apple AudioUnitSDK (Apache 2.0).

The names "Oxo", "Oxo Music" and "Oxo Synth2" and the app icons are not
covered by the code license: forks must use their own name and icons.
