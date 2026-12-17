# Licences

## GazeBoard

Copyright (C) 2026 Don Relyea.

GazeBoard is free software under the GNU Affero General Public License, version 3. The full text is in [LICENSE](LICENSE). You can redistribute it and change it under those terms. If you distribute a binary, or run a modified version as a network service, the AGPL requires you to offer the corresponding source under the same license.

## JUCE

The plugin is built with [JUCE 9.0.6](https://juce.com). JUCE is not stored in this repository. CMake downloads it when you configure the build, or you can point CMake at a local checkout with `-DGAZEBOARD_JUCE_PATH`.

This project uses JUCE under the **GNU AGPLv3** option, the same license as GazeBoard. That is the open-source path, not a paid JUCE seat. A binary built from this tree includes JUCE, so the source you offer with that binary has to include the JUCE pieces under the AGPL as well. JUCE's own terms are at [juce.com/legal/juce-9-licence](https://juce.com/legal/juce-9-licence/).

## Sound

Every factory preset is a set of parameter values in `Source/Dsp/Presets.cpp`. There are no sampled waveforms in the plugin.

The files in `demos/` are rendered by `GazeBoardRender` from a Karplus-Strong guitar phrase written in `Source/RenderMain.cpp`. They are not recordings of anyone's performance and they are not samples from a sample library. They are part of this repository and are covered by the same AGPLv3 terms as the rest of the source. Each before/after pair is peak-normalized together so the louder of the two sits near -1 dBFS. `stack-before.mp3` was rendered from the 1.0 Stack voicing and kept so it can be compared with `stack-after.mp3`.

## Hardware names

Pedal and amp designs are inspired by the hardware described in [docs/RESEARCH_PAGE_SOURCE.txt](docs/RESEARCH_PAGE_SOURCE.txt) and named in [docs/PEDALS.md](docs/PEDALS.md). GazeBoard is not affiliated with, endorsed by, or sponsored by any of those manufacturers. The panel does not use their product names.

## Other tools

- pluginval, used only in CI, is GPL. It is downloaded at build time and is not linked into GazeBoard.
- The macOS workflow uses GitHub Actions, CMake, Ninja, ccache, and ffmpeg.
- The Windows workflow uses GitHub Actions, CMake, and MSVC.
