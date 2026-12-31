# Confound

Repeats, jumps and transitions played from MIDI notes. Sibling of [Confine](https://github.com/sybianca/confine), [Contort](https://github.com/sybianca/contort), [Convect](https://github.com/sybianca/convect), [Converse](https://github.com/sybianca/converse) and [Conform](https://github.com/sybianca/conform).

**Status: early version.** AU, VST3 and CLAP on macOS first; VST3 and CLAP on Linux and Windows are compiled and tested every night, not tried in a host.

![The window of Confound](docs/ui/window.png)

## Keys

Five octaves from C2 (MIDI note 48), one repeat rate each: 1/4, 1/8, 1/16, 1/32, 1/64. In every octave:

- the first eight keys repeat a slice taken at beat 1, 1.5, 2 … 4.5 of the bar, as it was last played;
- the last four repeat beat 1 through a closing low-pass, a rising high-pass, a gate or a fade.

The last key wins, and the one held before comes back. Starts and ends are quantized to 1/16 by default. The pads play with the mouse too. Details in [docs/SPEC.md](docs/SPEC.md) (in French).

## Send notes to it

- **Ableton Live**: put Confound on the audio track. On a MIDI track, set *MIDI To* to that track, then to *Confound*.
- **REAPER**: put the MIDI item on the track of the plug-in, or send MIDI to that track.
- **Logic**: the AU is a *MIDI-controlled effect*. Insert it on an instrument track and choose the audio in its *Side Chain* menu.

## Build and test

You need a C++20 compiler, CMake 3.25 or later and Ninja.

```sh
git clone --recurse-submodules https://github.com/sybianca/confound.git
cd confound
cmake --preset release
cmake --build --preset release
ctest --preset release
```

The bundles are in `build/release/Confound_artefacts/Release/`; nothing is installed. The `macos-release` preset builds for Apple silicon and Intel. `confound-render <folder>` writes a demonstration before and after, `confound-snapshot <file.png>` draws the window.

### Continuous integration

Pushes to main and pull requests run [quick checks](.github/workflows/ci.yml) on Linux without submodules: headers, notices and the engine suite. `bash tools/quick-check.sh` does the same locally.

[Portability](.github/workflows/portability.yml) builds the plug-ins and plays a key through each format. It runs every night at 03:17 UTC and on version tags (`v*`), on the three platforms. For a single one, start it from **Actions → Run workflow**.

## Licence

[AGPL-3.0-only](LICENSE). Dependencies and their licences: [THIRD_PARTY.md](THIRD_PARTY.md).
