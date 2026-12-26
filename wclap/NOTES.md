# Griddy

A WCLAP port of [Griddy](https://github.com/danielraffel/Griddy-MIDI-Effect-Plugin) by Daniel Raffel (GPL-3.0, release v1.0.39).
It is not an official build. The patterns come from Mutable Instruments' Grids by Emilie Gillet (GPL-3.0).

Build: `scripts/build-port.sh ../griddy` in `circuit-forge`. No submodules are needed.

## What was changed

- The editor is left out with `GRIDDY_HEADLESS`: `module.wasm` plays and has no editor, `ui.wasm` holds a second processor that
  is only edited and shown. `struct WebDisplay` is a friend of the processor to copy what the engine plays.
- The original draws its editor with Visage on the GPU. `wclap/visage` draws the same frames with `juce::Graphics`
  (`GRIDDY_JUCE_GRAPHICS`), so the page needs neither bgfx nor WebGL. The arrows of the number fields come from another font.
- The silent stereo output is left out: the plugin has a note input and a note output only.
- Every note is ended, with the note number and channel it started with: at a stop, a loop, a jump, a reset, a count-in, or when a
  number is changed while it sounds. The original leaves notes hanging in all of these. Keys held while MIDI Thru is
  switched off are ended too.
- Record that is armed while the song stands still plays nothing. The original plays one step there and lets its notes hang.
- In Live Mode the pattern stands still with the song. The original repeats a step in every block if the song stops just before it.
- The first step plays when the song starts and when a loop jumps back to it. The original skips step 1 there.
- Behind a count-in the first step plays exactly at 0, not at the start of the next block. In Live Mode the pattern also runs before 0.
- The audio thread allocates nothing.
- Settings: the Reset Quantization buttons work (they weren't connected), and the panel follows a loaded state.
- Euclidean mode, its lengths, the reset quantisation and the learned controller are saved in the state (`PlaySettings`). The original
  forgets them. Its states load as before and leave these settings as they are.
- "Acknowledgements" downloads the page of licences instead of opening it.
- A damaged state can no longer stop the audio thread: the rates of the oscillators are limited as they are in the editor.

## As in the original

The knobs' coloured arcs are longer than the value: Visage takes the arc's length to both sides.

## Left out

The iOS app and its samples, the installers, the scripts and the settings file (nothing in the editor changes it).

## Licences in the source tree

Lato (SIL OFL 1.1) is in the editor. The rest of `external/visage` (MIT) and `Resources` aren't part of the build.
