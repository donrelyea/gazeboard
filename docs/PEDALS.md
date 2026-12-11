# Pedals

The panel uses generic names. This page is the only place the hardware inspirations are written down. Nothing here is a claim that the DSP is a model of a schematic, a measurement, or a sampled unit. Knob ranges on the factory presets are voiced by ear unless [PRESETS.md](PRESETS.md) says otherwise.

GazeBoard is not affiliated with any manufacturer named below.

| Panel name | Category | Inspired by | Why it is here |
| --- | --- | --- | --- |
| Squeeze | Comp | Ibanez CP-9 and Origin Cali76, as Andy Bell described an always-on compressor and a warm boost | Sustain, level, blend, attack, release, and a tilt |
| Lift | Boost | MXR Micro Amp | Clean gain and a tilt, meant to stay out of the way |
| Muffin Fuzz | Fuzz | Electro-Harmonix Big Muff Pi | Two soft-clip stages, a mid scoop at the centre of Tone, level |
| Bender Fuzz | Fuzz | Vox Tone Bender and the Roger Mayer octave/active pair Alan Moulder remembered | Asymmetric clip, an octave blend, and a gate that shuts the decay |
| Rodent | Distortion | ProCo RAT | Hard clip into a low-pass filter |
| Screamer | Overdrive | Boss SD-1 and Ibanez Tube Screamer | Mid-hump into a soft clip, with some clean signal left in |
| Companion | Fuzz | Shin-ei 8Tr fuzz, the harsh trebly fuzz William Reid used on Psychocandy | High gain, a treble tilt, and a sputter gate |
| Dive | Pitch | DigiTech Whammy | Interval, mix, a momentary treadle, and a down-only switch |
| Detune | Pitch | Lexicon pitch at +10 and −10 cents, as Robin Guthrie described it | Stereo cents, left down and right up |
| Glide | Pitch | Kevin Shields' tremolo-arm bend: slow, downward, then a short return | Depth, time, mix. It is a pitch bend, not a sample of an arm |
| Ensemble | Modulation | Boss CE-2 | Stereo chorus |
| Dimension | Modulation | Roland Dimension D | Four spacings of a wider, slower chorus, with a darker top |
| Jet | Modulation | Boss BF-2, including the feedback Guthrie ran until it oscillated | Rate, depth, feedback up to self-oscillation, mix |
| Phaser | Modulation | The small phasers on the Slowdive and Hum boards (TC, Yamaha, MXR) | Four allpass stages |
| Wobble | Modulation | Tremolo and vibrato, including the Dunlop Rotovibe's two jobs | Mode chooses tremolo or vibrato |
| Pan Trem | Modulation | Boss PN-2 | Mode chooses a stereo pan or a mono tremolo |
| Digital | Delay | Boss DD-3 | Clean repeats, tempo sync, feedback that can run away, and a hold |
| Tape Echo | Delay | Roland RE-201 / Boss RE-20 | Filtered repeats, wow and flutter, sync, and a hold |
| Reverse Room | Reverb | Yamaha SPX90 reverse program | Block-reversed tank. Mix goes to 100% wet. See below |
| Gated Reverse | Reverb | SPX90 gated reverse, and the gated reverse Huw Price described | The swell is cut at the end of the grain |
| Bloom | Reverb | Alesis Midiverb II / III | The tail opens after the pick, with a darker, coarser top |
| Dark Vast | Reverb | Eventide Space "Black Hole", Andy Bell's shoegaze reverb | Long, dark, wide, slow modulation |
| Soft Focus | Reverb | Yamaha FX500 soft-focus / lush strings kind of patch | Reverb with a chorus on the wet path |
| Stack | Amp | Marshall JCM800-style head, the amp Shields fed the reverse into | Place it anywhere. Softer asymmetric clip, bass left intact into the clip, a low-mid bump, a speaker resonance near 115 Hz, and a cab low-pass near 4.8 kHz |
| Combo | Amp | Vox AC30 / AC15 chime, and the clean Fender twins in the 1990s diagrams | Less gain, a bright top, a cut control |
| Graphic | EQ | Boss GE-7 | 100, 200, 400, 800, 1.6k, 3.2k, 6.4k Hz, plus level |

## Reverse reverb

Reverse Room is the identity of the Shields preset. The tank is recorded in blocks and played backwards with two overlapped grains, so a decaying tail becomes a swell. The dry note inside that pedal is delayed by twice the reverse time so the swell can lead into the note. The plugin reports that delay as latency. A host that compensates delay will line the swell up with the other tracks. Fully wet is allowed: the dry path is scaled by the mix knob down to silence.

The room size, liveness, and pre-delay numbers that circulate from a hobbyist video are not used as if Shields published them. He described the reverse program at full mix. Those other knobs are voiced.

## What is always on

Drive and amp stages run at 2x oversampling. Their latency is reported and stays put while the pedal is on the board, including when it is bypassed, so the bypass crossfade stays aligned. Pitch pedals (Dive, Detune, Glide) report a fixed 2048-sample delay. Delay and the non-reverse reverbs do not delay the dry path.

Changing the order, or changing which pedal sits in a slot, fades the output through silence for about 12 ms and then comes back. That is so a delay line is not crossfaded against a different algorithm. Bypass of a single pedal is a short gain crossfade, about 8 ms.

A safety soft clip is always on the output. The Safety Limit switch tightens the ceiling. Feedback in the delays and the flanger is saturated so self-oscillation stays finite. Denormals are flushed.

## Dual paths

Split Paths runs every Series pedal first, then Path A and Path B in parallel, then mixes them with A/B. The shorter path is delayed to match the longer one. Catherine Wheel uses this for two amps. With Split off, every slot is series and the path menu is ignored.
