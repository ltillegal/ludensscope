# LudensScope

[![build](https://github.com/ltillegal/ludensscope/actions/workflows/build.yml/badge.svg)](https://github.com/ltillegal/ludensscope/actions/workflows/build.yml)

[Website](https://ludensscope.com) · [Русский](README.ru.md) · **English** · [❤ Donate](https://www.paypal.com/donate/?business=0eskimo0%40gmail.com&item_name=LudensScope&currency_code=USD)

A minimalist stereo analyser in **VST3, AU, AAX, CLAP** and standalone formats:
spectrum and waterfall, loudness to ITU-R BS.1770-4, true peak, vectorscope,
oscilloscope, a per-band stereo field and a reference workflow. The PRO build
also writes a one-page PDF track report, and the standalone app can meter the
computer's own audio output - a browser, a player, a streaming service - with no
DAW in between.

The free Lite is not a time-limited demo. Holiday offer: PRO is a one-time
EUR 19 (was EUR 29) purchase for the reference workflow, snapshot slots, gain
staging, the per-band stereo field and the PDF track report, all 7 themes and
the advanced FFT/display options. No subscriptions and no telemetry. The project
state stores FFT snapshots, analyser settings, the UI state and the reference
metadata. There are no general plugin presets — only named target curves.

## Repository layout

- `main` — released LudensScope only. Tags `v*` are its releases.
- `dsh` — LudensScope work in progress; merges into `main` when it ships.
- `ludensmatch` — the second product (reference-matching EQ), developed
  separately so its tags and releases cannot collide with LudensScope.

## Lite and PRO

One installer, two editions.

| Feature | Lite | PRO (EUR 19, was EUR 29) |
|---|:---:|:---:|
| Spectrum, waterfall, LUFS/TP/LRA | yes | yes |
| VU, oscilloscope, vectorscope | yes | yes |
| Guides and band solo | yes | yes |
| FFT size/window, speed, span | yes | yes |
| Genre corridor and profiles | - | yes |
| PNG export, update check | yes | yes |
| Reference A-D, transport, MATCH/MIRROR | - | yes |
| Snapshot slots A-D | - | yes |
| Gain staging lines (FFT + oscilloscope) | - | yes |
| Colour themes | Blue | all 7 |
| Tilt, smoothing, FFT overlap | - | yes |
| Peak markers, side/difference curves | - | yes |
| Per-band stereo field (width + correlation) | - | yes |
| Track report to PDF | - | yes |
| System audio capture (standalone, macOS 13+) | yes | yes |
| Target curves and curve presets | - | yes |
| CSV export | - | yes |

Press **UNLOCK** in the header (or `FFT -> Unlock PRO`) and paste the key.
Holiday offer: PRO is a one-time PayPal purchase at EUR 19 (was EUR 29).
After paying, email alek.ludens@gmail.com and you will receive a key.
The licence is offline, stored
in the LudensScope config directory, and includes 1.x updates. No account and
no telemetry. Keys issued from 1.0.4 onward activate on up to 2 machines;
earlier keys stay unrestricted.

[Buy PRO - EUR 19 (was EUR 29)](https://www.paypal.com/ncp/payment/9LQYYZMR7TW7G)

**Existing 0.4.x users keep PRO for free.** The plugin grants a grandfathered
licence when it finds the old `theme.txt` / `curve-presets.json` in the config
directory; if it does not, email alek.ludens@gmail.com for a free key.

## What's inside

| Module | Files |
|---|---|
| LUFS (M/S/I, gating), K-weighting, LRA | `Source/dsp/LoudnessMeter.*` |
| Spectrum: FFT 2048–16384, Hann / Blackman-Harris / flat-top, log scale 20 Hz – 20 kHz, inspector, averaging, target curves | `Source/dsp/SpectrumAnalyzer.*`, `Source/ui/SpectrumView.h` |
| True peak: 4x oversampling, polyphase FIR | `Source/dsp/TruePeakDetector.h` |
| PLR and clip counter | `Source/PluginProcessor.*`, `Source/PluginEditor.cpp` |
| UI: spectrum, waterfall, meters, goniometer, oscilloscope, guides | `Source/ui/*` |
| Reference: loading, analysis, four A-D slots, ORIG/REF, player, drag and drop | `Source/dsp/ReferenceAnalysis.h`, `Source/PluginProcessor.*` |
| Per-band stereo field: cross-spectrum, width, correlation | `Source/dsp/StereoFieldAnalyzer.h`, `Source/ui/SpectrumView.h` |
| Track report: offline analysis, vector PDF | `Source/report/*` |
| System audio capture: ScreenCaptureKit (macOS) | `Source/capture/*` |
| Update check | `Source/ui/UpdateChecker.h` |

The audio thread only filters and measures energy; FFT and drawing run on the
UI thread (data goes through a lock-free `AbstractFifo`). No locks in
`processBlock`.

## Building (Linux)

```bash
cmake --preset default
cmake --build --preset default -j$(nproc)
```

or without presets:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

JUCE (8.0.15) is fetched automatically with `FetchContent`. The built plug-ins
are copied into the system folders; pass `-DLUDENSCOPE_COPY_PLUGIN=OFF` to keep
everything in the build tree - on macOS the AAX copy needs admin rights, so a
plain local build is easier that way. Building only the app:
`cmake --build build --target LudensScope_Standalone`.

Optional calibration checks:

```bash
cmake --preset dev
cmake --build --preset dev -j$(nproc)

# LUFS (BS.1770-4) + true peak + LRA: 13 checks
./build/LudensScopeLoudnessCalibration

# spectrum calibration: a -6 dBFS sine should read about -6 dBFS
./build/LudensScopeCalibration_artefacts/Release/LudensScopeCalibration

# render the UI to PNG without a DAW (editor smoke test)
# Previews are written to the system temp directory by default, so a test run
# does not dirty the tracked docs/ tree. Set LUDENSCOPE_SNAPSHOT_DIR=docs to
# regenerate the documentation images; the first argument still overrides the
# main ui-preview path.
./build/LudensScopeUiSnapshot_artefacts/Release/LudensScopeUiSnapshot
# -> $TMPDIR/LudensScope-snapshots/ui-preview.png
```

## Usage

1. Put the plugin on the master bus or a group.
2. Spectrum: log axis, dBFS scale, the thin amber line is peak hold. Mouse wheel
   over the spectrum zooms octaves around the cursor; double-click resets to
   the full range (20 Hz – 20 kHz). The `SPAN` button cycles 10/8/6/4/2/1
   octaves; the waterfall follows the visible range. Hover to read frequency,
   note, level, peak and the Q of the nearest peak (from its −3 dB width).
   Below is the waterfall (~3/7/14 s of history, no chrome: the block is the
   data); `FREEZE` stops it. Drag the divider to resize the waterfall,
   double-click to reset. The HUD pills at the top show the LOW/MID/HIGH
   energy balance. `GUIDES` opens a menu — Off or a genre zone set (General /
   EDM / Hip-Hop / Rock / Acoustic / Pop / Metal / Jazz / Orchestral / Lo-Fi /
   R&B): a hint of where instruments usually live. Shift/Alt-click a zone to
   solo that band (only the band reaches the output; the analysers still see
   the full mix); repeat to turn it off. Each set is a contiguous 20 Hz -
   20 kHz partition, so a solo always selects one range. `FULL` (or `E`) fills
   the window with the spectrum; in PRO the reference strip stays at the bottom,
   and `OPTIONS → Display → Reference in fullscreen` turns that off;
   the setting is saved with the project. `OPTIONS → Display → Phone preview`
   (or `P`) turns the output into a phone/laptop speaker - mono, 300 Hz - 12 kHz
   plus a small presence lift - while the analysers keep measuring the real mix.

   In the fullscreen FFT, `OPTIONS → Experimental → Genres` adds a GENRE button
   in the right rail under FULL: it shows the current profile and opens the
   list (`Off` plus the profiles; the six metal profiles live under `METAL`).
   Selecting a profile draws the amber sleeve - the p10-p90 corridor and its
   median - over
   20 Hz - 20 kHz. Its shape is the calibrated genre profile, smoothed over
   ~1/3 octave and never narrower than 4.5 dB, so it stays a continuous band.
   Its level sits on the loaded REF track (otherwise on a slow average of the
   live curve), so it is compared with the material instead of floating at an
   arbitrary level; `OPTIONS → Experimental → Sleeve on REF` turns that anchoring
   off. The dashed spectrum of the loaded REF file is opt-in as well
   (`OPTIONS → Display → REF curve`, off by default). Right-click in the plot
   or `Sleeve settings...` in the genre menu opens `GENRE SLEEVE`: sleeve
   on/off, corridor and median separately, `RANGE` shift, `SLOPE` tilt around
   1 kHz, and reset. The button and the sleeve exist only in the fullscreen
   FFT, and only in PRO; leaving fullscreen keeps the selection. In Lite the
   button is hidden - GENRES is a PRO feature. With the REF curve shown, a small legend in the plot's top-right
   corner names LIVE / GENRE / REF. The `SNAP` button in the right rail cycles
   the snapshot slots A-D.

   The `OPTIONS` button opens a menu with `FFT`, `Display`, `Target curve`,
   `Export` and `Experimental` submenus: window size 2048–16384, window function
   (Hann / Blackman-Harris / Flat-top), smoothing speed (Fast / Medium /
   Slow), tilt +3 or +4.5 dB/oct, 1/1, 1/3 or 1/6 octave smoothing, FFT overlap
   2x/4x. The three strongest peaks are labelled
   automatically; turn them off with Peak markers. The same menu has the
   difference shading with a selectable second curve (next snapshot, REF FILE or
   live), the M/S side curve and PNG export of the whole view. `Export -> Track
   report (PDF)` analyses a file offline and writes a one-page card: integrated
   LUFS, LRA, PLR, true peak, the short-term timeline against the target with
   every passage above it, the average spectrum, and the longest excursions.
   Dropping a file onto the window offers the same choice: reference or report. Curve presets:
   `Save current curve` stores the averaged spectrum as a named target curve
   (globally, in `~/.config/LudensScope/curve-presets.json`), `Load curve` draws
   it as an amber dashed line with a TARGET chip, `Delete curve` removes it. The
   selected target curve is stored in the project.
3. LOUDNESS: momentary (400 ms), short-term (3 s), integrated (gated at
   −70 LUFS / −10 LU). Click `TGT` in the header to choose a target
   (Spotify −14, Apple Music −16, YouTube/Tidal −14, Podcast −16, EBU R128 −23,
   Club −9, or a custom −18); a mark appears on the integrated bar with the
   deviation in LU below it. The readout on the right shows the gain the
   platform applies and the true peak after it, flagged when that peak is
   above −1 dBTP. The last 60 seconds are drawn as three lines - momentary (M),
   short-term (S, filled) and integrated (I) - together with the target line;
   hover the plot for the exact readings at that point.
4. TRUE PEAK — 4x oversampling, dBTP. Red above −1 dBTP. LRA — loudness range
   (EBU 3342), PLR — peak-to-loudness, CLIP — the number of samples ≥ 0 dBFS
   plus intersample overs.
5. STEREO IMAGE — goniometer with a trail. `OPTIONS -> Display -> Stereo field
   by band` (PRO) draws a strip under the spectrum: its height is the side/mid
   ratio per band (the bottom is mono, the 0 dB line means the band is as wide
   as it is mono) and the outline colour is correlation — red where a band goes
   anti-phase, amber near decorrelated, cyan when mono-compatible. Hovering the
   spectrum shows the correlation and side/mid of the band under the cursor.
   OSCILLOSCOPE — 3.2 s rolling window at whatever sample rate the project
   runs at, the newest audio at the right edge, and a zero-crossing nudge at the
   start so the waveform does not crawl. Mouse wheel over the scope changes the
   time window, Shift+wheel the vertical gain, double-click resets.
6. FFT snapshots: press `SNAP` in the right rail to cycle the slots A-D;
   `CAPTURE` stores the averaged spectrum in the selected slot. Filled slots are drawn as
   coloured dashed lines; the inspector shows the level and the delta to the
   selected slot.

   Reference: `REF FILE` loads wav/aiff/flac (or drop a file onto the plugin
   window). The averaged curve is drawn as a light dashed line with a faint
   p10-p90 band; a full-width reference strip at the bottom holds the
   waveform, the loop
   region (drag the wave to select, drag its edges separately, double-click
   for the whole file), the playhead, `PLAY`/`STOP`/`LOOP`/`MATCH`/`MIRROR`,
   time, name and LUFS. There are **four reference slots A–D** with a switch
   next to the strip; each keeps its own file, curve, LUFS and loop. `PLAY`
   runs continuously until `STOP`: at the end it wraps to the beginning, or
   to the selected loop region. `ORIG / REF` is a separate switch and says
   what is heard and analysed: `ORIG` feeds the sound and every indicator from
   the DAW, `REF` from the reference player. Switching to ORIG mutes the
   reference but does not stop its transport; switching back to REF makes it
   audible again. `MATCH` continuously level-matches the reference to the
   mix's integrated LUFS and moves the drawn curve with it, so the shapes line
   up; with `MATCH` off the curve sits at the reference's own level. `MIRROR`
   makes the reference follow the DAW transport. `PLAY` toggles play/pause;
   `STOP` stops and keeps the position. Selecting `REF` does not start
   playback - `PLAY` is the manual start and `MIRROR` is the only automatic
   one; `PLAY`, `PAUSE` and `STOP` leave `MIRROR`. Until the reference runs,
   the strip shows `REF READY - PRESS PLAY` (or `MIRROR - START DAW`) and the
   meters stay on the dry signal. `LOOP` turns the waveform into a loop-region
   selector: with a region selected that region loops, with no region the whole
   file loops; turning `LOOP` off clears the region. The path, curve, LUFS and
   loop are stored in the project; on project open the file is reloaded, and
   if it is missing the curve remains for comparison. A reference is capped at
   10 minutes and at 256 MiB per slot (768 MiB across the four), whichever comes
   first; a longer file is truncated and a dialog says so.

   `FREEZE` stops the frame; `RESET` clears peaks, loudness, the selected
   snapshot and the counters. In `REF` mode it also clears the loaded reference
   file and its active slot; in `ORIG` the reference stays. `UNDO` restores the
   meters, integrated loudness, LRA, snapshot and counters from before the last
   reset, but not a reference file cleared by RESET. `OPTIONS → Export` also exports snapshots to CSV (bin, frequency,
   levels A–D).

   The project state stores the snapshots, all FFT settings, the view (guide
   genre and visibility, M/S curve, per-band stereo field, peak markers,
   difference shading, LUFS target, SPAN range, waterfall speed, scope
   window/gain, target curve) and the
   reference metadata.

Hotkeys: `A` — STOP reference, `F` — freeze, `E` — fullscreen FFT, `Esc` — clear the band solo or leave the fullscreen FFT.
Guides: `Shift`/`Alt` + click on a zone toggles band solo; a plain click on
the graph never filters the host output. Space is not intercepted — it belongs
to the host transport. The plugin also
works on mono tracks (mono/mono bus): loudness and metering use one channel;
duplication is only for the spectrum/vector analysis.

The `THEME` button in the top-right switches seven interface palettes:
**Blue** (current), **Dark**, **Light**, **Magenta**, **Green**, **Red**,
**Orange**. The choice is global: it is stored in LudensScope's settings and
applied to every open instance; the light theme re-tints the
logo and curves automatically, and the waterfall follows the palette. The
right-rail buttons, `THEME`, ORIG/REF and the transport scale with the
window (about 0.9–1.35×). The `THEME` menu also offers **UI scale**:
Auto / 100% / 125% / 150%, scaling fonts, controls and the window.

True peak uses an approximate detector (12-tap windowed sinc); expect a
fraction of a dB of difference from the BS.1770-4 Annex 2 reference filter.

### Gain staging and VU

`OPTIONS → Display → Gain staging` shows horizontal reference lines in the spectrum and
oscilloscope: 0 dBFS, -6, -12 and 0 VU; the 0 VU line is highlighted. The
calibration switches between **0 VU = -18 dBFS (EBU)** and **-20 dBFS
(SMPTE)**. The bottom row carries an 80s cassette-deck style stereo VU: two
separate L/R needle indicators in a rectangular window; needles rest left.

The REF curve shows the power average plus a **p10-p90** band (the
reference's variation over time); `OPTIONS → Experimental → Suggested EQ → REF file` lists up to
four broad `CUT/BOOST` hints from the difference of the average spectra
(read-only, no processing). `Suggested EQ → Genre corridor` compares each octave band
with the selected genre's p10-p90 corridor, anchored to the mix over
100 Hz - 10 kHz, so no reference file is needed; a band inside the corridor
gets no hint, and one outside gets a cut/boost to the nearest edge rather
than all the way to the median.

The 0 VU point and scale follow IEC 60268-17 / ANSI C16.5: 0 VU = +4 dBu =
1.228 V RMS at 1 kHz, -20..+3 VU scale. The pointer deflection is proportional
to the **voltage**, so the scale is non-linear: 0 VU sits at ~68.5% of the arc
and the 0..+3 zone is red. Ballistics are second-order in the voltage domain,
critically damped (zeta = 1.0, omega_n ~13.3 rad/s): ~500 ms to 99% of a step,
slower than the standard 300 ms and without overshoot. Input smoothing is
40/80/150 ms (`OPTIONS -> VU input smoothing`, 80 ms by default). In the digital
domain 0 VU is the alignment level -18 dBFS (EBU R68) or -20 dBFS (SMPTE RP 155);
the VU reads average loudness, not peaks - use TRUE PEAK for peaks.

## Install from a release

- Linux: `sudo apt install ./LudensScope-linux.deb` (or `LudensScope-linux-arm64.deb`
  on Raspberry Pi 5 and other arm64 machines) — VST3 to `/usr/lib/vst3`,
  CLAP to `/usr/lib/clap`, standalone app in the menu (`ludensscope`).
- macOS: `LudensScope-macos.pkg` — VST3/AU/CLAP to `/Library/Audio/Plug-Ins`,
  AAX to `/Library/Application Support/Avid/Audio/Plug-Ins`, the app to `/Applications`.
- Windows: `LudensScope-windows.exe` — VST3 to `Common Files\VST3`, CLAP to
  `Common Files\CLAP`, AAX to `Common Files\Avid\Audio\Plug-Ins`, the standalone
  app to `Program Files\LudensScope`.
- [Komi Store](https://komistore.app/) picks the release up from the installable
  assets (`.deb` / `.pkg` / `.exe`) automatically.

AAX is built for macOS and Windows but ships **unsigned by PACE**: Pro Tools
only loads a signed AAX (Avid Developer/PACE required). CLAP is an open format
(MIT clap-juce-extensions wrapper); the standalone is a regular app with the
same interface.

## System audio (standalone, macOS)

The standalone app can meter what the computer itself plays - a browser, a
player, Spotify - so a reference track can be analysed without a DAW, without
BlackHole or any other virtual audio device. Enable it in
`OPTIONS -> System audio`.

On macOS 14.2 and newer the capture is a Core Audio process tap. The app asks
for the "System Audio Recording" permission itself; grant it under
System Settings -> Privacy & Security -> System Audio Recording Only and press
`Try again`. The tap never needs the Screen Recording permission and does not
silence the audio you are listening to.

macOS 13 falls back to ScreenCaptureKit, which needs "Screen & System Audio
Recording" and a restart of the app after the grant. The app then closes its own
audio device (the capture thread drives the analysis instead).

The tap reads the mix before the output device volume, so the player's own
volume is part of the reading while the Mac's volume slider is not: the numbers
describe the material, not how loud the speakers happen to be. Other platforms
have no equivalent backend yet; on Linux a PipeWire or JACK monitor source does
the same job as a regular device.

## Updates

The plugin checks GitHub once a day at startup. If a newer release exists, a
small non-modal banner appears in the plugin: the version, up to four short
bullets from the release notes (the tastiest ones should be first) and a
direct installer link for the current OS (`macOS` .pkg, `Windows` .exe,
`Linux` .deb). `Download` opens that asset URL, `Release notes` opens the tag,
`Later` dismisses the banner for that version. The menu item
(`FFT` → `Update to x.y.z...`) and the button tooltip also show the update.
The check can still be ignored entirely; nothing replaces the loaded binary.

`FFT` → `Check for updates...` asks explicitly and queries the latest GitHub release. If a newer
version exists, the plugin downloads the installer for the current OS to
`~/Downloads`, verifies its SHA-256 against `SHA256SUMS.txt` from the same
release and reveals the folder. The plugin never replaces its own loaded binary:
quit the DAW and run the downloaded installer.

Releases are built by `.github/workflows/release.yml` from a `vX.Y.Z` tag. The
release page text comes from `scripts/release-notes.py`, which takes the matching
section of `CHANGELOG.md` and appends the download table and links — write the
changelog entry before tagging:
Linux — `.deb`, macOS — `.pkg` (VST3 + AU), Windows — `.exe`, plus
`SHA256SUMS.txt`. There are no zip assets. The build version comes from
`-DLUDENSCOPE_VERSION`, so the tag and the version must match. The update check
only makes a network request when you ask for it. The licence lives outside the
project and survives updates, so a Lite user who unlocked PRO stays PRO. The
binaries are unsigned and not notarised — on macOS you may need to clear the
quarantine flag.

## macOS + Cubase / Logic

VST3 works in Cubase, AU in Logic and GarageBand; both are built for Intel and
Apple Silicon. The plugin must be built **on macOS** — cross-compiling from
Linux is not supported. The sources are platform-independent (plain C++ + JUCE);
there is no Linux-specific code.

```bash
xcode-select --install   # if the Command Line Tools are missing

# everything: configure + build + ad-hoc signing + install
./scripts/build-macos.sh
```

Manually:

```bash
# build only, leaving the plug-ins in the build tree (no admin rights needed)
cmake --preset macos-local
cmake --build --preset macos-local -j$(sysctl -n hw.ncpu)

# or build and install into the system plug-in folders
cmake --preset macos-universal
cmake --build --preset macos-universal -j$(sysctl -n hw.ncpu)

# local ad-hoc signature (required on arm64)
codesign --force --deep --sign - \
  build/LudensScope_artefacts/Release/VST3/LudensScope.vst3
codesign --force --deep --sign - \
  build/LudensScope_artefacts/Release/AU/LudensScope.component
```

`COPY_PLUGIN_AFTER_BUILD` installs the VST3 into
`~/Library/Audio/Plug-Ins/VST3/` and the AU into
`~/Library/Audio/Plug-Ins/Components/` (system-wide:
`/Library/Audio/Plug-Ins/...`).

In Cubase: `Studio → VST Plug-in Manager → Rescan`, or just restart Cubase. The
plugin appears under `Analyzer`. For Logic/GarageBand restart the app; check the
AU with `auval -v aufx LDSC LDNS`.

Notes:

- The universal binary (`arm64;x86_64`) is needed for both Apple Silicon and
  Intel.
- For distribution to other people use a Developer ID + notarisation. Ad-hoc
  signing is enough for personal use.
- VST3 and AUv2 are built; AAX and AUv3 (App Extension) are not.
- CI builds and tests the macOS plug-in on pull requests; release tags build and package it, but the release workflow does not run the tests. Day-to-day use is on macOS Sequoia with Cubase 16.

## Limitations

- Stereo only (2 in / 2 out), VST3 and AUv2 formats.
- No general plugin presets; target curves are global presets.
- AAX and AUv3 are not built.
- Updates only work through a published GitHub Release; there is no automatic
  installation because the host keeps the binary loaded until the DAW restarts.

## PRO licence

Holiday offer: PRO is a one-time EUR 19 (was EUR 29) PayPal purchase.
After payment email alek.ludens@gmail.com with the receipt and you will receive
a licence key. The licence is offline and includes 1.x updates. Keys issued
from 1.0.4 onward activate on up to 2 machines; earlier keys stay unrestricted.

[Buy PRO - EUR 19 (was EUR 29)](https://www.paypal.com/ncp/payment/9LQYYZMR7TW7G)

Existing 0.4.x users get PRO for free: the plugin grandfathered the old config
directory automatically, or email for a key.

## Support the project

If LudensScope saves you time, you can support development via PayPal:

[![Donate](https://img.shields.io/badge/Donate-PayPal-00457C?logo=paypal&logoColor=white)](https://www.paypal.com/donate/?business=0eskimo0%40gmail.com&item_name=LudensScope&currency_code=USD)

PayPal: [Donate](https://www.paypal.com/donate/?business=0eskimo0%40gmail.com&item_name=LudensScope&currency_code=USD)

## License

LudensScope is proprietary software. The source code is published for
transparency, review and backup only; no licence to use, modify or
redistribute it is granted. See [LICENSE](LICENSE) and
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
