#!/usr/bin/env bash
set -euo pipefail

# Quasar Video — End-to-End Linux Installer
# Detects OS/distro, checks & installs missing build/runtime dependencies,
# builds in Release mode, runs tests, installs binary + desktop entry,
# and generates multi-resolution PNG + SVG icons into the hicolor icon theme.

REPO_URL="${QUASAR_VIDEO_REPO:-https://github.com/ArchEnjoyerakazonix/quasar-video.git}"
BRANCH="${QUASAR_VIDEO_BRANCH:-main}"
APP_ID="org.quasar.Video"

PREFIX="${HOME}/.local"
SYSTEM_INSTALL=0
SKIP_DEPS=0
SKIP_TESTS=0
AUTO_YES=0

c_reset=$'\033[0m'
c_bold=$'\033[1m'
c_cyan=$'\033[36m'
c_green=$'\033[32m'
c_yellow=$'\033[33m'
c_red=$'\033[31m'

info()  { printf "%s[quasar-video]%s %s\n" "${c_cyan}${c_bold}" "${c_reset}" "$*"; }
ok()    { printf "%s[ok]%s %s\n" "${c_green}${c_bold}" "${c_reset}" "$*"; }
warn()  { printf "%s[warn]%s %s\n" "${c_yellow}${c_bold}" "${c_reset}" "$*"; }
err()   { printf "%s[error]%s %s\n" "${c_red}${c_bold}" "${c_reset}" "$*" >&2; }

usage() {
  cat <<'EOF'
Quasar Video End-to-End Installer

Usage:
  ./install.sh [options]
  curl -fsSL https://raw.githubusercontent.com/ArchEnjoyerakazonix/quasar-video/main/install.sh | bash

Options:
  --system          Install into /usr/local (uses sudo if needed)
  --prefix <dir>    Custom install prefix (default: ~/.local)
  --skip-deps       Skip OS dependency detection/installation
  --skip-tests      Skip running ctest after compilation
  -y, --yes         Do not prompt before installing missing system packages
  -h, --help        Show this help message
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --system)     SYSTEM_INSTALL=1; PREFIX="/usr/local"; shift ;;
    --prefix)     PREFIX="$2"; shift 2 ;;
    --skip-deps)  SKIP_DEPS=1; shift ;;
    --skip-tests) SKIP_TESTS=1; shift ;;
    -y|--yes)     AUTO_YES=1; shift ;;
    -h|--help)    usage; exit 0 ;;
    *)            err "Unknown option: $1"; usage; exit 2 ;;
  esac
done

run_priv() {
  if [[ "$(id -u)" -eq 0 ]]; then
    "$@"
  elif command -v sudo >/dev/null 2>&1; then
    sudo "$@"
  elif command -v doas >/dev/null 2>&1; then
    doas "$@"
  else
    err "Root privileges required to run: $*"
    exit 1
  fi
}

# 1. Detect Linux distro
DISTRO_ID="unknown"
DISTRO_LIKE=""
DISTRO_PRETTY="$(uname -s)"
if [[ -r /etc/os-release ]]; then
  # shellcheck disable=SC1091
  source /etc/os-release
  DISTRO_ID="${ID:-unknown}"
  DISTRO_LIKE="${ID_LIKE:-}"
  DISTRO_PRETTY="${PRETTY_NAME:-$DISTRO_ID}"
fi

detect_family() {
  local combined=" ${DISTRO_ID,,} ${DISTRO_LIKE,,} "
  case "${combined}" in
    *" arch "*|*" cachyos "*|*" endeavouros "*|*" manjaro "*|*" garuda "*|*" artix "*)
      echo "arch" ;;
    *" ubuntu "*|*" debian "*|*" pop "*|*" linuxmint "*|*" zorin "*|*" elementary "*|*" neon "*)
      echo "debian" ;;
    *" fedora "*|*" nobara "*|*" rhel "*|*" rocky "*|*" almalinux "*|*" centos "*)
      echo "fedora" ;;
    *" opensuse "*|*" suse "*|*" sles "*)
      echo "opensuse" ;;
    *" alpine "*)
      echo "alpine" ;;
    *" nixos "*)
      echo "nixos" ;;
    *)
      echo "unknown" ;;
  esac
}

FAMILY="$(detect_family)"
info "Detected OS: ${DISTRO_PRETTY} (family: ${FAMILY}, arch: $(uname -m))"

# 2. Check existing build & runtime dependencies
qt6_cmake_found() {
  local mod="$1"
  local roots=(
    "/usr/lib/cmake"
    "/usr/lib64/cmake"
    "/usr/lib/x86_64-linux-gnu/cmake"
    "/usr/lib/aarch64-linux-gnu/cmake"
    "/usr/local/lib/cmake"
  )
  for r in "${roots[@]}"; do
    if [[ -f "${r}/Qt6${mod}/Qt6${mod}Config.cmake" ]] || [[ "${mod}" == "Base" && -f "${r}/Qt6/Qt6Config.cmake" ]]; then
      return 0
    fi
  done
  return 1
}

qt6_version_string() {
  local out=""
  for f in /usr/lib*/cmake/Qt6/Qt6ConfigVersion.cmake /usr/lib/*-linux-gnu/cmake/Qt6/Qt6ConfigVersion.cmake /usr/local/lib/cmake/Qt6/Qt6ConfigVersion.cmake; do
    if [[ -f "$f" ]]; then
      out="$(sed -n 's/^set(PACKAGE_VERSION "\([^"]*\)".*/\1/p' "$f" | head -n1)"
      if [[ "$out" =~ ^[0-9]+\.[0-9]+ ]]; then
        echo "$out"
        return 0
      fi
    fi
  done
  for bin in qmake6 qmake-qt6 qtpaths6 qtpaths-qt6; do
    if command -v "${bin}" >/dev/null 2>&1; then
      out="$("${bin}" -query QT_VERSION 2>/dev/null || "${bin}" --query QT_VERSION 2>/dev/null || true)"
      if [[ "$out" =~ ^[0-9]+\.[0-9]+ ]]; then
        echo "$out"
        return 0
      fi
    fi
  done
}

check_missing_deps() {
  MISSING_REASONS=()
  command -v git >/dev/null 2>&1 || MISSING_REASONS+=("git")
  command -v cmake >/dev/null 2>&1 || MISSING_REASONS+=("cmake")
  if ! command -v g++ >/dev/null 2>&1 && ! command -v clang++ >/dev/null 2>&1; then
    MISSING_REASONS+=("C++20 compiler (g++ / clang++)")
  fi
  if ! command -v ninja >/dev/null 2>&1 && ! command -v make >/dev/null 2>&1; then
    MISSING_REASONS+=("build tool (ninja / make)")
  fi
  command -v pkg-config >/dev/null 2>&1 || command -v pkgconf >/dev/null 2>&1 || MISSING_REASONS+=("pkg-config")

  if ! command -v pkg-config >/dev/null 2>&1 || ! pkg-config --exists mpv 2>/dev/null; then
    MISSING_REASONS+=("libmpv development headers (mpv)")
  fi

  if ! qt6_cmake_found Base || ! qt6_cmake_found Quick || ! qt6_cmake_found QuickControls2; then
    MISSING_REASONS+=("Qt 6 development packages (Core, Gui, Widgets, Quick, QuickControls2, OpenGL, Concurrent)")
  fi

  command -v ffmpeg >/dev/null 2>&1 && command -v ffprobe >/dev/null 2>&1 || MISSING_REASONS+=("ffmpeg & ffprobe")
  command -v rsvg-convert >/dev/null 2>&1 || command -v magick >/dev/null 2>&1 || MISSING_REASONS+=("librsvg / ImageMagick (for PNG icon generation)")
}

install_distro_deps() {
  local pkgs=()
  case "${FAMILY}" in
    arch)
      pkgs=(base-devel cmake ninja pkgconf git qt6-base qt6-declarative qt6-shadertools qt6-svg mpv ffmpeg librsvg desktop-file-utils hicolor-icon-theme)
      info "Installing via pacman: ${pkgs[*]}"
      run_priv pacman -S --needed --noconfirm "${pkgs[@]}"
      ;;
    debian)
      pkgs=(build-essential cmake ninja-build pkg-config git qt6-base-dev qt6-declarative-dev qt6-declarative-private-dev qml6-module-qtquick-effects qml6-module-qtquick-controls qml6-module-qtquick-layouts qml6-module-qtquick-window qt6-shadertools-dev qt6-svg-dev libmpv-dev ffmpeg libgl1-mesa-dev libvulkan-dev librsvg2-bin desktop-file-utils hicolor-icon-theme)
      info "Installing via apt-get: ${pkgs[*]}"
      run_priv apt-get update
      run_priv apt-get install -y "${pkgs[@]}"
      ;;
    fedora)
      pkgs=(gcc-c++ cmake ninja-build pkgconf-pkg-config git qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtshadertools-devel qt6-qtsvg-devel librsvg2-tools desktop-file-utils hicolor-icon-theme)
      info "Installing core build deps via dnf: ${pkgs[*]}"
      run_priv dnf install -y "${pkgs[@]}"
      # mpv-devel / ffmpeg come from RPM Fusion on Fedora
      if dnf list --available mpv-devel >/dev/null 2>&1; then
        run_priv dnf install -y mpv-devel ffmpeg-free || run_priv dnf install -y mpv-devel ffmpeg || true
      elif dnf list --available mpv-libs-devel >/dev/null 2>&1; then
        run_priv dnf install -y mpv-libs-devel ffmpeg-free || true
      else
        warn "mpv-devel not found in enabled repos (enable RPM Fusion free/nonfree if configure fails)."
      fi
      ;;
    opensuse)
      pkgs=(gcc-c++ cmake ninja pkg-config git qt6-base-devel qt6-declarative-devel qt6-shadertools-devel qt6-svg-devel mpv-devel ffmpeg rsvg-convert desktop-file-utils hicolor-icon-theme)
      info "Installing via zypper: ${pkgs[*]}"
      run_priv zypper --non-interactive install --no-recommends "${pkgs[@]}"
      ;;
    alpine)
      pkgs=(build-base cmake ninja pkgconf git qt6-qtbase-dev qt6-qtdeclarative-dev qt6-qtshadertools-dev qt6-qtsvg-dev mpv-dev ffmpeg librsvg desktop-file-utils hicolor-icon-theme)
      info "Installing via apk: ${pkgs[*]}"
      run_priv apk add --no-cache "${pkgs[@]}"
      ;;
    nixos)
      err "NixOS detected: run inside 'nix-shell -p cmake ninja pkg-config qt6.full mpv ffmpeg librsvg' and rerun with --skip-deps."
      exit 1
      ;;
    *)
      err "Unsupported distro '${DISTRO_PRETTY}'. Install CMake >= 3.20, C++20 compiler, Qt >= 6.5 (Base/Quick/QuickControls2/ShaderTools/Svg), libmpv-dev, and ffmpeg, then rerun with --skip-deps."
      exit 1
      ;;
  esac
}

if [[ "${SKIP_DEPS}" -eq 0 ]]; then
  check_missing_deps
  if [[ "${#MISSING_REASONS[@]}" -eq 0 ]]; then
    ok "All required build and runtime dependencies are already installed."
  else
    warn "Missing dependencies detected:"
    for r in "${MISSING_REASONS[@]}"; do
      printf "  - %s\n" "$r"
    done
    if [[ "${AUTO_YES}" -eq 0 && -t 0 ]]; then
      read -r -p "Install missing dependencies using system package manager? [Y/n] " reply
      reply="${reply:-Y}"
      if [[ ! "${reply}" =~ ^[Yy]$ ]]; then
        err "Aborted by user."
        exit 1
      fi
    fi
    install_distro_deps
  fi
fi

# Verify Qt version >= 6.5 (QtQuick.Effects MultiEffect requirement)
QT_VER="$(qt6_version_string || true)"
if [[ "${QT_VER}" =~ ^([0-9]+)\.([0-9]+) ]]; then
  QT_MAJOR="${BASH_REMATCH[1]}"
  QT_MINOR="${BASH_REMATCH[2]}"
  if (( QT_MAJOR < 6 || (QT_MAJOR == 6 && QT_MINOR < 5) )); then
    err "Detected Qt ${QT_VER}, but Quasar Video requires Qt >= 6.5 (for QtQuick.Effects)."
    err "Tip: on older LTS distributions, use the universal AppImage from GitHub Releases."
    exit 1
  fi
  ok "Verified Qt version ${QT_VER}"
fi

# 3. Locate or fetch source tree
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")" 2>/dev/null && pwd || pwd)"
if [[ -f "${PWD}/CMakeLists.txt" && -f "${PWD}/src/main.cpp" ]] && grep -q "quasar-video" "${PWD}/CMakeLists.txt"; then
  SRC_DIR="${PWD}"
  info "Using local repository in ${SRC_DIR}"
elif [[ -f "${SCRIPT_DIR}/CMakeLists.txt" && -f "${SCRIPT_DIR}/src/main.cpp" ]] && grep -q "quasar-video" "${SCRIPT_DIR}/CMakeLists.txt"; then
  SRC_DIR="${SCRIPT_DIR}"
  info "Using repository in ${SRC_DIR}"
else
  SRC_DIR="${XDG_DATA_HOME:-${HOME}/.local/share}/quasar-video-src"
  if [[ -d "${SRC_DIR}/.git" ]]; then
    info "Updating existing source checkout in ${SRC_DIR}..."
    git -C "${SRC_DIR}" fetch --depth 1 origin "${BRANCH}"
    git -C "${SRC_DIR}" checkout -q "${BRANCH}"
    git -C "${SRC_DIR}" reset --hard "origin/${BRANCH}"
  else
    info "Cloning ${REPO_URL} into ${SRC_DIR}..."
    mkdir -p "$(dirname "${SRC_DIR}")"
    git clone --depth 1 --branch "${BRANCH}" "${REPO_URL}" "${SRC_DIR}"
  fi
fi

# 4. Configure & build Release
BUILD_DIR="${SRC_DIR}/build"
CMAKE_GEN=()
if command -v ninja >/dev/null 2>&1; then
  CMAKE_GEN=(-G Ninja)
fi

info "Configuring CMake (Release, prefix=${PREFIX})..."
cmake -B "${BUILD_DIR}" -S "${SRC_DIR}" \
  "${CMAKE_GEN[@]}" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="${PREFIX}"

JOBS=4
if command -v nproc >/dev/null 2>&1; then
  JOBS="$(nproc)"
fi

info "Compiling Quasar Video (${JOBS} threads)..."
cmake --build "${BUILD_DIR}" -j"${JOBS}"
ok "Compilation succeeded."

# 5. Run automated tests when built
if [[ "${SKIP_TESTS}" -eq 0 && -x "${BUILD_DIR}/quasar-video-tests" ]]; then
  info "Running unit & integration tests (offscreen)..."
  QT_QPA_PLATFORM=offscreen ctest --test-dir "${BUILD_DIR}" --output-on-failure
  ok "All tests passed."
fi

# 6. Install binary, .desktop entry, and scalable icon
info "Installing into ${PREFIX}..."
if [[ "${SYSTEM_INSTALL}" -eq 1 || ( -e "${PREFIX}" && ! -w "${PREFIX}" ) ]]; then
  run_priv cmake --install "${BUILD_DIR}"
else
  cmake --install "${BUILD_DIR}"
fi

# 7. Generate multi-size PNG icons alongside the scalable SVG icon
SVG_ICON="${SRC_DIR}/resources/icons/${APP_ID}.svg"
generate_png_icon() {
  local size="$1" out="$2"
  if command -v rsvg-convert >/dev/null 2>&1; then
    rsvg-convert -w "${size}" -h "${size}" "${SVG_ICON}" -o "${out}"
  elif command -v magick >/dev/null 2>&1; then
    magick -background none -density 384 "${SVG_ICON}" -resize "${size}x${size}" "${out}"
  elif command -v inkscape >/dev/null 2>&1; then
    inkscape "${SVG_ICON}" --export-type=png --export-filename="${out}" -w "${size}" -h "${size}" >/dev/null 2>&1
  else
    return 1
  fi
}

if [[ -f "${SVG_ICON}" ]]; then
  GENERATED=0
  for sz in 48 128 256 512; do
    ICON_DIR="${PREFIX}/share/icons/hicolor/${sz}x${sz}/apps"
    ICON_OUT="${ICON_DIR}/${APP_ID}.png"
    if [[ "${SYSTEM_INSTALL}" -eq 1 || ( -e "${PREFIX}" && ! -w "${PREFIX}" ) ]]; then
      TMP_PNG="$(mktemp /tmp/qv_icon_XXXXXX.png)"
      if generate_png_icon "${sz}" "${TMP_PNG}"; then
        run_priv mkdir -p "${ICON_DIR}"
        run_priv install -m 644 "${TMP_PNG}" "${ICON_OUT}"
        GENERATED=$((GENERATED + 1))
      fi
      rm -f "${TMP_PNG}"
    else
      mkdir -p "${ICON_DIR}"
      if generate_png_icon "${sz}" "${ICON_OUT}"; then
        GENERATED=$((GENERATED + 1))
      fi
    fi
  done
  if [[ "${GENERATED}" -gt 0 ]]; then
    ok "Generated PNG icons (48, 128, 256, 512 px) + scalable SVG in ${PREFIX}/share/icons/hicolor."
  else
    warn "No SVG rasterizer (rsvg-convert / magick / inkscape) found; scalable SVG icon installed."
  fi
fi

# Refresh desktop & icon caches cleanly
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
  if [[ "${SYSTEM_INSTALL}" -eq 1 || ( -e "${PREFIX}" && ! -w "${PREFIX}" ) ]]; then
    run_priv gtk-update-icon-cache -f -t "${PREFIX}/share/icons/hicolor" >/dev/null 2>&1 || true
  else
    gtk-update-icon-cache -f -t "${PREFIX}/share/icons/hicolor" >/dev/null 2>&1 || true
  fi
fi
if command -v update-desktop-database >/dev/null 2>&1; then
  if [[ "${SYSTEM_INSTALL}" -eq 1 || ( -e "${PREFIX}" && ! -w "${PREFIX}" ) ]]; then
    run_priv update-desktop-database "${PREFIX}/share/applications" >/dev/null 2>&1 || true
  else
    update-desktop-database "${PREFIX}/share/applications" >/dev/null 2>&1 || true
  fi
fi

ok "Quasar Video installed successfully to ${PREFIX}/bin/quasar-video"
case ":${PATH}:" in
  *":${PREFIX}/bin:"*) ;;
  *)
    warn "${PREFIX}/bin is not in your PATH. Add it cleanly:"
    printf "  export PATH=\"%s/bin:\$PATH\"\n" "${PREFIX}"
    ;;
esac
