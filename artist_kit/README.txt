GLITCHGIRL NEO - TORSO BREATHING CYCLE
======================================

WHAT TO DELIVER
  Resources/torso_strip.png
      168 px wide, 260 px per frame, frames stacked vertically.
      12 frames = 168 x 3120.  Anything from 8 to 16 works.
      PNG with alpha.

FILES HERE
  torso_clothed_1x.png     the exact region, actual size - this is frame 1
  torso_clothed_4x.png     same at 4x if that's easier to paint over
  torso_bare_1x/4x.png     the easter-egg state (optional second strip)
  filmstrip_template_12frames.png
                           168 x 3120, pre-filled with the rest pose.
                           Draw each frame in place; frame 1 can stay as-is.
  DRAWING_GUIDE_4x.png     anatomy bands and the safe margin

THE REGION
  It is panel rect x=148 y=144, 168 x 260 - collar down to hips.
  Frame 1 must stay pixel-identical to torso_clothed_1x.png, because the
  loop rests there.

THREE RULES
  1. Everything outside the green line in the guide must be IDENTICAL in
     every frame. That band overlaps her arms, the armour and the
     background; if it moves you get a visible rectangle on the panel.
  2. Do not shift the canvas. Every frame is the same 168 x 260 box, drawn
     in place. No repositioning between frames.
  3. Frame 1 is full exhale (rest) and the last frame is peak inhale.
     The plugin ping-pongs, so do NOT draw the exhale - you would be
     drawing it twice.

WHAT TO ACTUALLY MOVE
  - upper chest: the part that read as rigid before - give it real travel
  - bust: follows the ribcage
  - diaphragm / belly: peaks a beat AFTER the chest, not with it
  - hips: do not move
  Shading is the whole point of drawing these. Let the highlight on the
  sternum travel and the shadow under the bust change shape. That is the
  thing no warp could do.

WHEN YOU'RE DONE
  Drop the file in Resources/ and rebuild. CMake detects it and the player
  picks up the frame count from the image height automatically.
  Loop length is GGTorso::loopSeconds (5.0s) - easy to change.
