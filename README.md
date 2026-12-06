# Lucky Compressor

Compression, made clear. Lucky Compressor is a free compressor for macOS (VST®3 and AU) that teaches you how compression works, and how the classic compressors differ, while you use it (and that you can still leave on a mix): four modes with the classics' settings on one set of dials, a Compare that plays your sound at the compressed sound's loudness so you hear the compression rather than the loudness, and a Lab that shows what your settings do to your sound and to a single snare hit.

**[Website and download](https://tomdmaguire.github.io/lucky-compressor/)** · a sibling of [Lucky Reverb](https://github.com/tomdmaguire/lucky-reverb) and [Lucky Reference](https://github.com/tomdmaguire/lucky-reference) · product spec in [`docs/spec.md`](docs/spec.md)

![Lucky Compressor in FET mode on a drum loop with the Lab open: the GR, THE LAB and Compare row, your sound with the gain-reduction line, a test snare with Colour steps, and six knobs](docs/assets/fet.png)

## Install

Download [**Lucky-Compressor.pkg**](https://github.com/tomdmaguire/lucky-compressor/releases/latest/download/Lucky-Compressor.pkg) and open it. It installs the VST3 and the Audio Unit (Apple Silicon and Intel) into `/Library/Audio/Plug-Ins`.

Lucky Compressor isn't signed or notarised by Apple (that needs a paid developer account), so macOS won't open the installer the first time. Click **Done**, then go to **System Settings → Privacy & Security**, scroll down and click **Open Anyway**.

A zip for installing by hand is also on the [releases page](https://github.com/tomdmaguire/lucky-compressor/releases/latest); its `INSTALL.txt` explains the steps.

**Updating or removing.** The installer replaces the old version. If you ever copied Lucky Compressor into `~/Library/Audio/Plug-Ins` by hand, delete those copies so your DAW doesn't load the old one. To remove Lucky Compressor, delete `Lucky Compressor.vst3` and `Lucky Compressor.component` from `/Library/Audio/Plug-Ins/VST3` and `/Library/Audio/Plug-Ins/Components`.

## Features

- **Four modes on one set of dials**: Clean, plus FET, Opto and VCA in the style of the classics (think 1176, LA-2A and SSL bus compressor). Each gives you its classic's controls: attack and release ranges, ratios and switch positions, checked against the manuals and, for the SSL, measured hardware. Underneath, all four share one engine, so they show how the classics are set up differently, not exactly how each sounds (see [`docs/modes-and-classics.md`](docs/modes-and-classics.md)). Attack (10 µs to 100 ms), Release (5 ms to 5 s) and Ratio keep one scale in every mode, so you can see where each classic sits. Each mode remembers its own settings, Colour included; Mix and Blend are shared.
- **Compare with uncompressed**: plays your sound without compression at the compressed sound's loudness (K-weighted, predicted from the last 3 seconds of your audio), so switching back and forth only changes the compression. It never pushes a peak above −1 dBFS; if it can't match without doing so, it says so. The compressed sound only changes when you turn a knob: **Make-up** (per mode, before Mix or Blend) is yours to set.
- **Gain reduction hidden by default**, so you listen to the result instead of chasing a number. Click **GR** to see it (it asks first, once per instance, and you can turn the question off). The Threshold dial glows softly while the compressor works.
- **Threshold** works the same way in every mode, in dB; the Lab shows FET's Input and Opto's Peak Reduction underneath.
- **Hover help**: hovering a mode shows what it is and what it's good for, and hovering any control explains it in an info bar along the bottom (hide it from the ••• menu).
- **The Lab** (THE LAB, under the modes): opens a drawer with your sound drawn before and after, the threshold and the gain reduction as a line, and a real snare (with a little room) run through your settings and drawn cycle by cycle. **PLAY** plays it, compressed exactly as drawn, on its own path so it never touches your track. Close it to mix by ear.
- **Colour**: FET, Opto and VCA add a taste of their classic's tone, an approximation built from published measurements of real units and from our own hardware measurements (see [`docs/colour-sources.md`](docs/colour-sources.md)). It always plays at 1× (about the hardware's level); in the Lab, steps of Off, 1×, 5× and 20× let you hear it exaggerated and show the harmonics it adds.
- **Mix or Blend**, per mode: Mix crossfades from dry to compressed; Blend keeps the dry signal at 0 dB and adds the compressed one underneath (New York style).
- **No keyboard shortcuts**: every key stays with your DAW.
- **Window size** from 75% to 200%, from the ••• menu.
- **Light**: about 0.1 to 0.6% of one core per instance at 48 kHz on an Apple Silicon Mac, the slowest block under 4% of its deadline at a 32-sample buffer, and no latency.

Lucky Compressor never goes online.

## Building

Requirements: macOS 13 or newer, Xcode (with the command line tools selected), CMake 3.25 or newer and Ninja, and [Lucky Labs](https://github.com/tomdmaguire/lucky-labs), the suite's shared code, checked out beside this folder (or pass `-DLUCKY_LABS_DIR=<path>`).

```sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

JUCE is fetched automatically by CMake. The plug-ins are copied into `~/Library/Audio/Plug-Ins` only if you configure with `-DLUCKY_COMPRESSOR_INSTALL_AFTER_BUILD=ON`. To release, set the version in `CMakeLists.txt` (`project(... VERSION x.y.z)`), rename the changelog's `## Unreleased` section to `## vx.y.z`, then push a tag `vx.y.z`. GitHub Actions checks the three agree, builds, tests, validates the AU, ad-hoc signs and publishes `Lucky-Compressor.pkg` and a zip, with that changelog section as the release notes. The release workflow can also be run by hand (Actions → Release → Run workflow) to build the packages without publishing.

### Tools

```sh
build/LuckyCompressorBench [seconds]          # CPU per instance, Compare's match prediction and Lab timings
build/LuckyCompressorSnapshot <scene> out.png # renders the editor (clean, fet, opto, vca, ask, fet-colour, ...)
tools/render-screenshots.sh                   # renders every docs image (and the Lucky Labs card)
build/LuckyCompressorMeasure_artefacts/Release/LuckyCompressorMeasure ...  # measures Lucky Compressor, or hardware through an audio interface
```

Measurements of our own Behringer 676 and of Lucky Compressor are in [`measurements/`](measurements/).

## Licence

Copyright (C) 2026 Tom Maguire. Lucky Compressor is free software under the [GNU Affero General Public License v3.0](LICENSE), with no warranty. It is built with [JUCE](https://juce.com), used here under the AGPLv3; the licences of the third-party code it includes are in Lucky Labs' [`THIRD-PARTY-NOTICES.txt`](https://github.com/tomdmaguire/lucky-labs/blob/main/Resources/THIRD-PARTY-NOTICES.txt), which ships with every release. The interface is set in Barlow (SIL Open Font License, in [Lucky Labs](https://github.com/tomdmaguire/lucky-labs/blob/main/Resources/Fonts/OFL.txt)). The test snare is "kensnare1" by spacemanfan on freesound (CC0); see [`Resources/README.md`](Resources/README.md).

1176 and LA-2A are trademarks of Universal Audio, Inc.; SSL is a trademark of Solid State Logic; Behringer is a trademark of Music Tribe. Lucky Compressor is an independent project, not affiliated with or endorsed by them; the names only describe the style each mode follows. VST is a registered trademark of Steinberg Media Technologies GmbH. Audio Units is a trademark of Apple Inc. Other product names are trademarks of their owners.
