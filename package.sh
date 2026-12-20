#!/bin/bash

set -e

if ! command -v zip >/dev/null 2>&1; then
    echo "Error: 'zip' is required but not installed." >&2
    exit 1
fi

if ! command -v strip >/dev/null 2>&1; then
    echo "Error: 'strip' is required but not installed." >&2
    exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/build"

if [ ! -d "$BUILD_DIR" ]; then
    echo "Error: '$BUILD_DIR' not found. Build HPR first." >&2
    exit 1
fi

VERSION="${1:-}"
if [ -z "$VERSION" ] && [ -f "$SCRIPT_DIR/src/appState/appState.cpp" ]; then
    VERSION=$(grep -oP 'APP_VERSION\s*=\s*"\K[^"]+' "$SCRIPT_DIR/src/appState/appState.cpp" | head -n 1 || true)
fi

if [ -z "$VERSION" ]; then
    echo "Error: Could not determine APP_VERSION. Pass a version explicitly: ./package.sh <version>" >&2
    exit 1
fi

OUT_ZIP="$BUILD_DIR/HPRv${VERSION}-Linux.zip"
UPDATE_ZIP="$BUILD_DIR/UPDATE_PACKAGE_LINUX.zip"

# Verify required files and directories exist
REQUIRED=(HPR HPRUpdater libslint_cpp.so assets ui)
for item in "${REQUIRED[@]}"; do
    if [ ! -e "$BUILD_DIR/$item" ]; then
        echo "Error: Missing required build artifact: $BUILD_DIR/$item" >&2
        exit 1
    fi
done

STAGE_DIR=$(mktemp -d -t hpr-package-XXXXXX)
cleanup() {
    rm -rf "$STAGE_DIR"
}
trap cleanup EXIT

cp "$BUILD_DIR/HPR" "$BUILD_DIR/HPRUpdater" "$BUILD_DIR/libslint_cpp.so" "$STAGE_DIR/"
cp -r "$BUILD_DIR/assets" "$BUILD_DIR/ui" "$STAGE_DIR/"

shopt -s nullglob
for csv in "$BUILD_DIR"/*.csv; do
    base=$(basename "$csv")
    if [ "$base" != "config.csv" ]; then
        cp "$csv" "$STAGE_DIR/"
    fi
done
for sh_file in "$BUILD_DIR"/*.sh; do
    cp "$sh_file" "$STAGE_DIR/"
done
shopt -u nullglob

echo ">> Stripping staged binaries (build/ originals untouched)..."
strip "$STAGE_DIR/HPR" "$STAGE_DIR/HPRUpdater"
strip --strip-unneeded "$STAGE_DIR/libslint_cpp.so"

rm -f "$OUT_ZIP" "$UPDATE_ZIP"

cd "$STAGE_DIR"

ITEMS=(HPR HPRUpdater libslint_cpp.so assets ui)

shopt -s nullglob
for csv in *.csv; do
    ITEMS+=("$csv")
done
for sh_file in *.sh; do
    ITEMS+=("$sh_file")
done
shopt -u nullglob

echo ">> Creating $OUT_ZIP (max compression, flat root)..."
zip -9 -r "$OUT_ZIP" "${ITEMS[@]}"

echo ">> Creating $UPDATE_ZIP (max compression, flat root)..."
zip -9 "$UPDATE_ZIP" HPR libslint_cpp.so

echo ">> Done:"
echo "   $OUT_ZIP ($(du -h "$OUT_ZIP" | cut -f1))"
echo "   $UPDATE_ZIP ($(du -h "$UPDATE_ZIP" | cut -f1))"
