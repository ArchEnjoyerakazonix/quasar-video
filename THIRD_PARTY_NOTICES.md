# Third-Party Notices

Quasar Video embeds or links against the following third-party components:

## 1. Material Symbols Rounded (Font Subset)
- **File:** `resources/fonts/MaterialSymbolsRounded-subset-lite.ttf`
- **Copyright:** Google LLC
- **License:** Apache License 2.0 (https://www.apache.org/licenses/LICENSE-2.0)
- **Notes:** Subset of Material Symbols Rounded variable font (`FILL` and `wght` axes preserved for UI glyphs).

## 2. libmpv
- **Project:** https://mpv.io/
- **License:** GNU Lesser General Public License v2.1+ (or GPL v2+ depending on build configuration)
- **Usage:** Dynamically linked (`libmpv.so.2`) for hardware-accelerated video decoding and OpenGL FBO rendering.

## 3. Qt 6 (`QtCore`, `QtGui`, `QtWidgets`, `QtQuick`, `QtQuickControls2`, `QtQuick.Effects`, `QtOpenGL`, `QtConcurrent`)
- **Project:** https://www.qt.io/
- **License:** GNU Lesser General Public License v3 (LGPLv3) / GPLv2+
- **Usage:** Dynamically linked UI framework.

## 4. FFmpeg / ffprobe (Optional Runtime / AppImage Bundle)
- **Project:** https://ffmpeg.org/
- **License:** LGPLv2.1+ / GPLv2+
- **Usage:** Optional runtime helper processes (`ffmpeg` for hover timeline frame previews, `ffprobe` for background sidebar duration indexing).
