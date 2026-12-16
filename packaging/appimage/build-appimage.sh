#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build-appimage"
APPDIR="${ROOT_DIR}/AppDir"
TOOLS_DIR="${ROOT_DIR}/packaging/appimage/.tools"
OUT_APPIMAGE="${ROOT_DIR}/QuasarVideo-x86_64.AppImage"

ARCH="$(uname -m)"
if [[ "${ARCH}" != "x86_64" ]]; then
  echo "AppImage script currently targets x86_64 (detected: ${ARCH})" >&2
  exit 1
fi

mkdir -p "${TOOLS_DIR}"
rm -rf "${APPDIR}"

# 1. Build & stage into AppDir
cmake -B "${BUILD_DIR}" -S "${ROOT_DIR}" \
  -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr
cmake --build "${BUILD_DIR}" -j"$(nproc)"
DESTDIR="${APPDIR}" cmake --install "${BUILD_DIR}"

# 2. Optionally bundle ffmpeg & ffprobe so hover thumbnails work on systems without ffmpeg
if [[ "${BUNDLE_FFMPEG:-0}" == "1" ]]; then
  mkdir -p "${APPDIR}/usr/bin"
  for bin in ffmpeg ffprobe; do
    if command -v "${bin}" >/dev/null 2>&1; then
      cp -L "$(command -v "${bin}")" "${APPDIR}/usr/bin/${bin}"
      chmod +x "${APPDIR}/usr/bin/${bin}"
    fi
  done
fi

# 3. Fetch linuxdeploy + Qt plugin if not cached
download_tool() {
  local url="$1" dest="$2"
  if [[ ! -x "${dest}" ]]; then
    echo "Downloading $(basename "${dest}")..."
    curl -fsSL -o "${dest}" "${url}"
    chmod +x "${dest}"
  fi
}

LINUXDEPLOY="${TOOLS_DIR}/linuxdeploy-x86_64.AppImage"
QT_PLUGIN="${TOOLS_DIR}/linuxdeploy-plugin-qt-x86_64.AppImage"

download_tool \
  "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage" \
  "${LINUXDEPLOY}"
download_tool \
  "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage" \
  "${QT_PLUGIN}"

# Work inside headless containers / CI without FUSE
export APPIMAGE_EXTRACT_AND_RUN=1
export QML_SOURCES_PATHS="${ROOT_DIR}/qml"
export EXTRA_PLATFORM_PLUGINS="libqwayland-generic.so;libqxcb.so"
export OUTPUT="${OUT_APPIMAGE}"

if command -v qmake6 >/dev/null 2>&1 && [[ -z "${QMAKE:-}" ]]; then
  export QMAKE="$(command -v qmake6)"
elif command -v qmake >/dev/null 2>&1 && [[ -z "${QMAKE:-}" ]]; then
  export QMAKE="$(command -v qmake)"
fi

"${LINUXDEPLOY}" \
  --appdir "${APPDIR}" \
  --desktop-file "${APPDIR}/usr/share/applications/org.quasar.Video.desktop" \
  --icon-file "${APPDIR}/usr/share/icons/hicolor/scalable/apps/org.quasar.Video.svg" \
  --plugin qt \
  --output appimage

echo "Created: ${OUT_APPIMAGE}"
