# Third-party components

| Component | Version | Licence | Used in |
| --- | --- | --- | --- |
| [IBM Plex Sans](https://github.com/IBM/plex) | 2.0.0, copied from Confine | OFL-1.1, `ui/fonts/OFL.txt` | Window |
| Confine: palette, layout and small knob geometry | commit `1b2580a` | AGPL-3.0-only | `ui/`, adapted |
| Converse: `tests/check_spdx.cmake`, `tests/check_third_party.cmake`, `tools/quick-check.sh`, `.github/workflows/` | commit `e27f885` | AGPL-3.0-only | Same paths here, adapted |
| [JUCE](https://github.com/juce-framework/JUCE) | 9.0.7 (`ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a`) | AGPL-3.0 | Plug-in |
| [VST 3 SDK](https://github.com/steinbergmedia/vst3sdk), bundled with JUCE | 3.8.0 | MIT | VST3 |
| [AudioUnitSDK](https://github.com/apple/AudioUnitSDK), bundled with JUCE | 1.1.0 | Apache-2.0 | AU |
| [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) | `cacbc07d54a86f35c2c4430ab37cdb57b6b746da` | MIT | CLAP |
| [clap](https://github.com/free-audio/clap), [clap-helpers](https://github.com/free-audio/clap-helpers) | 1.2.10 (`195b42a004144fab0b3cf95e9c067187d15365b7`), `a380c978f429103e08afc1d17e9efbf3e3c96ee2` | MIT | CLAP |

## Bundled with JUCE and compiled in

Versions from `libs/JUCE/JUCE.spdx.json`. The FLAC, Ogg Vorbis, Opus and WebP readers of JUCE are left out of the build.

| Component | Version | Licence | Used in |
| --- | --- | --- | --- |
| [AudioUnitSDK](https://github.com/apple/AudioUnitSDK) | 1.1.0 | Apache-2.0 | AU only |
| [HarfBuzz](https://github.com/harfbuzz/harfbuzz) | 15.0.0 | MIT-Modern-Variant | Text |
| [SheenBidi](https://github.com/Tehreer/SheenBidi) | 2.9.0 | Apache-2.0 | Text |
| [LunaSVG](https://github.com/sammycage/lunasvg) | 3.5.0 | MIT | Drawing |
| [PlutoVG](https://github.com/sammycage/plutovg) | 1.3.2 | MIT | Drawing |
| [libpng](http://www.libpng.org/pub/png/libpng.html) | 1.6.58 | libpng-2.0 | Images |
| [jpeglib](https://ijg.org) | 10.0 | IJG | Images. This software is based in part on the work of the Independent JPEG Group |
| [zlib](https://zlib.net) | 1.3.2 | Zlib | Compression |
