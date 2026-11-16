# GlitchGirl Neo X v1.1.0

A 64-bit VST3 / AU rebuild of GlitchGirl NEO, originally released by Darkware
for the KVR Christmas giveaway in 2005 as a 32-bit SynthEdit VST2 plugin.

## Downloads

| Platform | Format |
|---|---|
| Windows | VST3 |
| macOS | VST3 + AU, universal (Intel + Apple Silicon) |
| Linux | VST3 |

Windows VST3 goes in `C:\Program Files\Common Files\VST3\`.

**Note for Reason users:** Reason only gained VST3 support in 12.5. On older
versions you'll need a VST2 shell such as Blue Cat's PatchWork to host it.

## What's preserved from 2005

All twenty original control names, their groupings, the original panel
artwork and knob/switch graphics, and the original preset names - all
recovered from the compiled `.dat`, since the SynthEdit project file was lost.

The easter egg survives. Triple-click her mouth.

## What's new

- **Tempo sync** - the glitch clock locks to host BPM, 1/1 through 1/32
  including triplets. Switch it off for the original free-running drift.
- **MIDI triggering** - any octave: C fires a dice hit, D a slice, E holds
  freeze while the note is held.
- **Freeze / hold** - latches the buffer into a stutter loop.
- **Preset bank** - the 2005 preset names as working presets.
- **Art-only view** - ART button, or double-click the artwork.
- **She breathes** - a looping animation on both skins, laid over the original
  artwork so the rest of the panel stays exactly as drawn.
- **Reactive visuals** - energy pulses through the hoses, machinery lamps,
  panel tear and RGB split on glitch hits, CRT sweep, live scope.

## GlitchGirl Neo X (eXtended)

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

## Known gaps

- Her mouth and eyelids no longer react to the audio. The animation moves her
  head, so those overlays were retired rather than left drifting off her face.
- On the easter egg skin only her chest and shoulders move.
- VST2 is not available. Steinberg stopped licensing the VST2 SDK in 2018.

## Building

See README.md. Windows and macOS builds come from CI, so no Mac is required.

*Original plugin (C) 2005 Darkware. VST3 rebuild 2026.*
*VST is a trademark of Steinberg Media Technologies GmbH.*
