#!/bin/sh
set -e
cd "$(dirname "$0")"

PKGNAME=simpleeditor
VERSION=1.2.0
REVISION=1
ARCH=x86_64

./build.sh

STAGE="$PWD/build/pkgroot"
rm -rf "$STAGE"
DESTDIR="$STAGE" cmake --install build --prefix /usr

mkdir -p dist
rm -f "dist/${PKGNAME}-${VERSION}_${REVISION}.${ARCH}.xbps"
rm -f dist/*-repodata dist/*-repodata.sig

cd dist
xbps-create \
    -A "$ARCH" \
    -n "${PKGNAME}-${VERSION}_${REVISION}" \
    -s "Lightweight Qt6 editor with Markdown, Mermaid, workspaces and terminal" \
    -D "qtermwidget-qt6>=0 qt6-widgets>=0 qt6-gui>=0 qt6-core>=0 qt6-dbus>=0 qt6-svg>=0 qt6-imageformats>=0" \
    -l "MIT" \
    -m "maxim <maxim@localhost>" \
    -t "text-editor" \
    "$STAGE"

xbps-rindex -a "${PKGNAME}-${VERSION}_${REVISION}.${ARCH}.xbps"

echo
echo "Package : $(pwd)/${PKGNAME}-${VERSION}_${REVISION}.${ARCH}.xbps"
echo "Repo    : $(pwd)"
echo
echo "Install with:"
echo "  sudo xbps-install -R $(pwd) ${PKGNAME}"
