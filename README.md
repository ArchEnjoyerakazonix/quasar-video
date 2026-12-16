<p align="center">
  <img src="resources/icons/org.quasar.Video.svg" width="96" height="96" alt="Quasar Video Logo"/>
</p>

<h1 align="center">Quasar Video</h1>

<p align="center">
  Folder-first, hardware-accelerated Linux video player built with <strong>C++20</strong>, <strong>Qt 6 Quick</strong>, and <strong>libmpv</strong>.
</p>

<p align="center">
  <img src="resources/screenshots/demo.gif" width="900" alt="Quasar Video — Live Liquid Glass UI, Timeline Thumbnails, and Inspector Demo"/>
</p>

---

## Highlights

- **Smart Folder & Course Library:** Open any nested directory of videos or courses. Non-video files (`.html`, `.pdf`, notes, archives) and empty subfolders are automatically hidden. Uses natural numeric sorting (`1.`, `2.`, ..., `10.`) and includes an instant `MP4 | All` filter, search, and `Unwatched` toggle.
- **Multilingual Lesson Parsing:** Automatically extracts index badges and clean titles across 25+ languages (e.g. `Lesson 03: Intro`, `Шаг 2 – ...`, `Lección 4: ...`, `第3课 ...`, `제3강 ...`).
- **Progress Memory & Seamless Queue:** Saves playback position per video (`~/.local/share/Quasar/quasar-video/state.json`), tracks course completion percentage, probes durations asynchronously via `ffprobe`, and advances smoothly across subfolders.
- **Timeline Frame Previews & Precision Tools:** Floating frame preview thumbnails on scrub hover (`ffmpeg` + LRU cache), A–B loop, frame stepping (`,` / `.`), screenshots (`S`), pitch-preserved speed (`0.25×`–`3.5×`), volume boost up to `200%`, VA-API hardware decoding, and color/aspect controls.
- **Bundled Icons & Distro Agnostic:** Works on **Wayland** and **X11** across Hyprland, GNOME, KDE, Sway, and i3. Embeds a subset of `Material Symbols Rounded` inside the executable so icons work out of the box without installing extra icon font packages. Adapts optionally to `~/.cache/cwal/colors.json` with a built-in dark theme fallback.

---

## Install / Run

### Option 1: End-to-End Linux Install Script (`install.sh`)
Automatically detects your Linux distro (`Arch`, `Debian/Ubuntu`, `Fedora`, `openSUSE`, `Alpine`), checks and installs any missing dependencies, compiles Release C++20, runs tests, installs the binary and `.desktop` launcher, and generates PNG icons (`48`–`512 px`) alongside the scalable SVG icon:
```bash
curl -fsSL https://raw.githubusercontent.com/ArchEnjoyerakazonix/quasar-video/main/install.sh | bash
```
Or inside a cloned repository:
```bash
./install.sh            # installs to ~/.local (no sudo for install step)
./install.sh --system   # installs to /usr/local
```

### Option 2: AppImage (Any x86_64 Linux Distribution)
Download `QuasarVideo-x86_64.AppImage` from **Releases / Actions artifacts**, mark executable, and run:
```bash
chmod +x QuasarVideo-x86_64.AppImage
./QuasarVideo-x86_64.AppImage [folder_or_video_path]
```
Or build an AppImage locally (bundles Qt 6, `libmpv`, and optionally `ffmpeg`/`ffprobe`):
```bash
BUNDLE_FFMPEG=1 ./packaging/appimage/build-appimage.sh
```

### Option 3: Arch Linux (Local PKGBUILD / AUR-ready)
```bash
cd packaging/aur
makepkg -si
```

### Option 4: Manual Build from Source

**Requirements:**
- CMake `>= 3.20`, C++20 compiler (`g++` or `clang++`), Ninja / Make, `pkgconf`
- Qt **6.5+** (`Core`, `Gui`, `Widgets`, `Quick`, `QuickControls2`, `OpenGL`, `Concurrent`, `Quick.Effects`)
- `libmpv` development headers (`mpv`)
- Optional at runtime: `ffmpeg` (`ffmpeg` + `ffprobe` for hover thumbnails and sidebar durations)

**Arch Linux:**
```bash
sudo pacman -S --needed base-devel cmake ninja pkgconf qt6-base qt6-declarative mpv ffmpeg
```

**Fedora:**
```bash
sudo dnf install cmake ninja-build gcc-c++ pkgconf-pkg-config qt6-qtbase-devel qt6-qtdeclarative-devel mpv-libs-devel ffmpeg
```

**Ubuntu 24.10+ / Debian Testing+ (Qt >= 6.5):**
```bash
sudo apt install build-essential cmake ninja-build pkg-config qt6-base-dev qt6-declarative-dev qml6-module-qtquick-effects libmpv-dev ffmpeg
```
*(Note: Ubuntu 24.04 LTS / Debian 12 ship Qt 6.4, which lacks `QtQuick.Effects`; use the AppImage on those systems.)*

**Compile & Install:**
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr/local
cmake --build build -j
sudo cmake --install build
```

---

## Keyboard Shortcuts

| Key | Action |
|---|---|
| `Space` / `K` | Play / Pause |
| `F` / Double-Click | Toggle Fullscreen |
| `Left` / `Right` | Seek ±5s (`Shift`: ±30s, `Ctrl`: ±60s) |
| `J` / `L` | Seek ±10s |
| `Up` / `Down` / Scroll | Volume ±5% (up to 200%) |
| `M` | Mute |
| `[` / `]` / `Backspace` | Speed −0.25× / +0.25× / Reset `1.0×` |
| `N` / `P` (or `PgDn`/`PgUp`) | Next / Previous Video |
| `B` / `Tab` | Toggle Library Sidebar |
| `I` | Cinema Focus Mode |
| `O` | Open Folder |
| `A` | Cycle A–B Loop |
| `,` / `.` | Step Frame Back / Forward |
| `V` | Toggle Subtitles |
| `S` | Save Frame Screenshot (`~/Pictures/Screenshots`) |
| `0`–`9` | Jump to 0%–90% |
| `?` / `H` | Keyboard Shortcuts Overlay |

---

## License

MIT License — see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
