#!/usr/bin/env bash
# Installation locale et réversible. Aucun accès série, aucun flash.
set -euo pipefail
corail_idf_dir="${CORAIL_IDF_PATH:-$HOME/.cache/corail/esp-idf-v5.5.2}"
export IDF_TOOLS_PATH="${CORAIL_IDF_TOOLS_PATH:-$HOME/.cache/corail/esp-tools-5.5.2}"
df -h "$(dirname "$corail_idf_dir")"
corail_python=""
for candidate in python3.11 python3.12 python3.13 python3; do
    if command -v "$candidate" >/dev/null 2>&1; then
        corail_python="$candidate"
        break
    fi
done
if [ -z "$corail_python" ]; then
    echo "Python 3.9+ requis. Aucune modification du Python système effectuée." >&2
    exit 1
fi
if [ ! -f "$corail_idf_dir/tools/idf.py" ]; then
    git clone --depth 1 --branch v5.5.2 --recursive --shallow-submodules \
        https://github.com/espressif/esp-idf.git "$corail_idf_dir"
fi
if [ "$(git -C "$corail_idf_dir" rev-parse HEAD)" != "30aaf64524299d3bde422ca9a2848090d1bc5d0f" ]; then
    echo "Ce projet a été validé avec ESP-IDF v5.5.2. Choisir un dossier dédié avec CORAIL_IDF_PATH." >&2
    exit 1
fi
export IDF_PATH="$corail_idf_dir"
"$corail_python" "$corail_idf_dir/tools/idf_tools.py" --non-interactive install --targets=esp32s3
"$corail_python" "$corail_idf_dir/tools/idf_tools.py" --non-interactive install cmake ninja
"$corail_python" "$corail_idf_dir/tools/idf_tools.py" --non-interactive install-python-env
echo "Installation terminée. Lancer ./scripts/build.sh pour compiler sans toucher aux cartes."
