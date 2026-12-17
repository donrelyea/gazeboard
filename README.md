# GazeBoard

Version 1.1. The Stack amp is voiced darker and heavier than 1.0, and every factory board ends with a flat graphic EQ.

GazeBoard is a shoegaze guitar pedalboard for Reason and any other host that loads a VST3 or Audio Unit effect. Twelve slots each hold any pedal. You can bypass them, drag them into a new order, split the end of the chain across two paths, and recall the chains documented for the bands in the research notes.

The panel is labeled **GazeBoard**. The name in the host is GazeBoard. It is built for Reason Studios on macOS, which loads VST3 effects as rack devices.

Pedal and amp designs are inspired by the hardware in [docs/RESEARCH_PAGE_SOURCE.txt](docs/RESEARCH_PAGE_SOURCE.txt). They are not affiliated with, endorsed by, or sponsored by any manufacturer. The panel uses generic names. The map from those names to the hardware is only in [docs/PEDALS.md](docs/PEDALS.md).

The program is free software under the GNU Affero General Public License v3. The full text is in [LICENSE](LICENSE). JUCE is used under that same AGPLv3 option. Notes on that, and on the synthesized demos, are in [LICENSES.md](LICENSES.md). Factory presets and how much of each one is actually documented are in [docs/PRESETS.md](docs/PRESETS.md).

![GazeBoard, Init](docs/screenshots/board-init.png)

![Shields Reverse](docs/screenshots/board-shields.png)

![Guthrie Garlands](docs/screenshots/board-guthrie.png)

## Downloads / Testing

macOS universal and Windows x64 builds are published on
[GitHub Releases](https://github.com/donrelyea/gazeboard/releases/latest).
The files are public. A GitHub account is not required.

- **macOS:** `GazeBoard-macOS-universal.zip` (VST3, Audio Unit, and the standalone app).
  Install the VST3 as in [Install in Reason](#install-in-reason).
- **Windows x64:** `GazeBoard-Windows-x64.zip`. Copy `GazeBoard.vst3` to
  `C:\Program Files\Common Files\VST3\` and rescan plug-ins in the DAW.
  `GazeBoard.exe` in that zip is the standalone app. `INSTALL-WINDOWS.txt`
  in the zip repeats these steps.

Each push and pull request also uploads the same zips as workflow artifacts.

## The board

Twelve slots, two rows of six. Each slot is one pedal: a footswitch, an LED that lights when the pedal is on, and the knobs for that type. Click the name to pick a pedal. Drag the name to another slot to swap their places in the chain. Right-click for remove, swap with the next pedal, and Series / Path A / Path B. The small × removes the pedal.

Cables are drawn in the current order. Series cables are tan. Path A is red. Path B is blue.

The default order matches the research block list: comp, drive, pitch, modulation, delay, reverb, amp, then the graphic. Init loads that order with gentle settings.

**Wall** puts reverb before drive and before the amp, which is the Kevin Shields order (reverse reverb into the amp that makes the distortion). Wall does not rewrite knob values or the Position lanes. It changes the sort. Turn Wall off to drag your own order. While Wall is on, dragging is ignored so the sort is not fighting the mouse.

**Split** runs every Series pedal first, copies the signal, runs Path A and Path B in parallel, and mixes them with A/B. The shorter path is delayed so the two sides line up. Use it for two amps. With Split off, every slot is series. A graphic EQ is always after that mix, so it is the last thing in the chain.

The Stack amp keeps the same knobs. The fixed voicing around them is heavier: bass reaches the clipper, the clip is softer and a little asymmetric, there is more low-mid and a speaker bump near 115 Hz, and a cab low-pass near 5.4 kHz takes the edge off the top.

Drive and amp stages are oversampled 2x. Dive, Detune, Glide, Reverse Room, and Gated Reverse report latency, and the dry path inside those pedals is delayed to match. Other pedals leave the dry path immediate. Reordering, and changing which pedal a slot is, fades the output through silence for about 12 ms so the swap does not click. Bypass is a short crossfade, about 8 ms. A soft clip is always on the output. Safety Limit tightens it. Feedback that can self-oscillate (delays, Jet) is saturated so it stays finite.

## Presets

The menu is previous, category, name, next, then a text field and Save, Rename, Delete, Import, Export.

Factory programs are Init, the generic boards (Wall of Sound, Dream Pop Shimmer, Glide, Fuzz Gate Chug), and the signature chains (Shields, both 1993 Slowdive diagrams, Ride, Lush, Chapterhouse, both Guthrie chains, Mary Chain, Swervedriver, Catherine Wheel, DIIV, Alcest, Hum, an ambient layer, and the Slowdive reunion photo). Sources and confidence are in [docs/PRESETS.md](docs/PRESETS.md).

Save writes the order and every knob to `~/Music/GazeBoard/Presets/<name>.gazeboard`. Rename and Delete only touch those files. Import and Export use the same text format anywhere you point them. The host session stores the same parameter values, so a song recalls the board without that folder.

## Automation in Reason

The parameter list is fixed. It does not grow or shrink when you add, remove, or reorder pedals, and reordering does not move a knob onto a different lane.

Globals:

| ID | Name |
| --- | --- |
| `in_db` | Input Gain |
| `out_db` | Output Gain |
| `width` | Stereo Width |
| `ab_mix` | Path Mix |
| `wet_hp` | Wet Low Cut |
| `wet_lp` | Wet High Cut |
| `split` | Split Paths |
| `wall` | Wall Order |
| `limit` | Safety Limit |

Each slot `N` from 1 to 12 has:

| ID | Name | What stays put |
| --- | --- | --- |
| `sN_type` | Slot N Type | Which pedal the slot is |
| `sN_bypass` | Slot N Bypass | The footswitch |
| `sN_path` | Slot N Path | Series, Path A, or Path B |
| `sN_pos` | Slot N Position | Where the slot sits in the chain |
| `sN_k1` … `sN_k8` | Slot N, then the pedal's control name | The eight knobs |

There are 9 globals and 12 slots of 12 parameters, 153 in total. The unit tests check that this count does not change, that the ids are unique, and that swapping two Position values swaps the processing order without changing knob values or knob ids.

The host name of a knob follows the pedal in that slot. Slot 3 on a Reverse Room shows Slot 3 Decay, Slot 3 Mix, and so on, with the unit in the label. The id stays `s3_k2`. If Reason caches the name from when you inserted the device, the lane is still the same id. Changing the pedal does not retarget the lane. Choosing a pedal from the panel loads that pedal's default knob settings into those same lanes. Automating Type from the host switches the algorithm and leaves the knob values where they are, so a recorded knob lane is not overwritten by the type change.

Position is the order. Swapping two pedals on the board swaps those two Position values and nothing else. Wall does not write Position. It sorts reverb ahead of drive and amp while it is on.

1. Put GazeBoard on a Mix Channel or an audio track and give that device a sequencer track.
2. In the sequencer, open the automation lane's parameter menu. The names are Input Gain, Wall Order, Slot 1 Bypass, Slot 4 Mix, and the rest.
3. Draw or record. Knobs glide inside the block, about 15–20 ms. Footswitches crossfade in about 8 ms. A reorder fades through a short silence, about 12 ms, then returns.

Shift, Ctrl, or Command while dragging a control is fine adjust. Double-click resets that control. Tooltips draw over the panel and do not move the modules.

Wet Low Cut and Wet High Cut sit on the wet path of the delays and reverbs. Stereo Width is mid/side at the output, after the chain.

## Install in Reason

1. Copy `GazeBoard.vst3` to `~/Library/Audio/Plug-Ins/VST3/`.
   The system folder `/Library/Audio/Plug-Ins/VST3/` also works.
   The Audio Unit, if you want it in another host, goes in
   `~/Library/Audio/Plug-Ins/Components/`.
2. In Reason, open **Reason > Preferences > Folders** and make sure
   `~/Library/Audio/Plug-Ins/VST3` (or the system VST3 folder) is listed and
   ticked. Reason scans VST3 on launch.
3. Quit and relaunch Reason. GazeBoard shows up as an effect under **Relyea**,
   with a VST3 badge.

### As an insert

Select the Mix Channel or the audio track. In the rack device, click an empty
slot in the **Insert FX** section and choose GazeBoard. It can also sit between
two rack devices as an ordinary effect: create it from the browser and wire
the output of the previous device into it.

### As a send

Open the Main Mixer. In the send-effect row, click an empty send and choose
GazeBoard, then turn up that send on the channels that should hit it. Fully wet
reverse and the long reverbs are the ones that want a send. If the send browser
does not list the VST, create GazeBoard on its own Mix Channel and use that
channel as a return.

Reason's delay compensation sees the latency the plugin reports. Reverse Room
and Gated Reverse report twice the reverse time, because the swell is a block
played backwards. Dive, Detune, and Glide report 2048 samples. Each drive or
amp on the board adds the 2x oversampler. A bypassed pedal of those types keeps
the same latency so the crossfade stays aligned.

### Unsigned builds

CI uploads an unsigned plugin unless the signing secrets below are set. macOS
will quarantine that download. In Terminal:

```bash
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/GazeBoard.vst3
```

Do the same for the `.component` and the `.app` if you copied those over too.
You only need this for an unsigned zip. A stapled Developer ID build does not.

The standalone app is `GazeBoard.app`. It has the same panel. Play audio into it.

## Build

JUCE 9.0.6 is fetched by CMake and used under the GNU AGPLv3, the same license as this repository. See [LICENSE](LICENSE) and [LICENSES.md](LICENSES.md).

Linux (tests, the renderer, VST3, and the standalone):

```bash
sudo apt-get install -y cmake ninja-build g++ pkg-config \
  libfreetype6-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev \
  libxext-dev libxcomposite-dev libgtk-3-dev libasound2-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/GazeBoardRender --demos demos
```

Pass `-DGAZEBOARD_JUCE_PATH=/path/to/JUCE` to skip the download. Pass
`-DGAZEBOARD_BUILD_PLUGIN=OFF` to build only the engine tests.

macOS universal (arm64 + x86_64), deployment target 11.0:

```bash
cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build --parallel
```

Products land under `build/GazeBoard_artefacts/Release/`:

- `VST3/GazeBoard.vst3`
- `AU/GazeBoard.component`
- `Standalone/GazeBoard.app`

Windows x64, Release, with the Visual Studio generator:

```bat
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Products land under `build/GazeBoard_artefacts/Release/`:

- `VST3/GazeBoard.vst3`
- `Standalone/GazeBoard.exe`

## Tests

`GazeBoardTests` does not link JUCE. It checks that the parameter table is 153 ids, unique, with defaults inside range, and that preset 0 matches those defaults. It checks that swapping two Position values changes the processing order and does not change knob values or the id of `s3_k1`. It checks that Wall places the reverb before the drive and the amp without changing knob values.

On the audio path it checks silence in for silence out on every factory preset, a flat graphic that stays near unity, a clipped drive with a lower crest than a sine, a Dive one octave down, a Reverse Room swell that is louder late in the reverse window than early and quiet at the start, a bypass and a reorder with no large sample jump, a limiter holding a hot signal under the ceiling, oversampler DC gain, a tempo-synced quarter note at 120 bpm, preset text round-trip, and random boards that stay finite.

## CI

`.github/workflows/macos.yml` runs on every push and pull request. It builds
the universal VST3, AU, and standalone app, runs the unit tests, renders the
audition demos, runs [pluginval](https://github.com/Tracktion/pluginval) 1.0.4
at strictness 5 (GUI fuzzing skipped), and uploads `GazeBoard-macOS-universal.zip`.

`.github/workflows/windows.yml` builds the Release x64 VST3 and standalone
with MSVC, runs the unit tests, runs pluginval 1.0.4 at the same strictness,
and uploads `GazeBoard-Windows-x64.zip` (the plug-in, the standalone exe when
it was built, this README, `LICENSES.md`, and `INSTALL-WINDOWS.txt`).

`.github/workflows/release.yml` runs when a `v*` tag is pushed, and from a
manual dispatch that names a tag. It builds both zips and publishes them on
the GitHub Release for that tag. The macOS build uses the same signing and
notarizing step as the macOS workflow.

Download a CI zip from the workflow run's **Artifacts** section. The macOS zip
contains the plugin bundles, `demos/`, and this README. Tester downloads that
do not need a GitHub account are on the Releases page linked above.

JUCE sources are cached between runs. On macOS the compile uses ccache when it
is installed. The macOS job is capped at 60 minutes and builds with three
parallel jobs. The Windows job is capped at 90 minutes.

### Signing secrets

The sign-and-notarize step runs only when all of these repository secrets
exist. If any are missing, the artifact is unsigned and still usable after
the `xattr` command above.

| Secret | What it is |
| --- | --- |
| `MACOS_CERT_P12_BASE64` | Base64 of a Developer ID Application `.p12` |
| `MACOS_CERT_PASSWORD` | Password for that `.p12` |
| `APPLE_API_KEY_P8_BASE64` | Base64 of the App Store Connect API `.p8` key |
| `APPLE_API_KEY_ID` | The key's Key ID |
| `APPLE_API_ISSUER_ID` | The issuer ID shown above the keys |
| `APPLE_TEAM_ID` | The 10-character Team ID |

## Demos

`demos/` holds before/after MP3s of a Karplus-Strong guitar phrase, generated for this repository and covered by the AGPL. See [LICENSES.md](LICENSES.md). The pairs are Shields Reverse, Slowdive Savill, Guthrie Garlands, Ride Bell, Mary Chain, Glide, and Fuzz Gate Chug. `stack-before.mp3` is the 1.0 Stack voicing and `stack-after.mp3` is the 1.1 voicing, same guitar and the same knob values.
