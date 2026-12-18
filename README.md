# JV-880 Split Glass for Melodee

A JV-880 instrument for **Melodee on the Akai MPC Sample**. This unofficial port of [sd88me's plug-in](https://github.com/sd88me/mpc-vst-jv880) adds a screen for three knobs, the data wheel and the hardware buttons. It does not work on stock Sample firmware.

**Unmaintained.** I made this for my own MPC Sample and am sharing it as-is. No support or updates are planned. You can fork it under the [non-commercial licence](LICENSE).

[Download the MPC Sample release](https://github.com/zikajk/jv880-melodee/releases/latest) • [Installation and required filenames](INSTALL.txt) • [Credits and licences](NOTICES.md)

![Split Glass FILTER and TONES design at both display sizes, with example data](docs/split-glass.png)

## Install

Use the attached **JV880-Split-Glass-Melodee.zip**, not GitHub's automatic source download. Extract it and copy only `sd88me - VST - JV-880` into `Melodee/Plugins/`. It shares ID `JV88` with the original. Back up your existing plug-in and projects. Do not install both builds at once.

**No ROMs, samples, patch cache or expansion cards are included.** Supply the five JV-880 v1.0.0 files you have the right to use. Put them in `jv880-roms/roms/` inside the plug-in folder, as described in [INSTALL.txt](INSTALL.txt). Without these files the instrument cannot play. No ROM downloads or requests, please.

## Play

Open JV-880 on a PLUGIN track. Enable plug-in screens, then choose **B1 PANEL** on Stage. Wait for the first scan. Pads play notes on every page.

- **− / +** cycle FILTER, SHAPE, SPACE and TONES. From FILTER press − to get straight to TONES.
- **Wheel** changes patches after a short pause. **SHIFT + wheel** changes bank. Push for BROWSE. Press − to choose a bank and + to choose a patch. Turn with SHIFT for ten rows at a time. Push again to return.
- **K1–K3** follow the three labels at the bottom. Move the white triangle to the cyan mark to take control. ALL adjusts active layers together. The filter sketch and values refer to the first active layer.
- **TONES**: turn to a layer, tap MUTE to switch it on or off, push to edit it. Use − / + for sections, wheel for a row or wave, SHIFT + wheel for another layer. Push to return. Further down are PATCH, SAVE FAVOURITE and RANDOM PATCH.
- **Edits** show `*`. Tap ERASE on the top level to restore the sound or in an editor to restore a row. ERASE + pot is the host default, not the loaded value. BROWSE > FAVOURITES includes one temporary LAST EDIT slot. Tap ERASE twice to delete a selection. Keep the `jv880-roms/` directory when moving your installation: it also holds your favourites.

Switching expansion cards may interrupt notes. If audio breaks up, check TONES > PATCH > INFO for a rising DROPS count. The Melodee release is ARM64 only and has no touchscreen skin. It retains the upstream plug-in version and parameter IDs.

## Build on Linux

The release ZIP contains the complete project under `source/`. The SDK headers, font, notices and panel generator are included. Use Bash, Python 3 with Pillow and FreeType support, GNU binutils and a C++17 compiler. No ROMs are needed to compile or run the panel tests.

1. `bash build.sh native` runs the layout and input tests and builds `build/jv880-native.so` for a desktop test host.
2. `bash build.sh arm64` builds `build/jv880-arm64.so` and `build/sample-pages.json`. Use `aarch64-linux-gnu-g++` or set `ARM64_CXX` to a compatible Linux AArch64 GNU compiler. If it adds a host library search path, install `patchelf` or set `ARM64_PATCHELF`.
3. To package from a Git checkout, build the committed source, then run `python3 package.py`. The ZIP includes the source, not a standalone binary for redistribution.

See [NOTICES.md](NOTICES.md) and [LICENSE](LICENSE) before sharing any changes. This is a free, non-commercial community release, not an official product.
