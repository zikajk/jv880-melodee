# Attribution and redistribution

Split Glass is an unofficial modification of [sd88me's MPC JV-880 2.0.4](https://github.com/sd88me/mpc-vst-jv880/tree/25f7527c675198a5d9635fd021b64017c062fdb9). The manufacturer string, plug-in ID and parameter order stay unchanged for compatibility. This is not a release by sd88me. The Melodee port by zikajk adds the panel, control map, EDIT pages, favourites storage and read-only wave queries. It omits the upstream touchscreen artwork and build history. Version 1.0.1 also modifies the engine's transport, loading and control logic and the SDK wrapper's state and program handling.

The plug-in and port are distributed under the **original MAME-derived terms** in [LICENSE](LICENSE), not the licence of modern MAME. Do not sell the plug-in or use it in a commercial product or activity. When redistributing the modified work include the complete source, notices, terms and disclaimers. The release ZIP includes the source alongside the installation folder. The separately licensed components below retain their own licences.

- Engine: [Charles Vestal's Schwung JV-880](https://github.com/charlesvestal/schwung-jv880/tree/e907e2b96fc2514ce930390b293540e2655c998b), based on giulioz's JV-880 emulation and nukeykt's Nuked SC-55. Copyright (C) 2021, 2024 nukeykt. See [engine provenance](src/VENDORED.md) and original notices in `src/dsp`.
- Schwung plug-in API: copyright (c) 2025-2026 Charles Vestal. MIT permission and notice in [plugin_api_v1.h](src/dsp/plugin_api_v1.h).
- libresample: Dominic Mazzoni, based on resample-1.7. Distributed under the [BSD option](licenses/libresample-BSD.txt).
- `framework/`: three headers from [MPC Plugin Builder SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk/tree/c2a720c87dd68cec2d95fe0382099f9b279c3707), [inMusic MIT licence](licenses/mpc-sdk-MIT.txt). The ABI header is the SDK's independent interface description, not Steinberg SDK source.
- `src/screen/sample_screen.h`: [Sample Plugin SDK](https://github.com/keremimo/sample-plugin-sdk/tree/c324440), [Kerem Kilic / Ellic Studio MIT licence](licenses/sample-screen-MIT.txt).
- Roboto Condensed: [SIL Open Font License 1.1](tools/fonts/OFL-RobotoCondensed.txt). The build renders glyphs from the included font.

Product names identify compatible hardware and software. Roland, Akai, inMusic, Steinberg and the upstream developers do not sponsor or endorse this port. No rights to firmware, waveform data or expansion cards are granted or implied.
