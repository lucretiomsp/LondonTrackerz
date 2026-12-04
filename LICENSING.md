t a# Soft Computing Tracker — Licensing

Copyright (C) 2026 Domenico Cipriani / Soft Computing

This program is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE. See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with
this program (file `LICENSE`). If not, see <https://www.gnu.org/licenses/>.

---

## 1. Scope

The GPLv3 grant above covers all original code and files in this repository
(`Source/`, `cmajorViews/`, `CMakeLists.txt`, `release.sh`, `Packaging/`,
`assets/` and the `Degrader` patch in `cmajorPatches/`), plus the binary
application "Soft Computing Tracker" built from them.

The distributed application is a combined work that also contains the
third-party components listed in `THIRD_PARTY_NOTICES.md`, each under its own
license. All of them are compatible with GPLv3:

| Component | License used here |
|---|---|
| Tracktion Engine | GPLv3 or later (dual GPL/commercial) |
| JUCE 9 framework | AGPLv3 (dual AGPL/commercial) — combined under GPLv3 §13 |
| Cmajor headers, runtime (`libCmajPerformer`), bundled patches | GPLv3 or later (dual GPL/commercial) + Cmajor EULA |
| Other vendored libraries | permissive (MIT, BSD, ISC, zlib, Apache-2.0, BSL-1.0) |

## 2. Selling the application

You may sell copies of Soft Computing Tracker, with or without a charge for
support or warranty (GPLv3 §4). Anyone who obtains a copy, paid or not, has
all the GPLv3 rights: to run, study, modify and redistribute it, including
giving it away for free. No additional restriction may be placed on those
rights (GPLv3 §10).

## 3. Source code offer

The complete Corresponding Source of every released binary is available at:

    https://github.com/lucretiomsp/LondonTrackerz

tagged with the release version, together with:

- the exact Tracktion Engine revision used (commit `be4a6a0c94cc59ebe6f7a0a02373567cb2c01cfb`,
  https://github.com/Tracktion/tracktion_engine) and the local modifications in
  `patches/tracktion_engine-be4a6a0c.patch`;
- JUCE 9.0.5 as vendored inside that Tracktion Engine revision;
- the Cmajor sources (https://github.com/cmajor-lang/cmajor). The bundled
  runtime `libCmajPerformer.dylib` is version 1.0.2616, built by Cmajor Software
  Ltd from `tools/CmajDLL` of that repository;
- the build scripts (`CMakeLists.txt`, `release.sh`).

If a binary is ever distributed without this repository being public, the
distributor must provide the Corresponding Source to every recipient as
required by GPLv3 §6.

## 4. Modifications to third-party code (GPLv3 §5a)

- **Tracktion Engine** — modified by Domenico Cipriani, November–December 2026:
  - `playback/graph/tracktion_EditNodeBuilder.cpp`: mono plugins on stereo
    tracks get an L+R input and their output copied to both channels
    (marked `[LondonTracker patch]`); brace-initialisation fixes for Xcode 15 clang.
  - `model/export/tracktion_Archive.cpp`: brace-initialisation fix.
  Full diff: `patches/tracktion_engine-be4a6a0c.patch`.
- **Cmajor headers** — at build time `CMakeLists.txt` copies `include/cmajor`
  into the build tree and patches the copy (runtime library search path in
  `cmaj_JUCEPlugin.h`, `initialiseDLL()`, and a resource-override hook in
  `readJavascriptResource()`). The patch commands are in `CMakeLists.txt`.
- **Cmajor generic patch view** — `cmajorViews/generic-patch-view.js` replaces
  Cmajor's `cmaj-generic-patch-view.js` and is a derivative of it.

## 5. Additional terms (GPLv3 §7)

As permitted by GPLv3 §7(e), this license does not grant any right to use the
names "Soft Computing" and "Soft Computing Tracker" or the Soft Computing logo
(`assets/SoftComputing-logo*.png`, `assets/AppIcon.png`) as trademarks.
Modified versions distributed by others must use a different name and logo
(GPLv3 §7(c): they must be marked as different from the original version).

"Cmajor" is a trademark of Cmajor Software Ltd, used under §1.5 of the Cmajor
EULA to identify that this application is built with Cmajor. "Tracktion" and
"JUCE" are trademarks of their respective owners. "Pro-53" is a trademark of
Native Instruments; the bundled Pro54 patch is Cmajor Software Ltd's example
port and is not affiliated with Native Instruments. "TX81Z" is a Yamaha
product name, used descriptively.
