# Venue VR: design notes

A venue simulator for the master bus plus a 3D view of the venue. JUCE 8 + CMake, VST3 + AU +
Standalone, macOS 11+ universal (scalar C++, no `-march`) and Windows (static CRT). Effect only, no
MIDI, zero latency.

## Signal flow

```
in -> PA voicing (high-pass, sub, mid, horn, top roll-off, drive) -> [Mono PA] -> L / R stacks
   -> direct: each stack into each ear (delay, level, off-axis shelf, ITD) -> air absorption
   +  early reflections: image sources up to 2nd order off the room's 6 surfaces (open air: ground only)
   +  far slap (hillside, cliffs, the end of the tunnel)
   +  late reverb: pre-delay -> 4 diffusers -> 8-line FDN, Householder feedback, 2-band decay, slow modulation
   +  booth monitors / side fills (on stage only)
   -> bass build-up (axial mode + nearby walls) -> width (M/S)
   -> Level Match (K-weighted, channel powers summed, 2 s window) -> wall / door / distance in the way
   +  crowd ambience (also fed into the reverb)
   -> Mix with dry -> Output -> safety limiter (-0.3 dBFS) -> bypass crossfade
```

## Geometry -> acoustics (`Venues.cpp`, `computeAcoustics`)

Every venue is a box (or open ground): width, depth, height, stage depth/height/width, the PA's height,
spacing and directivity, reflection coefficients per surface, RT60 (mid) with low/high multipliers.
A viewpoint is a position (and facing). From those:

- **Critical distance** `rc = 0.057 sqrt(Q V / RT60)`. Direct gain per stack `rc / r`; the diffuse
  field is 1. Everything is normalised so direct + reverb carry about the same power everywhere, and
  Level Match fine-tunes.
- **Delays** are relative to the nearest stack (zero latency), plus a small interaural delay.
- **Off-axis**: each stack aims at the middle of the crowd; beyond 35 degrees off its axis it loses up to
  22 dB of top (scaled by directivity) and up to 9 dB broadband beyond 70 degrees. A head shadow dulls
  stacks behind you.
- **Air**: high shelf at 6 kHz, -0.075 dB per metre, plus a low-pass that falls with distance.
- **Reflections**: image sources with |nx|+|ny|+|nz| <= 2, gain = product of the surfaces' coefficients
  x `rc / r_image`, panned by direction, up to 48 taps.
- **Bass build-up**: the first length mode above 35 Hz, weighted by `|cos(k pi y / L)|`, plus +1.5 to
  +2 dB within 2.5 m of a side wall, the back wall or the ceiling.
- **Outside the door**: indoors two low-passes at ~230 Hz and -12 dB; open air -9 dB (forest: and a
  1.6 kHz low-pass for the trees). Applied after Level Match so it stays far away.

## Music analysis (`Analyser`)

Low (150 Hz LP), mid and high bands with envelopes; kick onsets when a fast low-band envelope jumps
1.45x over a 350 ms average (230 ms refractory), tempo from the median inter-onset interval, folded to
80-180 BPM. Drops: the 1 s low-band level falls under 30% of its 15 s peak for over 2 s (a breakdown),
then comes back over 60%. 16 log-spaced bands and a decimated waveform feed the LED wall.

## Crowd (`Crowd`)

Up to 16 talkers (noise + buzz through a moving band-pass, gated into syllables), cheers (6 detuned
"wooo" voices through two formants plus shouting hiss), whistles (gliding sines with vibrato) and a
52 Hz floor thud on the kick. Drops trigger a cheer and whistles; an energetic crowd whoops at random.

## Light show (`LightShow`) and camera

Pure functions of the parameters, time and the music: lasers (origin + end clipped to the venue),
moving heads (position, direction, spread, gobo), washes with chases, strobes (beat-divided, free
running, drop bursts, build ramps, sparkles), blinders, pyro, CO2, confetti, smoke puffs, mirror ball,
LED wall data, crowd energy and hands-up. The beat clock follows the host when synced and playing,
otherwise it free-runs at the detected tempo and is pulled towards each kick.
The camera stands at the viewpoint and looks at the stage (or the crowd, from the stage); Look Around
/ Up-Down / Field Of View / Head Bob / Camera Drift move it.

## The 3D view (`VenueView`)

Software rendered with `juce::Graphics` (no OpenGL, so it behaves the same in every host): polygons
are clipped against the camera's near plane and projected; the scene is drawn back to front (sky,
room, scenery, stage, LED wall, mirror ball, washes, beams, lasers, crowd sorted by depth, fog,
effects, HUD). People have three levels of detail. The frame is rendered into an image at a fraction
of the window size (Visual Quality) and scaled up; if a frame takes more than 60% of its time slot
the resolution drops until it fits.
