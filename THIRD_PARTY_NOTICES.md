# Third-party notices

## Credits and acknowledgements

Xenia Dashboard 2.0 is built on Xiboca, a modified version of
[ORION Media Center](https://github.com/XeN-Made/Orion-Media-Center),
Copyright (C) 2026 BlackBearReloaded, GPL-3.0-or-later. Changed by mfrafael
since December 12, 2026, under the same licence; ORION's copyright lines stay
in its files. The rendering kit, the sound mixer and the shared sound effects
come from [ProsperoPuzzles](https://github.com/blackbearreloaded/ProsperoPuzzles)
and ProsperoEden, both by BlackBearReloaded.

The launcher of version 1.x grew from
[OrthoDad38/NXE](https://github.com/OrthoDad38/NXE). Parts of `core/` follow
[Xenia Manager](https://github.com/xenia-manager/xenia-manager)
(`core/LICENSE.xenia-manager`).

The shape shader follows signed-distance functions published by
[Inigo Quilez](https://iquilezles.org/articles/distfunctions2d/) (MIT).

## Xbox 360 dashboards

`assets/looks/`, `assets/boot/`, `assets/boot-kinect/`, `assets/previews/` and the sets `blades`,
`nxe` and `kinect` in `assets/audio/sfx/` hold pictures, scenes, sounds and
opening videos of the Xbox 360's dashboards (2.0.6717, 2.0.7371, 2.0.13604
and 2.0.15574), some redrawn larger. They are Copyright (C) Microsoft
Corporation, are **not** under this project's licence, and nobody has given
permission to publish them. Xbox and Xbox 360 are trademarks of Microsoft;
PlayStation is of Sony Interactive Entertainment. This project is not
affiliated with or endorsed by either.

Most were extracted from the dashboards' files by ThatsAll-Folks, in
[360dasharchive](https://github.com/ThatsAll-Folks/360dasharchive), which
states no licence of its own.

## Dashboard background music

`assets/music/dashboard-music.ogg`, as 1.x had it, is converted to Ogg Vorbis
from the video [XBOX 360 Dashboard Music - Menu Music - Avatar
Music](https://www.youtube.com/watch?v=wM_R2bnZakY), uploaded by cristiano
narita. The recording stays with its owners and is not under this project's
licence.

## Fonts and font baking

| Typeface | Files | Copyright | Licence |
| --- | --- | --- | --- |
| Inter Regular, SemiBold | `third_party/fonts/Inter-*.ttf` | (c) 2016 The Inter Project Authors | SIL Open Font License 1.1 (`Inter-LICENSE.txt`) |
| Selawik Regular, SemiBold | `third_party/fonts/Selawik-*.ttf` | (c) 2015 Microsoft Corporation | SIL Open Font License 1.1 (`Selawik-LICENSE.txt`) |
| MC360 | `third_party/fonts/MC360.ttf` | Unknown | **Unknown** (`MC360-LICENSE.txt`); shipped since 1.x |

`assets/fonts/*.huifont` are distance-field renderings of these typefaces
produced by `tools/bake-fonts.sh`; the licence texts ship beside them.

The baker uses [stb_truetype](https://github.com/nothings/stb)
(`third_party/stb/stb_truetype.h`, public domain or MIT).

## Sound effects

`assets/audio/sfx/shared/*.wav`, for what a dashboard had no sound for, are
sound effects of ProsperoEden, generated for that project with ElevenLabs Sound
Effects v2, Copyright (C) 2026 BlackBearReloaded, under the project licence.
The other sets are the dashboards' own (above).

## Decoders built into the app

- [stb](https://github.com/nothings/stb) (`src/third_party/stb/`, public domain
  or MIT): Ogg Vorbis, PNG and JPEG.
- [LibAtrac9](https://github.com/Thealexbarney/LibAtrac9), Copyright (c) 2018
  Alex Barney, MIT (`src/third_party/libatrac9/LICENSE`).

## What the packages carry

| Component | In | Licence |
| --- | --- | --- |
| [Node.js](https://nodejs.org/) 22 | AppImage, Windows | MIT (`node/LICENSE` in the Windows folder) |
| [SDL](https://libsdl.org/) 3 | AppImage, Windows | zlib |
| [curl](https://curl.se/) (libcurl for Windows, with its dependencies) | Windows | curl licence and those of its parts |
| [Mozilla's CA list](https://curl.se/docs/caextract.html) (`cacert.pem`) | Windows | MPL 2.0 |
| [7-Zip](https://www.7-zip.org/) (`7za.exe`), Copyright (C) Igor Pavlov | Windows | GNU LGPL 2.1-or-later |
| [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) runtime, linked in | Windows | Apache-2.0 WITH LLVM-exception, MinGW-w64's own |
| [NSIS](https://nsis.sourceforge.io/) stub | Windows installer and portable | zlib |

## Host test dependency

The unit tests download [GoogleTest](https://github.com/google/googletest)
(BSD-3-Clause) into `.deps/`; it is not part of the app.
