<div align="center">

# TRIBAL MIKE

**Tribal hypnotic techno firmware for the M-VAVE FM-1, styled after a two-tone phone screen.**

[![build](https://github.com/orion-musica/3310_FM-1/actions/workflows/build.yml/badge.svg)](https://github.com/orion-musica/3310_FM-1/actions/workflows/build.yml)
![license](https://img.shields.io/badge/license-GPL--3.0%20%2B%20SDK%20exception-43523d)
![device](https://img.shields.io/badge/device-M--VAVE%20FM--1-43523d)
![version](https://img.shields.io/badge/version-1.3.2-43523d)
![status](https://img.shields.io/badge/status-tested%20on%20FM--1-43523d)

[**Website & web installer**](https://orion-musica.github.io/3310_FM-1/) ·
[Install](#installation) ·
[Manual](#using-tribal-mike) ·
[Build](#building-from-source) ·
[Design](#design-concepts) ·
[License](#license)

<img src="docs/assets/rhythm.png" width="360" alt="TRIBAL MIKE ARRANGE page in RHYTHM mode: eight tracks, each with a techno symbol and sixteen bar cells">

</div>

---

> [!NOTE]
> **TRIBAL MIKE 1.3.2. Version 1.0.0 passed its tests on the M-VAVE FM-1 (FCC ID: 2ARCP-FM1).** As with any firmware update,
> back up your FM-1 before you install it. The web installer can always put the stock V15 back.

## Contents

- [What is TRIBAL MIKE](#what-is-tribal-mike)
- [Version 1.3.2](#version-132)
- [Version 1.3.1](#version-131)
- [Version 1.2](#version-12)
- [Version 1.0.0](#version-100)
- [Features](#features)
- [Screens](#screens)
- [Installation](#installation)
- [Using TRIBAL MIKE](#using-tribal-mike)
- [Parameter reference](#parameter-reference)
- [What is not (yet) possible](#what-is-not-yet-possible)
- [Building from source](#building-from-source)
- [Project layout](#project-layout)
- [How it works](#how-it-works)
- [Design concepts](#design-concepts)
- [Troubleshooting](#troubleshooting)
- [Contributing](#contributing)
- [Credits](#credits)
- [License](#license)

## What is TRIBAL MIKE

TRIBAL MIKE is a free, open-source firmware for the **M-VAVE FM-1** pocket FM synthesizer. It turns the FM-1
into an eight-layer arranger for tribal hypnotic techno: deep kicks, tribal percussion, glitches,
acid, shakers and wood over dark drones. Everything is drawn in two shades of
green on a pale LCD background, like the phone screens of the early 2000s.

TRIBAL MIKE is built on **FM1 Open V14**, M-VAVE's open firmware. The sound engine and the sequencer are
M-VAVE's own, so timing and sound are exactly as on FM1 Open. TRIBAL MIKE adds a new **ARRANGE** page with
four knob modes, eight hypnotic-techno layers with their own presets, live master effects, a new look,
a PIANO ROLL for every layer, a symbol for every layer, a CPU load bar and a SNAKE light show on the keys.
Everything FM1 Open can do keeps working.

No phone maker's logo or name is used anywhere.

## Version 1.3.2

- **Count-in on REC:** pressed while the sequencer is stopped, REC counts four metronome beats in and then
  starts from the top with recording on. It switches the sequencer's COUNT IN setting on for this.
- **New name: TRIBAL MIKE** (formerly HYPNOTIC MIKE). The download files keep their old names
  (`HYPNOTIC-MIKE.fwsc`, `INSTALL-HYPNOTIC-MIKE.bat`) so existing links keep working.
- **New boot screen:** a full-screen mesh of tribal triangles (outlined, nested, hatched) with the name,
  the version and Orion-Musica in the middle. It stays about 3 seconds; any key skips it.

## Version 1.3.1

Changes since 1.2:

- **ACCENT** on RHYTHM K1: louder quarter notes, softer steps in between, for the selected layer.
- **TONE ONE** on SPACE K1: darker or brighter for the selected layer only.
- **LO/HI CUT is now LO/HI ALL**, to tell it apart from TONE ONE: it still filters the whole mix.
- **Smoother playhead:** the playing bar and step carry a small square instead of a frame, and only the
  cells it moves between are redrawn, so the rows no longer drift apart while the music plays.

## Version 1.2

Changes since 1.0.0:

- **Mute keys rebuilt.** OCT− and OCT+ mute layers on the ARRANGE page, as a tap (stays) or a hold (only
  while held); see the table below.
- **Output meter:** a yellow bar under the CPU load bar shows the output level after MASTER; its red end
  lights when the output is too hot.
- **Editable modes:** the USER mode is gone. Hold EDIT in RHYTHM, GROOVE or SPACE to put any parameter on
  any knob. LIVE stays fixed.
- **RHYTHM:** K4 is now CHANCE. MUTATE was removed to make room in the FM-1's program memory.
- **PIANO ROLL:** OCT− and OCT+ move the view an octave down or up.

## Version 1.0.0

The first stable release, tested on the M-VAVE FM-1 (FCC ID: 2ARCP-FM1). It contains:

- eight tribal hypnotic techno layers with eight presets each: DARK MATTER, SUB ENGINE, TRIBAL PERC,
  GLITCH NOISE, ACID MACHINE, DEEP DRONE, SHAKER DUST and WOOD SPIRIT;
- sixteen factory templates, from FIRE DRUM to FIRE SMOKE;
- a mix measured per preset, so every layer sits at a fixed level against the kick;
- a PIANO ROLL for every layer (short HOME tap);
- a CPU load bar under the header and a symbol for every layer;
- every key playing on every layer;
- tracks switched OFF by other FM-1 apps turned back on at start-up.

## Features

**ARRANGE page**

- All eight layers on one screen: a techno symbol, the layer tag and up to 16 bar cells per track,
  grouped in four sections of four bars.
- The bar that is playing carries a small square in its middle (light on a full cell, dark on an empty one). A zoom strip shows the playing section of the selected track.
- Every track symbol flips to inverse on each hit. A square in the header pulses with the overall level.
  Both are two-frame animations that follow the music.
- **CPU load bar** on the line under the header: it grows from the left with the engine's load, green,
  and turns red from 80 %.
- **PIANO ROLL:** a short tap on **HOME** swaps the eight-track overview for the selected layer's piano
  roll: the 16 steps of the playing section by 11 rows (the kit's parts on an 808 layer, semitones
  from the lowest note on a DX7 layer). **ALGORITHM** moves the row marker, the 16 white keys switch
  steps on that row on and off (and still play the sound). **SELECT** changes the layer, another HOME
  tap returns to the overview
  **OCT− / OCT+** move the view an octave down or up (the octave shows above the grid); in the piano
  roll they do not mute.

**Eight layers, each with its own presets**

The tracks are the eight layers of a tribal hypnotic techno track. **PRESETS** loads the next preset
of the selected layer: a sound and a pattern made for that job, all in A minor, many of them in 12/8
bell and clave figures or odd cycles that drift against the bar. Sixteen factory sets (SAVE → 3 LOAD
TEMPLATE) load all eight at once.

**Sixteen tribal hypnotic factory sets** at 126 to 136 BPM, most with some swing, every layer on its own preset, the
DARK MATTER and DEEP DRONE harmony and the WOOD SPIRIT line pulled against the A minor floor (a Phrygian half step, a fourth or a flat
seventh): FIRE DRUM, MOON RITUAL, SPIRIT DUST, BONE TRANCE, EARTH DRUM, SMOKE TRIBE, ROOT SPIRIT,
DUST TRANCE, RITUAL FIRE, TRIBE MOON, DRUM SPIRIT, BONE RITUAL, SMOKE MOON, EARTH TRANCE, TRANCE ROOT
and FIRE SMOKE.

| Layer | Engine | Presets | What it plays |
|---|---|:---:|---|
| 1 DARK MATTER | DX7 | 8 | Voices, chants and gongs under a slow ADSR overlay; one long note (or a fifth) per bar or two |
| 2 SUB ENGINE | 808 | 8 | Deep round kick, four on the floor; some add a low conga or tom between the beats |
| 3 TRIBAL PERC | 808 | 8 | The one percussion layer: agogo bells, claves, congas and deep toms in 12/8, clave figures, triplets and rolls |
| 4 GLITCH NOISE | PSG | 8 | Hiss, noise bursts, chirps and digital glitches with stutters and chance steps |
| 5 ACID MACHINE | 303 | 8 | Resonant acid lines with accents, drive and ties |
| 6 DEEP DRONE | DX7 | 8 | Organs and textures held for bars on the root, fifth or half step |
| 7 SHAKER DUST | 808 | 8 | Maracas, hats and claves in sixteenths with ghosts; some hits play only on a chance, like a hand |
| 8 WOOD SPIRIT | DX7 | 8 | Log drum, kalimba, timbali, block and bells on the A minor pentatonic |

Three layers are DX7 (an M-VAVE factory voice under the ADSR overlay, which the ENV page edits), three
are 808 kits, one is the 303 and one the PSG noise and chip engine. All layers but DARK MATTER play mono. Every key plays: on an 808 layer the 27 keys play
the whole kit (the loop uses two parts, which sit louder), on a DX7 layer they play notes. Each track keeps its own MIDI channel (SEQ 8/8
TRACK ROLE).

**All eight tracks on.** Other FM-1 apps can leave tracks switched off: TIMER TOM, for example, turns
tracks 5 to 8 OFF in SEQ 8/8 TRACK ROLE, and that setting stays in the FM-1's memory. TRIBAL MIKE
turns every OFF track back on at start-up.

**Four knob modes, picked with HOME + K1**

| Mode | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| **LIVE** | RUMBLE | CRUSH | LO/HI ALL | BPM |
| **RHYTHM** | ACCENT | HITS | ROTATE | CHANCE |
| **GROOVE** | LO/HI ALL | GATE | SWING | CHANCE |
| **SPACE** | TONE ONE | CUTOFF | PUNCH | THROW |

- **Live master effects** on the whole mix: **RUMBLE** smears the low end (mostly the kick) into a
  rolling tail that ducks under each kick; **CRUSH** is a bit and sample-rate crusher; **LO/HI ALL** is
  a one-knob filter, low cut left of zero (to 1.6 kHz) and high cut right of zero (to 200 Hz).

- **Euclidean HITS** spread any number of hits evenly over the track. Turning left past zero returns to
  your own hand-written pattern (**ORIG**).
- **ACCENT** makes the quarter notes of the selected layer louder and the steps in between softer.
  OFF brings the pattern's own velocities back.
- **TONE ONE** makes the selected layer darker (left) or brighter (right). The FM-1's sound engine is
  closed and only hands over the finished mix, so a real filter per layer is not possible. TONE ONE
  uses each layer's own controls instead; see the parameter reference.
- **THROW** is a dub-delay throw: it raises the delay send while you turn and returns it to where it was
  1.5 seconds after you stop.
- **RHYTHM, GROOVE and SPACE are editable:** hold EDIT and turn K1 to K4 to put any of the sixteen
  parameters on them. LIVE stays fixed.

**Lights**

- While ARRANGE plays, the 27 key LEDs play SNAKE: a snake crawls one key per sixteenth and hunts a
  blinking dot. Every SUB ENGINE hit inverts the keyboard, every WOOD SPIRIT hit moves the dot, each layer flashes its own
  panel button on its hits, and the remaining buttons run a ring that turns round every bar.

**Look**

- Two-tone LCD palette: background `#c7f0d8`, pixels `#43523d`.
- Boot screen: **TRIBAL MIKE** with its version and Orion-Musica on a full-screen mesh of tribal
  triangles. It stays about 3 seconds; any key skips it.
- Eight layer symbols: sine wave, speaker, drum and sticks, lightning bolt, acid smiley, spiral, maraca and wooden bars.
- **Meters under the header:** the green bar is the CPU load (red from 80 %). The yellow bar under it is
  the output level after the MASTER knob; its last part is red and lights when the output gets too hot.

**Mute and solo with OCT− / OCT+**

| Press | What goes quiet |
|---|---|
| **OCT−** (tap) | The selected layer. Tap again to bring it back. |
| **OCT−** (hold) | The selected layer, only while you hold. |
| **OCT+** (tap) | Every layer except the selected one. Tap again to bring them back. |
| **OCT+** (hold) | Every layer except the selected one, only while you hold. |
| **OCT− + OCT+** (hold) | Every layer, only while you hold. |

- A hold is longer than 0.4 s. When you let go, everything returns to how it was before the hold.
- A muted layer is drawn pale and shows a crossed-out speaker instead of its symbol.

## Screens

Screens rendered from the real firmware code in the host simulator:

| LIVE | RHYTHM | GROOVE |
|:---:|:---:|:---:|
| <img src="docs/assets/live.png" width="240" alt="ARRANGE in LIVE mode"> | <img src="docs/assets/rhythm.png" width="240" alt="ARRANGE in RHYTHM mode"> | <img src="docs/assets/groove.png" width="240" alt="ARRANGE in GROOVE mode"> |
| **SPACE** | **EDIT: changing a knob** | **OCT− tap: PRC muted** |
| <img src="docs/assets/space.png" width="240" alt="ARRANGE in SPACE mode"> | <img src="docs/assets/map-edit.png" width="240" alt="Knob map being edited with EDIT held"> | <img src="docs/assets/mute.png" width="240" alt="PRC layer muted, drawn pale with a mute icon"> |
| **OCT+ tap: only ACD plays** | | |
| <img src="docs/assets/solo.png" width="240" alt="Only ACD playing, all other layers muted"> | | |

### Layer symbols

| Track | Layer | Symbol | What it suggests |
|:---:|---|---|---|
| 1 | DARK MATTER | Sine wave | the held drone |
| 2 | SUB ENGINE | Speaker | the kick that moves the cone |
| 3 | TRIBAL PERC | Drum and sticks | the drums |
| 4 | GLITCH NOISE | Lightning bolt | the glitch |
| 5 | ACID MACHINE | Acid smiley | the acid house face |
| 6 | DEEP DRONE | Spiral | the drone that pulls you in |
| 7 | SHAKER DUST | Maraca | the shaker |
| 8 | WOOD SPIRIT | Wooden bars | log drum and kalimba |

The symbol belongs to the track number, not to the sound: change the preset and the symbol stays.

## Installation

### What you need

- An **M-VAVE FM-1**, on stock V15 or any FM1 Open build.
- A **USB data cable** (not a charge-only cable), plugged straight into the computer.
- **Desktop Chrome or Edge** on Windows, macOS or Linux. The installer uses Web MIDI with SysEx.
  Safari, Firefox and phones are not supported.

### Before you start

1. Export the projects, voices and samples you want to keep.
2. Keep a copy of the original `FM-1.fwsc` from [M-VAVE's download page](https://www.m-vave.com/download).
3. Close DAWs and any other app or browser tab that uses MIDI.

### Install with the web installer

1. Open the [**installer page**](https://orion-musica.github.io/3310_FM-1/install/). Its ready check
   should show **READY**.
2. Switch the FM-1 on, connect it, press **START INSTALLER** and then **Connect device**. Allow MIDI and
   SysEx when the browser asks.
3. **Coming from stock V15:** the installer sees `FM-1_015`. Click **Enable force flash and reconnect**.
   This only reconnects; nothing is written yet. Coming from FM1 Open? Skip this step.
4. Tick the backup confirmation, click **Force flash** (or **Install**) and accept the warning. Do not
   unplug or switch off while it writes.
5. Wait for the sample check to finish. The FM-1 restarts into the TRIBAL MIKE boot screen.

Each build also comes as a single offline HTML installer (`flasher.html`) and as a bare firmware
package (`HYPNOTIC-MIKE.fwsc`) with its SHA-256 checksum. You find them in the
[Actions](https://github.com/orion-musica/3310_FM-1/actions) artifacts and on the website.

### Going back to stock

Open the installer and click **Restore original V15**. It installs the original firmware and restores
all 128 factory voices across the four banks. TRIBAL MIKE projects and samples do not work on stock firmware,
so export them first.

## Using TRIBAL MIKE

The FM-1 starts on the ARRANGE page. **SEQ** switches between ARRANGE and FM1 Open's own step editor.
**HOME** brings you back to ARRANGE from any page; on ARRANGE, holding it and turning K1 opens the
mode slider. **SAVE** opens the project menu: 1 SAVE PROJECT, 2 LOAD SAVED (your 16 slots),
3 LOAD TEMPLATE (the 16 factory sets) and 4 NEW PROJECT (the eight layer sounds with no notes, after a
YES / NO question). SELECT, K1 or PRESETS move, keys 1–4 pick, SAVE opens, HOME goes back. All other
buttons work as in FM1 Open.

### Knobs on the ARRANGE page

| Control | Function |
|---|---|
| **SELECT** | Choose the layer (1–8). |
| **PRESETS** | Next / previous preset of the selected layer: sound and pattern. HOME + SAVE undoes it. |
| **ALGORITHM** | Track length: 16, 32, 48 or 64 steps. |
| **HOME (hold) + K1** | Mode slider: LIVE, RHYTHM, GROOVE or SPACE. The name shows inverted in the header. |
| **K1 – K4** | The four parameters of the current mode. |
| **REC** | Recording on / off. With the sequencer stopped: four metronome beats, then play from the top while recording. |
| **OCT− (tap / hold)** | Mute the selected layer (stays / while held). |
| **OCT+ (tap / hold)** | Mute all other layers (stays / while held). |
| **OCT− + OCT+ (hold)** | Mute everything while held. |
| **EDIT + PRESETS** | Change the selected track's engine (DX7, 303, 808, PSG, Pluck, Sampler). |

Each row shows the layer's symbol, its tag and its length; the selected layer has a bar at the left
edge. Turning PRESETS shows the layer and the new preset number for a moment.

### Playing live

1. Load a factory set (SAVE → 3 LOAD TEMPLATE), select DARK MATTER and tap OCT+: only it plays.
2. Bring the layers in from top to bottom, one every 8 or 16 bars.
   Select a muted layer and tap OCT− twice to bring it in, or tap OCT+ again for all at once.
3. Change presets on muted layers, then unmute them.
4. Ride LO/HI ALL, RUMBLE and CRUSH in LIVE mode; select SUB ENGINE and hold OCT+ for a breakdown; hold OCT− + OCT+ for a full stop.

### Changing the knob map of a mode

1. Hold **HOME** and turn **K1** to **RHYTHM**, **GROOVE** or **SPACE**.
2. **Hold EDIT** and turn **K1**, **K2**, **K3** or **K4** to step through the fourteen parameters. The knob labels at
   the bottom show your picks; a changed knob is marked with `*`.
3. **Release EDIT** to keep the new map (**SAVED**), or press **PLAY while holding EDIT** to cancel
   (**CANCELLED**).

- If you pick a parameter that another knob already has, the two knobs swap.
- Changing the map never changes any track's values.
- A short press of EDIT without turning opens the normal sound editor.
- LIVE is fixed: holding EDIT there shows **FIXED / EDIT MODES 1-3**.

## Parameter reference

| Parameter | Mode | Range | What it does |
|---|---|---|---|
| **HITS** | RHYTHM | ORIG, 0 … length | Spreads the hits evenly: step `s` plays when `(s × hits) mod length < hits`. **ORIG** is your own pattern and the left end of the knob. |
| **ROTATE** | RHYTHM | 0 … length − 1 | Shifts the generated pattern around the loop. |
| **ACCENT** | RHYTHM | OFF … 8 | Steps on the quarter notes get up to 40 louder, the steps in between up to two thirds softer. Fixed to the grid, so it also works with HITS and ROTATE. OFF restores the velocities. |
| **GATE** | GROOVE | 1 … 15 | Note length of every step. Melodic tracks only. |
| **SWING** | GROOVE | engine range | Global swing of the sequencer. |
| **CHANCE** | RHYTHM, GROOVE | 12 % … 100 % | Probability that a step plays, in eighths. |
| **TONE ONE** | SPACE | −8 … +8 | Darker or brighter for one layer. 303: filter cutoff. 808: Tone of kick and snare, Tune of the other parts. DX7: level of the modulators that sound (heard from the next note, so a held drone changes slowly). Not on PSG (GLITCH NOISE). The change is written into the sound and saved with the project. |
| **CUTOFF** | SPACE | ±99 | Filter cutoff of the 303 (ACID MACHINE). No effect on DX7, 808 and PSG tracks. |
| **PUNCH** | SPACE | engine range | Decay of the amp envelope. DX7 tracks only; switches the envelope on if needed. |
| **THROW** | SPACE | 0 … 15 | Raises the delay send while you turn; the old value comes back 1.5 s after you stop. |
| **REVERB** | by EDIT only | 0 … 15 | Reverb send of the track. |
| **VOLUME** | by EDIT only | engine range | Track volume. |
| **RUMBLE** | LIVE | OFF … 100 % | Rolling low-end tail made from the whole mix's low band (mostly the kick), ducked under each kick. Whole mix. |
| **CRUSH** | LIVE | OFF … 100 % | Bit depth (15 down to 5 bits) and sample-rate (down to about 7 kHz) reduction. Whole mix. |
| **LO/HI ALL** | LIVE; K1 of GROOVE | −100 … OFF … +100 | Left: 12 dB/oct low cut from 25 Hz to 1.6 kHz. Right: 12 dB/oct high cut from 16 kHz to 200 Hz. Whole mix. |
| **BPM** | LIVE | sequencer range | Tempo; shows `EXT` when following MIDI clock. |

When a parameter does not apply to the selected track, a short notice explains why, for example
`NOT ON DX7`.

## What is not (yet) possible

TRIBAL MIKE works within FM1 Open's closed sequencer. That sets a few limits:

- **Track length** is 16, 32, 48 or 64 steps. Free lengths from 1 to 128 would need a new sequencer.
- **Ratchets and nudge** are not available, so GROOVE uses GATE and SWING instead.
- **The FM-1's program memory is full.** FM1 Open alone leaves only a few hundred bytes free. To make room
  for ARRANGE, TRIBAL MIKE drops FM1 Open's old overview page (ARRANGE replaces it) and its Bluetooth settings
  page, uses shorter help texts and stores the original DX7 factory bank with a tighter, lossless
  encoding. Bluetooth MIDI itself still works with its saved settings.
- **HITS, ROTATE, the preset numbers, the live effects and the edited knob maps live in memory.** They
  reset when the FM-1 is switched off.
  What they produce (steps, chances and sends) is part of the project and is saved normally with SAVE.

## Building from source

### In the cloud (recommended)

Every push to `main` builds TRIBAL MIKE on GitHub's own Windows machines. The workflow is
[`.github/workflows/build.yml`](.github/workflows/build.yml). It:

1. downloads JieLi's Windows toolchain 2.5.3 and unpacks or installs it;
2. builds the firmware, the web installer and the website with `tools/Make-Site.ps1`;
3. uploads the firmware, the installer and `SHA256SUMS.txt` as the **TRIBAL MIKE** artifact;
4. publishes `docs/` to GitHub Pages, with an installer that is ready to use.

To run it by hand: **Actions → build → Run workflow**. For the website, set
**Settings → Pages → Source** to **GitHub Actions** once.

### On Windows

Requires Windows x64, PowerShell and **JieLi Windows toolchain 2.5.3** (PI32v2 clang 4.0.1, `r3`
target). The build checks all toolchain files against `sdk/manifest.json`. See
[README.FM1-OPEN.md](README.FM1-OPEN.md) for the download and the installation guide.

The easy way: double-click **`INSTALL-HYPNOTIC-MIKE.bat`**. It finds the toolchain under `C:\JL\pi32`, builds
everything and opens the installer at `http://localhost:8766`. **`OPEN-SITE.bat`** opens the site
again later without building.

By hand, in PowerShell from the repository root:

```powershell
$env:FM1_PI32_TOOLCHAIN = 'C:\JL\pi32'

# Browser simulator only
.\tools\Build-Web.ps1 -LocalPreview

# Firmware only, for local tests on your own FM-1
.\sdk\Build.ps1 -FirmwareOnly -Toolchain $env:FM1_PI32_TOOLCHAIN

# Distribution package + website in docs\
$env:FM1_SOURCE_URL = 'https://github.com/orion-musica/3310_FM-1/archive/refs/heads/main.zip'
.\tools\Make-Site.ps1
```

| Output | Where |
|---|---|
| Firmware package | `build/dx7/generated/FM1_OFFICIAL_OPEN.fwsc` → `docs/downloads/HYPNOTIC-MIKE.fwsc` |
| Offline web installer | `build/official-web/FM1-Official-Open-Source.html` → `docs/install/flasher.html` |
| Checksum | `docs/downloads/SHA256SUMS.txt` |
| Build info for the installer page | `docs/assets/build-info.js` |

## Project layout

| Path | Contents |
|---|---|
| `app/hlv.inc` | **The ARRANGE module:** modes, parameters, map editing, mute/solo, meters, layer symbols, the mode slider, the SNAKE light show and drawing. |
| `app/presets.c`, `app/hypno.h` | The eight tribal hypnotic layers, their preset recipes and the sixteen factory sets. |
| `app/audio_output.c` | Output stage with the live master effects (RUMBLE, CRUSH, LO/HI ALL). |
| `app/screen.c` | FM1 Open's panel code with small hooks: the LCD palette, the ARRANGE page, the boot screen and button routing. |
| `app/` (rest) | FM1 Open application code: audio, MIDI, projects, samples, presets. |
| `sdk/` | FM1 SDK: build script, engine library, headers, packaging tools, stock V15 recovery image. |
| `web/`, `third_party/` | Browser simulator engine and synth sources. |
| `docs/` | Website, installer page, downloads and screenshots (GitHub Pages). |
| `docs/design/` | Design concept images of every planned screen. |
| `tools/` | Site build (`Make-Site.ps1`), local server (`Serve-Site.ps1`), one-click install (`Install-Local.ps1`). |
| `.github/workflows/` | Cloud build and Pages deployment. |

## How it works

- **Screen.** The ST7789 display (240 × 240, RGB565) is painted in bands 16 rows high. Every area of
  the ARRANGE page keeps a signature of what it shows and is redrawn only when that changes, so the page
  stays light on the CPU while the music plays.
- **Engine access.** The module only uses FM1 Open's public instrument API (`app/instrument.h`): reading
  and replacing sequence steps, per-step gate and probability, track controls, sends and the DX7
  envelope. Nothing in the closed engine is patched.
- **Patterns.** HITS and ROTATE compute a Euclidean pattern from a snapshot of your own steps, so ORIG
  can always bring the original back.
- **Layer presets** are 13-byte recipes (an 8-byte sound: a DX7 factory voice and ADSR overlay, two 808
  kit parts with tune, decay, drive and distortion; and a hit mask, four notes
  and a cycle length) expanded into a normal project row, with seeded velocity, ratchets and chance steps, and
  applied to one track with the engine's own timbre API, so a preset change can be undone.
- **Live effects** run in the audio interrupt from RAM in 32-bit integer arithmetic: two one-pole
  stages per filter, a sample-and-hold crusher, and for RUMBLE a low band fed into two combs at
  11 kHz with a level follower that ducks the tail under the kick.
- **Track symbols** are 12 × 12 one-bit bitmaps in `app/hlv.inc`, drawn as runs of pixels in a 14 × 14
  box. On a hit, the box turns dark and the symbol light.
- **Testing.** A host harness compiles the real `screen.c` against a fake engine with AddressSanitizer
  and UndefinedBehaviorSanitizer, simulates knob turns and button presses, and writes every screen as an
  image. The screenshots in this README come from it.

## Design concepts

`docs/design/` holds a concept image for every screen of the full TRIBAL MIKE interface. They show
where the project is heading. **Only the boot screen and the ARRANGE pages (images 01 and 03–08) are
in the firmware today.** The other screens use FM1 Open's own pages for now.

<table>
<tr>
<td align="center"><img src="docs/design/01-boot-splash.png" width="200" alt="Boot concept"><br><sub>Boot</sub></td>
<td align="center"><img src="docs/design/03-arrange-1-rhythm.png" width="200" alt="Arrange concept"><br><sub>Arrange</sub></td>
<td align="center"><img src="docs/design/13-sound-fm6.png" width="200" alt="Sound FM6 concept"><br><sub>Sound · FM6</sub></td>
<td align="center"><img src="docs/design/16-mixer.png" width="200" alt="Mixer concept"><br><sub>Mixer</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/design/10-patterns-clips.png" width="200" alt="Patterns concept"><br><sub>Patterns · clips</sub></td>
<td align="center"><img src="docs/design/11-song.png" width="200" alt="Song concept"><br><sub>Song</sub></td>
<td align="center"><img src="docs/design/17-fx.png" width="200" alt="FX concept"><br><sub>FX</sub></td>
<td align="center"><img src="docs/design/12-arpeggio-arp-hold.png" width="200" alt="Arpeggio concept"><br><sub>Arpeggio</sub></td>
</tr>
</table>

## Troubleshooting

| Problem | What to do |
|---|---|
| The browser does not find the FM-1 | Close other MIDI apps and installer tabs, switch the FM-1 off and on, reconnect USB and click Connect again. The installer's **Connection details** lists the MIDI ports it found. |
| START is greyed out | The ready check on the installer page says why: wrong browser, page opened as a file, or no build yet. |
| The update stopped halfway | Keep the cable in, power-cycle the FM-1, reconnect and run the installer again with force flash. |
| The installer page says **NOT BUILT** | No build has finished yet. Wait for the cloud build, or build locally with `INSTALL-HYPNOTIC-MIKE.bat`. |
| A knob shows `… ONLY` or `NOT ON DX7` | That parameter does not apply to the selected track's sound source. Pick another track or mode. |
| Patterns reset after power-off | HITS, ROTATE and the edited knob maps are not stored yet; press SAVE to keep the resulting steps. |

## Contributing

Bug reports and ideas are welcome in [Issues](https://github.com/orion-musica/3310_FM-1/issues). For a
bug, please include:

- what you did and what you expected;
- a photo of the screen if you can;
- the build's SHA-256 from the installer page;
- whether you came from stock V15 or FM1 Open.

Pull requests are welcome too. Please keep changes to the ARRANGE module in `app/hlv.inc` and test them
with a cloud build before opening the pull request.

## Credits

- **TRIBAL MIKE:** BULØKE. The code was written together with Claude.
- **FM1 Open:** M-VAVE (珠海笙科智能科技有限公司), the base firmware, SDK and web installer.
- **Third-party components** (Open303, DaisySP, stmlib, MSFA / Dexed, emu2149, SEA codec, jl-misctools
  and others): see [THIRD_PARTY.md](THIRD_PARTY.md).

## License

TRIBAL MIKE's application code is licensed under **GPL-3.0-only with the FM1 SDK linking exception**, like
FM1 Open; see [LICENSE.md](LICENSE.md). The engine in `sdk/lib/libfm1_engine.a` is M-VAVE's binary SDK
under its own terms, and the boot and recovery resources are Apache-2.0; see
[THIRD_PARTY.md](THIRD_PARTY.md). If you share a firmware built from this code, share its source too.

TRIBAL MIKE is a community project. It is not affiliated with or endorsed by M-VAVE or any phone maker.
Installing custom firmware is at your own risk.
