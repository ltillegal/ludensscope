# Changelog

## 1.3.32

- Track report: a second click while a report was still being analysed no
  longer starts a second export, and a decoding failure is reported instead of
  killing the app.
- The standalone app has an icon: the theatre mask on a dark teal tile, as a
  full 16-1024 px `.icns` for macOS (the previous build had an empty
  `CFBundleIconFile`, so Finder, the Dock and the bundle showed the generic
  icon), a multi-size `.ico` for Windows through `ICON_BIG`, and a real icon
  for the Linux desktop entry instead of the white-on-transparent logo.
- Everything else is unchanged from 1.3.31.

## 1.3.31

- System audio capture in the standalone now works on current macOS. On
  macOS 14.2 and newer it uses a Core Audio process tap: the app asks for the
  "System Audio Recording" permission itself (System Settings -> Privacy &
  Security -> System Audio Recording Only), never needs Screen Recording, and
  needs no BlackHole or other loopback device. macOS 13 falls back to
  ScreenCaptureKit.
- The menu no longer hides behind `CGPreflightScreenCaptureAccess`, which
  cannot see the audio-only grant, so the item no longer refused to start with
  the permission switched on; the prompt is shown only when the OS really
  refuses. The tap is resampled to the analysed rate, so the spectrum scale
  stays correct at 44.1/48/96 kHz.
- The level is read before the output device volume: the player's own volume is
  part of the reading, the Mac's volume slider is not.

## 1.3.30

- A loaded reference no longer disappears when the editor restores persisted
  UI state, or when an older/empty project state arrives without a reference.
- If a reference file is temporarily unavailable, its slot keeps the path and
  curve instead of unloading the reference; the audio is re-read when possible.
- A sample-rate change drops the audio cache of every reference slot, not just
  the active one, so switching slots reloads them at the new rate. The first
  real host rate also reloads a reference prepared with the 48 kHz fallback.
- Everything else is unchanged from 1.3.28.


## 1.3.28

- `RESET` now clears the loaded reference file and its active slot when the
  source is `REF`. In `ORIG` the reference stays loaded as before.
- The cleared state is written to the standalone UI state file, so the
  reference does not come back after restarting the plugin.
- Everything else is unchanged from 1.3.27.


## 1.3.27

- Reference playback now runs continuously until `STOP`. At the end of the
  file it wraps to the start, or to the selected loop region.
- Switching to `ORIG` only mutes the reference; its transport keeps running.
  Switching back to `REF` makes it audible again without restarting the file.
- `LOOP` now selects the loop region. With no region selected the whole file
  loops; leaving `LOOP` clears the region back to the whole file.
- `RESET` still keeps the loaded reference, its curve and its slot.
- Everything else is unchanged from 1.3.26.


## 1.3.26

- Selecting `REF` now shows an explicit `REF READY - PRESS PLAY` badge while
  the reference player is stopped (or `MIRROR - START DAW` in MIRROR). The
  meters stay on the dry signal until the reference actually runs; the UI no
  longer implies that the source switch alone re-routes analysis.
- `OPTIONS -> Display -> Reference in fullscreen` is now saved in the project
  (state v19). Older projects load with the previous default, `on`.
- A stale MATCH reference gain is cleared when the active reference slot is
  empty, invalid or has no cached audio.
- Auto UI scale uses the same 1060x660 base as the resize limits and the
  explicit scale presets.
- Updated the stale REF-monitor comment in the processor.
- Everything else is unchanged from 1.3.25.


## 1.3.25

- A project saved with `MIRROR` on now makes the reference audible as soon as
  the DAW transport rolls, without having to toggle `MIRROR` again after the
  project opens.
- Everything else is unchanged from 1.3.24.


## 1.3.24

- The reference strip's `REF-MIX` A/B button is now `STOP`. It stops the
  reference player and keeps the position; `PLAY` resumes from there.
- `PLAY` is a play/pause toggle. Selecting the `REF` source no longer starts
  playback by itself. `PLAY` is the manual start; only `MIRROR` starts the
  reference automatically, following the DAW transport.
- Enabling `MIRROR` clears manual playback and makes the reference audible
  with the host transport. `PLAY`, `PAUSE` and `STOP` leave `MIRROR`, so the
  host cannot override a manual pause.
- Hotkey `A` now stops the reference.
- Everything else is unchanged from 1.3.23.


## 1.3.23

- The macOS installer now clears older copies before installing. System-level
  VST3/AU/CLAP bundles in `/Library/Audio/Plug-Ins` are moved to
  `/Library/Application Support/LudensScope/removed-old-plugins/<date>/`, and
  older per-user copies in `~/Library/Audio/Plug-Ins` are moved to
  `~/Library/Application Support/LudensScope/removed-old-plugins/<date>/`.
  A stale copy in the user folder can no longer shadow the new system install.
- The version is visible in the header (`STEREO ANALYZER v1.3.23`) so it is
  obvious which binary the DAW has loaded.
- Everything else is unchanged from 1.3.22.


## 1.3.22

- `SNAP` replaces the `MONO` button in the right rail. Each press cycles the
  snapshot slot A -> B -> C -> D, and the button shows four small A-D
  indicators: the selected slot is filled, captured slots are tinted.
- `CAPTURE` still stores the averaged spectrum in the selected slot, and its
  tooltip now names that slot. The `SNAP A B C D` letters in the spectrum
  header stay as a direct slot selector.
- Mono-sum metering no longer has a dedicated button.
- Everything else is unchanged from 1.3.21: the update banner, the RESET fix
  that keeps the REF file, and the rest of the 1.3 line.


## 1.3.21

- The startup update banner now joins wrapped release-note lines, so all four
  highlights are complete sentences instead of the first line of each bullet.
- Linux updates pick the exact installer: `linux.deb` on x86_64 and
  `linux-arm64.deb` on ARM64. The old loose match could select the wrong one.
- Everything else is unchanged from 1.3.20: the update banner, the RESET fix
  that keeps the REF file, and the rest of the 1.3 line.


## 1.3.20

- The plugin now shows a startup update banner when a newer release exists:
  up to four highlights from the release notes and a direct installer link
  for macOS, Windows or Linux.
- `Later` dismisses the banner for that version; the daily check keeps the
  menu item and the FFT tooltip current.
- `RESET` no longer unloads the reference: peaks, loudness, the selected
  snapshot and the counters are cleared, while the REF file, its curve and
  its slot stay.
- The reset undo no longer copies the whole reference buffer.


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
