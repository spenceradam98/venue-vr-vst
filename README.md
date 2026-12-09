# Venue VR

Put it last on your master bus and hear your mix the way a crowd would: through a club rig in a
sweaty basement, from the back of a concrete warehouse, up in an arena's top tier, in a cathedral,
in a field at a festival, or from the smoking area with the door shut. While it plays you get a
VR-style 3D view of the venue from where you're standing, with a light show and a dancing crowd that
follow your track. VST3, AU (macOS) and Standalone.

It is a **listening tool**, not a reverb for the mix: switch it off (or Bypass it) before you bounce.

![Festival Main Stage](docs/screenshots/03_festival_crowd.png)

| | |
|---|---|
| ![Superclub](docs/screenshots/01_superclub_dancefloor.png) | ![Arena upper tier](docs/screenshots/07_arena_upper_tier.png) |
| ![Basement club](docs/screenshots/06_basement_club.png) | ![DJ booth](docs/screenshots/08_dj_booth.png) |

## Venues

| Venue | Size | Decay | What it does to your mix |
|---|---|---|---|
| Basement Club | 12 x 18 m, 3.2 m ceiling | 0.75 s | Low ceiling, bass piles up, small stacks pushed hard |
| Warehouse | 30 x 60 m | 2.6 s | Concrete: long, bright, boomy |
| Superclub | 35 x 40 m | 1.3 s | Treated room, flown line arrays, big clean sub |
| Gig Hall | 18 x 28 m | 1.4 s | Boxy PA, balcony, lively |
| Arena | 90 x 120 m | 3.2 s | Long gap before a huge dark tail, line arrays |
| Cathedral | 30 x 90 m | 6.5 s | Stone: loud reflections, very long tail |
| Festival Main Stage | open field | (ground only) | Distance and air do the work, a hillside echo |
| Forest Free Party | clearing | 0.7 s (trees) | A rig of bass bins and horns on the ground |
| Railway Arches | 12 x 70 m vault | 2.2 s | Brick tunnel, flutter and an echo off the far end |
| Beach Party | open sand | (ground only) | Soft, open, an echo off the cliffs |

**Venue Size** scales every venue from 0.6x to 1.6x (and the decay with it).

## Viewpoints

Each venue has eight places to stand, named for that venue (Front Row, Dancefloor, Back Wall, On The
Podium, DJ Booth, Next To The Stacks, At The Bar, Smoking Area in the basement; Mezzanine and Loading
Bay Door in the warehouse; Organ Loft and Crypt Bar in the cathedral; On The Hill and Campsite at
the festival, and so on). The viewpoint moves the camera **and** changes what you hear:

- **Distance and direction** to each stack set the level, the timing between the two stacks and the
  stereo image, so off-centre spots lean to the near stack.
- **Direct sound vs. room**: close to the PA you hear mostly the speakers; further back the room takes
  over (based on the venue's critical distance).
- **Air absorption** takes the top end away with distance (strong at the back of a festival field).
- **Early reflections** come from the actual walls, floor and ceiling around you (image sources up to
  second order), so standing by a wall or under a low ceiling sounds like it.
- **Bass build-up** from the room's length mode and the walls near you (the back wall and the bar are
  boomier than the middle of the floor).
- **Behind or beside the PA** (DJ Booth, Side Of Stage) the mains lose their top end; booth monitors or
  side fills bring the clarity back, like the real thing.
- **Outside the door** everything comes through a wall: only the low end gets through and it stays
  quieter, even with Level Match on.

## Light show

About 45 settings over five pages, and every one is automatable:

- **Lights**: show on/off, *Venue House Show* (each venue loads its own show when you switch to it),
  brightness, audio reactivity, sync to the host tempo, 10 colour palettes, colour cycling, wash lights
  with 5 chase patterns, UV blacklight, LED wall (spectrum, tunnel, kaleidoscope, pulse grid,
  waveform), mirror ball. **Looks** loads one of 14 ready-made shows (Techno Bunker, Acid House,
  Trance Euphoria, Gig Rock, Arena Spectacular, Cathedral Candles, Festival Fireworks, Free Party UV,
  Strobe Tunnel, Sunset Chill, Hardcore Rainbow, Minimal Dark, Pink Paradise, Blackout Strobe).
- **Lasers**: count (1-24), 8 patterns (fan, tunnel, liquid sky, scanner, crossfire, sheet,
  starfield, spiral), colour, speed, spread, intensity, aim height.
- **Moving heads**: count (2-24), 8 movements (sweep, circle, figure 8, ballyhoo, fan out, crowd
  scan, static up, converge), speed, beam width, intensity, gobo.
- **Strobes and drops**: strobe mode (beat sync, free run, drops only, build ramp, random sparkle),
  rate, beat division, intensity, colour; blinders, pyro flames and confetti on drops.
- **Atmosphere**: haze (how much the beams show), dry ice on the floor, smoke machine bursts, CO2 jets
  on drops, fog colour, fog drift.

The show follows the music: a kick detector drives the beat (or the host's tempo and position when
*Sync To Tempo* is on and the transport runs), and a drop detector (the low end falls away for a few
seconds, then slams back) fires the blinders, pyro, CO2, confetti and a cheer from the crowd.

**Strobes and blinders flash.** Switch Strobes off (and Blinders to 0) if flashing lights affect you.

## Crowd

The crowd is drawn as dancing silhouettes (jumping, bouncing, fist pumps, hands up, phone lights) and
heard as ambience: chatter, whoops and whistles, cheers on drops and the floor thudding as people jump
on the kick. Crowd Noise (or Off), Crowd Size (how many people, sound and picture), Crowd Energy,
Cheer On Drops, Hands Up and Phone Lights. The crowd sits in the room's reverb too, and is muffled
when you're outside.

## Safe on the master bus

- **Zero latency.** The nearest speaker arrives straight away; the reverb tail is reported to the host
  (8 s).
- **Bypass** (also the host's bypass) and **Mix** crossfade smoothly; Mix 0 is the dry signal, sample
  for sample.
- **Level Match** (on by default) keeps the venue as loud as your dry mix (K-weighted, like LUFS), so
  you compare the room and not the volume.
- **Safety Limiter** (on by default) keeps the output under -0.3 dBFS.
- Switching venue or viewpoint fades the room out and back in: no clicks.
- About 4% of one core at 48 kHz for the audio. The 3D view runs on the UI thread only: Visual Quality
  sets its frame rate, resolution and crowd size (Low 15 fps, Medium 24 fps, High 30 fps), and it drops
  its own resolution if frames take too long. Close the window and it costs nothing.

Other sound controls: Room Level, Decay, Reflections, Bass Build-up, Air Absorption, PA Colour (how
much of the house PA's voicing you hear), PA Drive (the rig being pushed), Sub Boost, Stereo Width,
Mono PA (many club rigs are mono: check your mix survives it), Output. The Sound page shows what you
are hearing: decay per band, distance, reflections, air loss, bass build-up, Level Match gain.

## Presets

28 factory presets in 5 banks (Clubs, Big Rooms, Outdoors, Odd Spots, Mix Checks), plus user presets
(saved to `Venue VR/Presets` in your user application-data folder).

## Controls in the 3D view

Drag to look around, scroll to zoom, double-click (or **FULL VIEW**) to hide the controls and fill the
window. The camera settings (Look Around, Look Up/Down, Field Of View, Head Bob, Camera Drift) are
parameters too, so you can automate a walk-through.

## What has and hasn't been tested

- **Not tried in a real DAW yet.** It builds as VST3 and Standalone on Linux, the engine tests pass
  (about 8,000 checks: acoustics per venue and viewpoint, level match, dry/bypass, limiter, no clicks,
  stability at 44.1/48/96 kHz and odd block sizes, music analysis, light show, camera, presets, CPU), and
  a smoke test runs audio through all 80 venue/viewpoint combinations in the real plugin processor and
  renders the editor. Nobody has loaded it in Ableton, Logic, FL Studio or REAPER yet, so expect a first
  fix or two (host bypass mapping and the editor's frame rate in heavy sessions are the things to watch).
- **Not tried on a real Mac or Windows PC yet.** GitHub Actions builds the macOS .dmg / .pkg (VST3, AU,
  Standalone; universal, macOS 11+) and the Windows Setup.exe, but nobody has installed them yet.
- The 3D view frame times above were measured in a headless Linux container (software rendering);
  a real desktop will differ.
- The acoustics are a model (image-source reflections, an 8-line feedback delay network, filters for
  air and walls), tuned by ear against the textbook numbers for each kind of room, not measured
  impulse responses of real venues.

## Installers (Mac and Windows)

Every push to GitHub builds both installers in GitHub Actions (`.github/workflows/build.yml`) after
the engine tests pass; each build of `main` also publishes them on a Release page.

| File | Who it's for | What it installs |
|---|---|---|
| `VenueVR-<ver>-macOS.dmg` | macOS 11+, Intel and Apple Silicon | The installer below plus install notes |
| `VenueVR-<ver>-macOS.pkg` | macOS 11+, Intel and Apple Silicon | VST3, AU, Standalone app |
| `VenueVR-<ver>-Windows-Setup.exe` | Windows 10/11, 64-bit | VST3 into `C:\Program Files\Common Files\VST3`, Standalone app |

The builds aren't code-signed: on Mac open the .dmg, right-click **Install Venue VR.pkg** and
choose **Open** (or System Settings > Privacy & Security > **Open Anyway**); see
[`packaging/macos/READ_ME_FIRST.txt`](packaging/macos/READ_ME_FIRST.txt) for the quarantine fix if a
DAW won't load it. On Windows click **More info > Run anyway**.

## Build

```
cmake -B build -DCMAKE_BUILD_TYPE=Release            # fetches JUCE 8.0.4
# or: cmake -B build -DJUCE_DIR=/path/to/JUCE
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure  # engine tests
```

Linux needs `libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev
libfontconfig1-dev libgl1-mesa-dev`. `-DVENUEVR_BUILD_SNAPSHOTS=ON` builds `venuevr_snapshots <dir>`,
which smoke-tests the processor, renders the screenshots and times the 3D view (`xvfb-run` on a
headless Linux box).

## Layout

```
Source/engine   plain C++17, no JUCE: parameters, venues + viewpoints + acoustics, audio engine
                (PA, room, crowd, music analysis), light show + camera, presets
Source/plugin   JUCE processor, editor, the 3D venue view
tests/          engine tests (run by ctest and in CI)
tools/          screenshot renderer and smoke test
docs/           design notes and screenshots
```
