#!/bin/bash

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$(realpath -m "$SCRIPT_DIR/build")"

METADATA_FILES=(
    "/etc/HPR/install_metadata.txt"
    "$HOME/.local/share/HPR_Installer/install_metadata.txt"
)

is_inside_build() {
    local real_parent
    local full
    real_parent=$(realpath -m "$(dirname "$1")")
    full="$real_parent/$(basename "$1")"
    [[ "$full" == "$BUILD_DIR" || "$full" == "$BUILD_DIR"/* ]]
}

needs_sudo() {
    local target="$1"
    while [ ! -e "$target" ] && [ ! -L "$target" ] && [ "$target" != "/" ]; do
        target=$(dirname "$target")
    done
    [ ! -w "$target" ] || [ ! -w "$(dirname "$target")" ]
}

remove_path() {
    local target="$1"
    if [ ! -e "$target" ] && [ ! -L "$target" ]; then
        return 0
    fi
    if is_inside_build "$target"; then
        echo ">> Skipping (inside build/): $target"
        return 0
    fi
    local sudo_cmd=""
    if needs_sudo "$target"; then
        sudo_cmd="sudo"
    fi
    $sudo_cmd rm -rf "$target"
    echo "   Removed: $target"
}

remove_hpr_files_in_dir() {
    local dir="$1"
    [ -d "$dir" ] || return 0
    remove_path "$dir/HPR"
    remove_path "$dir/hpr"
    remove_path "$dir/HPRUpdater"
    remove_path "$dir/hpr-updater"
    shopt -s nullglob
    for so in "$dir"/libslint_cpp.so*; do
        remove_path "$so"
    done
    shopt -u nullglob
}

echo ">> Cleaning installed HPR files (leaving build/ and user data untouched)..."

# 1. Remove paths recorded in installer metadata
for meta in "${METADATA_FILES[@]}"; do
    if [ -f "$meta" ] && [ -r "$meta" ]; then
        recorded=$(cat "$meta" 2>/dev/null || true)
        if [ -n "$recorded" ]; then
            rec_dir=$(dirname "$recorded")
            rec_base=$(basename "$rec_dir")
            if [[ "$rec_base" == "HPR" || "$rec_base" == "hpr" ]] && ! is_inside_build "$rec_dir"; then
                remove_path "$rec_dir"
            else
                remove_path "$recorded"
                remove_hpr_files_in_dir "$rec_dir"
            fi
        fi
    fi
done

# 2. Remove dedicated /opt/hpr directory
remove_path "/opt/hpr"

# 3. Remove binaries, symlinks, and libslint_cpp.so* from standard bin dirs
for bin_dir in "/usr/local/bin" "/usr/bin" "$HOME/.local/bin"; do
    remove_hpr_files_in_dir "$bin_dir"
done

# 4. Remove desktop launcher and icon
remove_path "$HOME/.local/share/applications/hpr.desktop"
remove_path "$HOME/.local/share/icons/hicolor/256x256/apps/hpr.png"

if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "$HOME/.local/share/applications" >/dev/null 2>&1 || true
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache -f -t "$HOME/.local/share/icons/hicolor" >/dev/null 2>&1 || true
fi

# 5. Remove metadata files (and empty parent dirs)
for meta in "${METADATA_FILES[@]}"; do
    remove_path "$meta"
    meta_dir=$(dirname "$meta")
    if [ -d "$meta_dir" ] && [ -z "$(ls -A "$meta_dir" 2>/dev/null)" ]; then
        sudo_cmd=""
        if needs_sudo "$meta_dir"; then
            sudo_cmd="sudo"
        fi
        $sudo_cmd rmdir "$meta_dir" >/dev/null 2>&1 || true
    fi
done

echo ">> Done. Ready for a clean ./install.sh run."
echo "   (Your config in ~/.config/HPR and database in ~/.local/share/HPR were NOT touched.)"
