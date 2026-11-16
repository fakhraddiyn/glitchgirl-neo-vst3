# GlitchGirl NEO — VST3 (now with Neo X)

A 64-bit VST3 / AU rebuild of **GlitchGirl NEO**, originally released by Darkware
for the KVR Christmas giveaway in 2005 as a 32-bit SynthEdit VST2 plugin.

Built with JUCE. Compiles to VST3 (Windows, macOS, Linux), AU (macOS) and a
standalone app.

---

## Why this is a rebuild and not a port

The original `.se1` SynthEdit project file no longer exists — only the compiled
`GLITCHGIRL-NEO.DLL` and its `.dat` payload. A compiled SynthEdit plugin can't be
converted back into a project, so there was no "re-export as VST3" path available.

On top of that, the original patch depended on four third-party SynthEdit modules,
all 32-bit only:

| Module | Role | Author |
|---|---|---|
| `LP-BitCrush.sep` v1.1 | bit-crush / downsample | L. Putnam (UCSB) |
| `LP_Clock.sep` v1.3 | glitch timing clock | L. Putnam (UCSB) |
| `EVM LFO.sem` | glitch-character LFO | Etric Van Mayer |
| `Scope2.sem` | scope display | Jeff McClintock (SynthEdit's author) |

64-bit SynthEdit requires 64-bit modules, and these were never rebuilt. So even
the SynthEdit route would have meant recreating their behaviour from scratch.

**What is faithfully recovered** (read directly out of the original `.dat`):
the plugin identity, all 20 control names, the control groupings, and the
original preset names.

**What is reconstructed**: the DSP itself. The original patch wiring wasn't
recoverable — only its module list and control names. The signal flow below is
built to match what those controls say they do, as documented in Darkware's own
2005 control-map image.

---

## Signal flow

```
input
  ├─ delay network (per channel, independent L/R)
  │    ├─ LARGE  tap ~375 ms   <- "L/R LARGE GLITCH LEVEL"  (level + feedback)
  │    ├─ MID    tap ~92 ms    <- "L/R MID GLITCH LEVEL"
  │    └─ MICRO  tap ~7 ms     <- "L/R MICRO GLITCH LEVEL"  (wobbled by form B)
  │
  ├─ dice / slice engine, clocked, independent L/R
  │    ├─ DICE  -> gates holes in the audio      <- "L/R DICE POINT"
  │    └─ SLICE -> captures and repeats a slice  <- "L/R SLICE POINT"
  │
  ├─ bit crush + downsample, depth driven by glitch form A
  ├─ random stereo clicks                        <- "RANDOM STEREO CLICKS ON/OFF"
  ├─ wet/dry mix                                 <- "WET/DRY MIX"
  └─ volume / mute                               <- "OVERALL VOLUME", "MUTE VOLUME"
```

Two **glitch form** oscillators drive the character:

- **Form A** modulates the crush depth — this is "what kind of glitch".
- **Form B** modulates event density (the clock rate) and the micro-delay wobble.
- **A & B OFFSET** phase-shifts B against A, which de-correlates the two layers.

Forms available: `SWEEP`, `POP`, `RANDOM`, `STAIR`, `PULSE`, `CHAOS` — covering
the original's "sweeping, popping, random... whatever you want".

`INSTANT BYPASS` returns the dry signal bit-for-bit, so it's a true A/B.

---

## New in the 2026 rebuild

Everything above is a reconstruction of the 2005 behaviour. These are additions:

- **Tempo sync** — the glitch clock locks to host BPM at 1/1 through 1/32,
  including triplets. The 2005 build free-ran, which is the single biggest gap
  against current glitch plugins. Switch it off to get the original drift.
- **MIDI triggering** — play the glitches instead of leaving them to chance.
  Any octave: **C** fires a dice hit, **D** fires a slice, **E** holds freeze
  for as long as the note is held.
- **Freeze / hold** — latches the current buffer into a stutter loop. Available
  as a button and over MIDI.
- **Preset bank** — the original 2005 preset names, restored as working
  presets. Slot 0 (`GLITCHGIRL DEFAULT`) deliberately matches the plugin's boot
  state, because hosts skip "select program 0" when already on 0; every other
  preset resets all parameters before applying, so none inherit leftovers.

### GlitchGirl Neo X (eXtended)

Neo X is a **clean break** from v1.0.0: new plugin ID and product name
(`GlitchGirl Neo X`), so it installs **beside** the original instead of
replacing it. Existing v1.0.0 projects keep loading v1.0.0. Every addition is
off or neutral by default, so Neo X boots sounding like the 2005 plugin.

All new controls live on the **NEO X strip**: click the orange **NEO X +** tab
in the footer and it slides out under the panel (**NEO X -** tucks it away).
The 2005 face is untouched.

- **Buffer playback modes** - FORWARD (original), REVERSE, PING-PONG, TAPE-STOP
  (the crash). Applies to the stutter and the retrig loop.
- **Transient trigger** - TRIGGER chooses CLOCK, TRANSIENT or BOTH; HIT LEVEL
  sets the threshold. EDGE SOFT crossfades slice edges (hard by default).
- **Stereo offset** - shifts where the right channel reads its buffer.
- **Output limiter** - zero-latency, -0.5 dBFS ceiling. **Off by default.**
- **Retrig** - hold **F** on MIDI (any octave) or use RETRIG: loops the last
  1-16 steps (LENGTH), starting 0-48 steps back (LOOK BACK), at host tempo.
  With CHANCE up, retrigs also fire on their own; after a burst there is a
  50% chance of a rest so lucky streaks cannot pile up. ROLL RATE sets how
  often chance is rolled (every tick / beat / 2 beats / bar) and CURVE bends
  the chance response (low settings get sparser). GRID SNAP quantizes retrig
  starts to the host grid.
- **29 presets** - the 11 original presets are untouched (slots 1-11), then 6
  Extended presets and 12 mixed old/new presets.
- **MIDI fix** - v1.0.0 did not declare MIDI input, so hosts never sent it
  notes. Neo X does.

Tempo features use host BPM/position; if a host (or a VST2 wrapper) does not
pass them, Neo X falls back to 120 BPM and ignores grid snap.

### Interface

Controls sit directly on the artwork at the original cluster positions rather
than in boxes. Hovering any control prints its full original name and value in
the status strip, so the panel stays readable without captions everywhere.

- **ART button** (top right), or **double-click bare artwork** — hides every
  control for an unobstructed view of the panel. Click again to bring them back.
- **The easter egg** is intact. The 2005 build shipped two panel states: the
  base art and a 147x245 bodysuit overlay stamped at (155,151). The suit is the
  default, as it was originally. *Triple-click her mouth* to toggle it.
- **She breathes.** Both skins have a looping animation. It was cut from an
  animation of the original panel and laid over the untouched artwork, so
  everything that doesn't move (background, labels, knobs, frame) is exactly
  as drawn in 2005. The generator for this lives in `Tools/make_body_anim.py`.
- **Reactive visuals** - the panel tears and RGB-splits on glitch hits, energy
  pulses run through the hoses, the machinery lamps light with glitch
  activity, and a live scope runs along the bottom.

---

## Building

Requires CMake 3.22+ and a C++17 compiler.

```bash
git clone <this repo> glitchgirl && cd glitchgirl
git clone https://github.com/juce-framework/JUCE.git JUCE
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

Linux also needs:

```bash
sudo apt-get install -y libasound2-dev libx11-dev libxext-dev libxrandr-dev \
  libxinerama-dev libxcursor-dev libxcomposite-dev libxi-dev \
  libfreetype-dev libfontconfig1-dev libgl1-mesa-dev
```

Output lands in `build/GlitchGirlNEO_artefacts/Release/`.

### Windows and macOS builds without owning either machine

This repo ships with CI already set up. Create an empty GitHub repo, then:

```bash
git remote add origin git@github.com:<you>/glitchgirl-neo-vst3.git
git push -u origin main
```

`.github/workflows/build.yml` then builds Windows, macOS and Linux on GitHub's
machines and uploads each as a downloadable artifact (Actions tab → latest run
→ Artifacts). Push a `v*` tag (e.g. `v2.0.0`) and it also attaches zipped
builds to a GitHub release.

macOS builds are universal (Intel + Apple Silicon).

### Why there's no cross-compiled Windows build

Cross-compiling Windows binaries from Linux with MinGW does not work with
JUCE 9, and the reasons are structural rather than fixable with flags:

1. `juce_TargetPlatform.h` rejects MinGW with `#error`, and only sets
   `JUCE_64BIT` under MSVC — so even patched, it mis-detects as 32-bit.
2. `juce_gui_basics.cpp` unconditionally includes `d2d1_3.h`, `d3d11_2.h` and
   `dxgi1_3.h`. MinGW-w64 11 ships none of them (it stops at `d2d1_1.h`), and
   there is no flag to disable JUCE 9's Direct2D backend.
3. JUCE's Windows COM code uses `__uuidof`, which GCC does not implement at
   all. Only a clang-based MinGW could get past this.

Use the CI above, or build on a real Windows machine with MSVC. Both use the
supported toolchain, which matters for a binary other people will install.

---

## Panel artwork

The plugin draws its own panel by default. To use custom artwork, drop a PNG at:

```
Resources/panel.png        (432 x 532 recommended — the original panel size)
```

CMake picks it up automatically and compiles it in; controls are drawn on top
with a darkening layer for legibility. No file, no problem — it falls back to
the drawn panel.

The original 2005 panel art and knob filmstrips were recovered from the `.dat`
and are not included here; drop in whichever version you want to ship.

---

## Verifying a build

Two headless tools build alongside the plugin:

```bash
# load the VST3, hammer it with random + extreme parameter states
./build/GGValidate_artefacts/Release/GGValidate \
  "build/GlitchGirlNEO_artefacts/Release/VST3/GlitchGirl Neo X.vst3"

# render demo audio through it
./build/GGRender_artefacts/Release/GGRender \
  "build/GlitchGirlNEO_artefacts/Release/VST3/GlitchGirl Neo X.vst3" ./demo
```

`GGValidate` checks that all 20 original control names are present, that no
parameter combination produces NaN/Inf or runaway gain, that `INSTANT BYPASS`
is bit-transparent, that state saves and reloads, and — importantly — that the
wet path genuinely alters the signal rather than quietly passing it through.

It runs automatically in CI on Linux.

---

## Original preset names

Recovered from the 2005 project data, for whoever wants to rebuild the preset
bank: `CLEAN SLATE`, `BITSLAPPED`, `BOOMERANG-ANG-ANG`, `COLD 'N' STUTTERIN'`,
`ELASTIK COPYCATZ`, `LAZER GLITCHES`, `SLIPPY SLIMEY STYLE`, `TADPOLE WALTZ`,
`THE HARD PINK LIE`, `BLITCHES DXXX`, `SAVE A PIG TODAY`,
`ALL SYSTEMS GLITCHOMINAL`.

---

*Original plugin (C) 2005 Darkware. VST3 rebuild 2026.*
*VST is a trademark of Steinberg Media Technologies GmbH.*
