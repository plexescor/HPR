#!/bin/bash

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BINARY_PATH="$SCRIPT_DIR/build/HPR"
TARGET_DIR="/usr/local/bin"

if [ ! -f "$BINARY_PATH" ]; then
    echo "Error: '$BINARY_PATH' not found. Build HPR first (e.g. cmake --build build)." >&2
    exit 1
fi

SUDO=""
if [ ! -w "$TARGET_DIR" ]; then
    SUDO="sudo"
fi

$SUDO ln -sf "$BINARY_PATH" "$TARGET_DIR/HPR"
$SUDO ln -sf "$BINARY_PATH" "$TARGET_DIR/hpr"

echo "Linked HPR to system PATH:"
echo "  $TARGET_DIR/HPR -> $BINARY_PATH"
echo "  $TARGET_DIR/hpr -> $BINARY_PATH"
