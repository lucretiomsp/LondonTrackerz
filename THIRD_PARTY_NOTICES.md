# Third-Party Notices

Soft Computing Tracker includes the following third-party software. License
texts are in the `licenses/` folder (shipped inside the app at
`Contents/Resources/Licenses`).

## Tracktion Engine
Copyright (C) Tracktion Software Corporation. GPLv3 or later.
https://github.com/Tracktion/tracktion_engine — `licenses/TracktionEngine-LICENSE.md`, `LICENSE`.
Modified; see `LICENSING.md` §3 and `patches/`.

Vendored in Tracktion Engine:
- CHOC — Copyright (C) Julian Storer. ISC. `licenses/choc-LICENSE.md`
- crill — Copyright (C) Timur Doumler, Fabian Renn-Giles. Boost Software License 1.0. `licenses/crill-LICENSE.txt`
- libsamplerate — Copyright (C) Erik de Castro Lopo. BSD-2-Clause.
- magic_enum — Copyright (C) Daniil Goncharov. MIT.
- rpmalloc — Mattias Jansson. Public domain / MIT.
- rigtorp (SPSCQueue/MPMCQueue) — Copyright (C) Erik Rigtorp. MIT.
- tl::expected — Sy Brand. CC0 1.0.

## JUCE 9.0.5
Copyright (C) Raw Material Software Limited. AGPLv3 (used under AGPLv3, combined
with this GPLv3 work as allowed by GPLv3 §13 / AGPLv3 §13).
`licenses/JUCE-LICENSE.md`, `licenses/AGPL-3.0.txt`.

JUCE's vendored dependencies (full inventory with versions and locations in
`licenses/JUCE.spdx.json`), among them, as compiled into this app:
- zlib — Zlib license
- FLAC, libogg, libvorbis, Opus — Xiph.Org Foundation, BSD-3-Clause
- libpng — libpng-2.0; jpeglib — IJG; libwebp — BSD-3-Clause
- HarfBuzz — MIT; SheenBidi — Apache-2.0; LunaSVG, PlutoVG — MIT
- VST3 SDK 3.8.0 — Copyright (C) 2025 Steinberg Media Technologies GmbH, MIT. `licenses/VST3_SDK-LICENSE.txt`
  (VST is a registered trademark of Steinberg Media Technologies GmbH.)
- AudioUnitSDK — Apple, Apache-2.0
- QuickJS — Fabrice Bellard, Charlie Gordon, MIT
- Box2D — Zlib; CHOC — ISC

## Cmajor
Copyright (C) 2024 Cmajor Software Ltd. GPLv3 or later (dual GPL/commercial),
binary runtime additionally under the Cmajor EULA (commercial distribution
inside applications permitted by EULA §1.3).
https://github.com/cmajor-lang/cmajor — `licenses/Cmajor-LICENSE.md`, `licenses/Cmajor-EULA.md`.

- Cmajor API/helper headers (modified at build time, see `LICENSING.md` §3)
- `libCmajPerformer.dylib` 1.0.2616 (Contents/Frameworks), on Windows
  `CmajPerformer.dll` 1.0.2616 (next to the exe), includes LLVM
  (Apache-2.0 with LLVM exception)
- Windows only: `msvcp140.dll`, `vcruntime140.dll`, `vcruntime140_1.dll`, which
  `CmajPerformer.dll` needs — (C) Microsoft, Visual C++ Redistributable files
- Bundled patches in Contents/Resources/CmajorPatches, all Copyright (C) 2024
  Cmajor Software Ltd, GPLv3: **Pro54**, **TX81Z**, **StereoDelay**
- Generic patch view (Contents/Resources/CmajorViews) — derived from Cmajor's
  `cmaj-generic-patch-view.js`, GPLv3

## Soft Computing
- **Degrader** patch — generated with Faust 2.78.1 from Pharo/Phausto by Soft
  Computing; GPLv3 or later as part of this project. (Faust-generated code is
  owned by the author of the Faust source.)
