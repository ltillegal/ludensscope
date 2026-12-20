# Changelog

## 1.5.0

- Metal profiles were recalibrated from a lossless corpus: HEAVY n=2 -> 144,
  DEATH 10 -> 205, DOOM 15 -> 74, CORE 8 -> 46, BLACK 8 -> 73, NOISE 6 -> 95,
  PROG 17 -> 18 (King Crimson added). Vinyl rips from the same drop are kept
  in the same profiles rather than split out: per subgenre there were only
  one or two records, too few for a corridor of their own.
- Reference loop markers and saved positions now convert with the reference
  file's own sample rate, so changing the device rate mid-session (or reloading
  the project on another device) keeps the loop where it was set.
- UI snapshot previews are written to the system temp directory instead of the
  tracked `docs/` tree; set `LUDENSCOPE_SNAPSHOT_DIR=docs` to regenerate the
  documentation images.
- Track report: a second click while a report was still being analysed no
  longer starts a second export, and a decoding failure is reported instead of
  killing the app. Releases now also refuse to publish unless the test suite
  passes.
- The standalone has an app icon at last: the theatre mask on a dark teal tile,
  shipped as a full 16-1024 px `.icns` for macOS, a multi-size `.ico` for
  Windows and the Linux desktop icon. The previous build had an empty
  `CFBundleIconFile`, so Finder, the Dock and the `LudensScope.app` bundle all
  showed the generic application icon.

- System audio capture on macOS moved to a Core Audio process tap (14.2+): the
  standalone meters what the Mac plays with only the "System Audio Recording"
  permission, never Screen Recording, and no BlackHole or other loopback
  device. The app asks for the grant itself, so a missing permission no longer
  hides behind `CGPreflightScreenCaptureAccess` (which cannot see the
  audio-only grant on macOS 26). macOS 13 keeps the ScreenCaptureKit backend.

- Startup update banner with the new version, up to four release-note
  highlights and a direct installer link for the current OS. `Later` dismisses
  it for that version.
- Update notes join wrapped Markdown lines; Linux updates pick the exact
  `linux.deb` / `linux-arm64.deb` asset.
- `GENRES` is a fullscreen-FFT experiment (`OPTIONS -> Experimental ->
  Genres`): a button under FULL cycles the 25 profiles and the name
  opens the list. The sleeve (p10-p90 corridor plus its median) runs from
  20 Hz to 20 kHz, keeps the genre's shape and sits on the loaded REF track
  (or on a slow average of the live curve when no REF is loaded; `OPTIONS ->
  Experimental -> Sleeve on REF` turns that off). Profiles are band power, so they
  are converted to the display's per-bin domain (-3 dB/oct); without that the
  sleeve sat ~20 dB too flat between 100 Hz and 10 kHz. The band is smoothed
  over ~1/3 octave with a 4.5 dB minimum half-width and a brighter median, so
  it reads as one continuous target. The dashed REF spectrum is opt-in
  (`OPTIONS -> Display -> REF curve`, off by default). Right-click in the plot
  or `Sleeve settings...` in the genre menu opens `GENRE SLEEVE`: sleeve
  on/off, corridor and median separately, `RANGE` shift, `SLOPE` tilt around
  1 kHz and reset. `SNAP`
  replaced the rail `GENRES` button and cycles snapshot slots A-D with per-slot
  indicators.
- The guide sets were rebuilt against published frequency ranges instead of
  rounding: sub 20-60 Hz, bass 60-200, kick bottom 50-100 with roundness at
  100-250, snare body 150-250, voice intelligibility 2.5-5 kHz, bass
  fundamentals 41-294. The zones are now named for the band they are rather
  than for one instrument - a bass and a kick overlap by nature, so "SNARE
  250-500 Hz" was simply mislabelled - and the help page says where every cut
  point comes from.
- OPTIONS -> Display has an Average time switch (off, 1, 3, 5, 10 s): the
  spectrum is averaged over seconds instead of frames, the way iZotope's
  Tonal Balance Control does it, so individual notes stop defining the curve
  and the tonal balance does.
- The waterfall and the oscilloscope swapped places: the scope is now the
  resizable box under the spectrum (drag its divider), and the waterfall is a
  fixed strip in the bottom row. That row - VU, stereo image, waterfall - is the
  height of the reference panel, so the strip and the analysis band line up.
- Seven new genre profiles ship with this build: UK drill, drift phonk,
  hyperpop, slap house, speech, lo-fi and chillhop, so `GENRES` now cycles 25.
  They were calibrated from 253 lossless files - 32 drill, 35 phonk, 40
  hyperpop, 25 slap house, 74 spoken-word recordings, 33 lo-fi beats and 14
  chillhop instrumentals - measured with
  `LudensScopeAnalyze --spectrum`. Lossy files were refused on purpose: an
  mp3 320 reads 4-7 dB low in the top octave and would tilt the profile.
  `Tools/make_genre_header.py` now generates `GenreProfiles.h`, so the
  pipeline lives in the repo: zero mean over 100 Hz-10 kHz, p10/p90 corridor,
  30 third-octave bands upsampled onto the display 512 bins.
- Reference transport: `PLAY` is play/pause and runs continuously until
  `STOP`; `STOP` keeps the position. Switching to `ORIG` mutes the reference
  but keeps its transport running; `REF` makes it audible again. Selecting
  `REF` does not auto-play, and `MIRROR` is the only automatic transport (it
  follows the DAW playhead). `LOOP` selects a region; with no region the whole
  file loops, and leaving `LOOP` clears the region. Hotkey `A` stops the
  reference.
- `RESET` clears the loaded reference and its active slot in `REF` mode; in
  `ORIG` it keeps the reference. The cleared state is persisted.
- A loaded reference survives editor state restore and older/empty project
  state. Sample-rate changes clear the audio cache of every slot, so A-D are
  reloaded at the new rate; the first real host rate also refreshes a
  reference prepared with the 48 kHz fallback. If the file is temporarily
  unavailable, the slot keeps its path and curve.
- The macOS installer moves older VST3/AU/CLAP copies to dated backup folders
  before installing; the plugin version is visible in the header.
- `Suggested EQ` follows the REF file or genre corridor; `RESET` keeps the
  loaded reference. Project state is v23.

- OPTIONS is grouped by what it is now: `Experimental` holds the genre switch,
  `Sleeve on REF` and `Suggested EQ` (flattened into its two sources, REF file
  and Genre corridor); the old `Reference` submenu, which held only the
  target-curve presets, is named `Target curve`, and `Reference in fullscreen`
  sits next to `REF curve`.
- The M/S curve is drawn last, violet and 1.7 px with a `SIDE M/S` legend row,
  and breaks where there is no side signal instead of lying flat on the floor.
- The oscilloscope draws one symmetrical peak envelope from both channels -
  a solid body - instead of two washed-out min/max envelopes.
- The reference plays at the file's own sample rate: playback steps by
  fileRate/deviceRate with linear interpolation, loop markers, seek and MIRROR
  convert with the file rate too, and interpolation no longer reads past the
  loop end.
- A standalone window restored onto a display that no longer exists is
  re-centred on the primary display instead of opening off-screen.
- The packagers refuse a package whose VST3 `moduleinfo.json` version differs
  from the requested one, so a Standalone-only rebuild cannot ship an old
  VST3 next to a 1.5.0 app.
- The analyzer reads paths as UTF-8: an en dash or a curly apostrophe in a
  folder name no longer makes it report the file as missing.
- The genre menu grows a VINYL submenu for profiles labelled '<style> vinyl';
  no such profile ships yet because there were only one or two vinyl records
  per subgenre in the calibration drop.

## 1.3.11

- The tooltip over the spectrum no longer grows on every mouse move. The stereo
  readout (band correlation and side/mid level) was appended to the tooltip
  text, and JUCE keeps the height a tooltip was first shown with, so the extra
  line was cut in half at the bottom edge. The tooltip is static again and the
  readout is the fifth line of the inspector box next to the cursor.

## 1.3.10

- The spectrum's right edge behaves. The plot was painted with a 30 px right
  inset while the hit area used 24, so hovering, the frequency readout and
  Shift/Alt solo were 6 px off near 20 kHz; both use 24 now, which is also the
  width the dB labels are drawn in.
- Loading a project with MATCH off no longer keeps the reference gain the
  previous session left on the processor: the level match is cleared when the
  state is restored.
- The reference length limit is documented as it works: 10 minutes or 256 MiB
  per slot, whichever comes first - the analysis stops at either.
- `release.yml` serialises runs per tag, so a tag push and a manual run cannot
  publish two releases for the same version.

## 1.3.9

- The spectrum has its axes back. The dB and frequency labels were drawn inside
  the plot's rounded-corner clip, so everything outside the plot rectangle was
  cut off and the margins reserved for them stayed empty. The dB scale sits in a
  24 px gutter now (6 px narrower, so the plot gains that width) and the top and
  bottom labels are clamped inside the plot.
- The waterfall is all data: no title, no colour legend, the image takes the
  whole block and keeps only the panel's 8 px inset.
- The reference strip matches the rest of the interface: the waveform is a
  min/max envelope with a filled body and a stroke, drawn the way the
  oscilloscope draws its trace and at 1024 columns instead of 256; the play,
  LOOP, MIX, MATCH, MIRROR and REF FILE controls use the rail buttons' corner
  radius instead of being pills; and the block keeps the same slim inset.
- MATCH moves the drawn reference curve and its p10-p90 band by the same LUFS
  difference it already applied to playback: with MATCH the curve sits on the
  ORIG loudness, without it on the reference's own level.
- The stored reference curve uses the REF button's accent colour, so it follows
  the theme with it.
- PRO keeps the reference strip under the fullscreen FFT; the new
  `OPTIONS -> Display -> Reference in fullscreen` toggle turns that off.
- Panels no longer cache themselves as images, and each panel fills its own
  rounded corners, so the corners stop showing leftover pixels from the window
  buffer after a display change.
- The guide-zone sets are congruent now. Hip-Hop left 3-5 kHz uncovered, R&B
  left 4-6 kHz and had two internal overlaps, Lo-Fi overlapped its own kick/bass
  and mid/vocal bands and stopped at 16 kHz, Jazz overlapped its low/bass and
  piano/horn bands, Metal was an exact copy of Rock, and five sets started above
  20 Hz. Every set is a contiguous 20 Hz - 20 kHz partition and Metal has its own
  guitar/vocal split. Switching sets drops an active band solo, which used to
  keep filtering the output to a range from the previous set.
- CI: a push to main builds Linux and Windows only (macOS is billed x10 and runs
  on pull requests and releases), and both workflows cache the compiler.

## 1.3.8

- The waterfall's "older ↑ 12.0 s" label no longer renders as "â†‘". The arrow is
  UTF-8 and the literal went through the Latin-1 string constructor; it is built
  through `fromUTF8` now, which is the same fix any other non-ASCII label needs.
- The fullscreen FFT toggle moved out of the corner of the spectrum plot into the
  button rail (`FULL`). In the corner it read as part of the waterfall, sat on
  top of the FFT and took the plot's corner; `E`, `Esc` and
  `OPTIONS → Display → Fullscreen FFT` still do the same thing.
- The oscilloscope's window length is a labelled badge — `WINDOW 3.20 s` — that
  appears only while the pointer is over the scope, instead of a bare "3.20 s"
  floating over the waveform with no explanation.

## 1.3.7

- Linux now ships an arm64 package next to x86_64: `LudensScope-linux-arm64.deb`
  runs on a Raspberry Pi 5, ARM desktops and ARM servers, with the same VST3,
  CLAP and standalone build. Both .deb files come from
  `scripts/package-linux.sh`, which takes the Debian Architecture field from the
  machine that built it — the old step always wrote `amd64`, so a package built
  on arm64 would have been refused as "wrong architecture".
- The Linux packages are built on Ubuntu 22.04 instead of 24.04, lowering the
  glibc floor to 2.35: the .deb now installs on Debian 12, Raspberry Pi OS and
  Ubuntu 22.04, not only on 24.04 and newer.

## 1.3.6

- A truncated or half-written project is rejected before anything is restored.
  JUCE streams hand back zeros past the end, so a partial state used to load the
  snapshots it could read and quietly fill the rest with defaults. The whole
  layout is now validated first, the processor is left untouched on a mismatch,
  and the rejection is logged once for support.
- Downloading an update no longer deletes the working installer before the new
  one is in place, and the update check honours its timeout on Linux as well.
- PDF reports always format numbers with the classic locale, so a decimal comma
  from the system locale can no longer end up inside the page content.
- System audio callbacks are shut down safely: the capture queue is drained when
  capture stops, and a callback that was already queued finds an inactive state
  instead of reaching into a closed editor.
- The UI snapshot test feeds every possible truncation of a project state and
  checks that the processor stays byte-identical to a pristine one.

## 1.3.5

- The fullscreen FFT button is actually visible now. It was a 1 px square at
  26% alpha, and worse, the plot's clip region stayed alive to the end of
  `paint()`, so the corner it lived in was clipped away: nothing was drawn at
  all. It is a proper button in the corner of the spectrum panel (plate, border,
  four brackets), it turns accent-filled while the FFT fills the window, and the
  same toggle is in `OPTIONS -> Display -> Fullscreen FFT` and on `E`.
- The oscilloscope shows the time window it promises. The trigger searched for a
  zero crossing anywhere in the first half of the buffer and then drew from
  there, so the visible span was often half the labelled one (3.2 s on the
  label, ~1.6 s on screen). The window now ends at the newest sample and the
  trigger only nudges the start back to a crossing.
- The oscilloscope capture is 3.2 s at the running sample rate instead of 158400
  fixed samples, which is 3.3 s at 48 kHz but only 1.65 s at 96 kHz and 0.8 s at
  192 kHz. Zooming with the wheel still works and is remembered.

## 1.3.4

- Fixed the macOS installer failing at the last step with "could not move
  LudensScope.aaxplugin to Applications". Bundles in a component package are
  relocatable by default: the Installer matched the AAX bundle identifier to the
  already installed app and tried to put the plug-in next to it. The package is
  now built with a component list that pins every bundle to its payload path, so
  an upgrade always writes the same files to the same places.

## 1.3.3

- The reference strip now ends with the same gutter as every other panel: it
  ran straight into the ORIG/REF column, while the scope row above it kept its
  gap. Same layout code, one missing `removeFromRight (gap)`.

## 1.3.2

- System audio no longer greets you with a raw macOS error. Until the
  permission is granted the menu item reads "needs macOS permission...", and
  clicking it opens a dialog that explains what to switch on, with a button
  that goes straight to Privacy & Security. The backend checks the permission
  before touching ScreenCaptureKit, so a refusal never surfaces as the system's
  own "the user declined..." text.

## 1.3.1

- Menus and tooltips now use the same rounded corners as the rest of the
  interface. They were drawn by JUCE's defaults, so every popup (OPTIONS,
  GUIDES, THEME, REF and the submenus) was a plain rectangle, and the
  highlighted row was a square block. The highlight is a pill inside the menu,
  which also keeps the first and last rows clear of the rounded corners.
- The correlation bar's fill is clipped to its rounded track; before, a value
  near the ends painted square corners inside a pill.

## 1.3.0

- The standalone app can analyse the computer's own audio output: a browser, a
  player, a streaming service, without a DAW in between. `OPTIONS -> System
  audio` closes the app's audio device and captures through ScreenCaptureKit
  instead, using the normal metering path, so every meter and the reference
  workflow behave as usual. macOS 13 or newer; macOS asks for the
  "Screen & System Audio Recording" permission the first time.
- Windows and Linux keep their previous behaviour for now: the menu item is
  disabled and says what is missing.

## 1.2.0

- Added a track report: drop an audio file onto the window (or
  `OPTIONS -> Export -> Track report`) and the whole file is analysed offline
  and saved as a one-page PDF - integrated LUFS, LRA, PLR, true peak, the
  short-term loudness timeline against the target with every passage above it,
  the average spectrum with the band balance, and a table of the longest
  excursions. Rendered as vector PDF, no external libraries.
- Added a per-band stereo field under the spectrum (PRO, `OPTIONS -> Display ->
  Stereo field by band`). The strip height is side/mid energy in dB, so the
  bottom is mono and the 0 dB line means the band is as wide as it is mono; the
  outline colour is correlation, from red on anti-phase bands to cyan on
  mono-compatible ones. Hovering the spectrum reports correlation and side/mid
  for the band under the cursor. Project state is version 18.

## 1.1.0

- Added a transparent fullscreen FFT toggle in the spectrum corner. The FFT fills the plugin window while the right button rail stays available, and the same corner or `Escape` restores the normal layout.
- The toggle uses a square outline cue in both states.

## 1.0.11

- Clarified the gain-staging menu item as `Reference lines`.
- Split UI snapshot generation: the layout QA image is written as `qa-lite-layout.png`, while the website Lite preview is generated separately as `ui-preview-lite.png` from a clean, locked-out processor state.

## 1.0.10

- Low-frequency spectrum bins are averaged with a log-spaced taper below 500 Hz, so the curve reads as a line instead of a staircase where several display bins collapse onto one FFT bin.
- The waterfall softens its rows with a 3-tap horizontal blur and blends each row with the previous one, removing the hard block edges between log bins.
