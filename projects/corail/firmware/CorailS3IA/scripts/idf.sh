#!/usr/bin/env bash
# Environnement limité à ce processus. Les arguments sont ceux de idf.py.
set -e
corail_project_dir="$(cd "$(dirname "$0")/.." && pwd -P)"
export IDF_PATH="${CORAIL_IDF_PATH:-$HOME/.cache/corail/esp-idf-v5.5.2}"
export IDF_TOOLS_PATH="${CORAIL_IDF_TOOLS_PATH:-$HOME/.cache/corail/esp-tools-5.5.2}"
if [ ! -f "$IDF_PATH/export.sh" ]; then
    echo "ESP-IDF absent. Lancer ./scripts/setup_macos.sh." >&2
    exit 1
fi
IDF_PATH="$(cd "$IDF_PATH" && pwd -P)"
IDF_TOOLS_PATH="$(cd "$IDF_TOOLS_PATH" && pwd -P)"
export IDF_PATH IDF_TOOLS_PATH
corail_env=""
for version in 3.11 3.12 3.13 3.14 3.10 3.9; do
    if [ -x "$IDF_TOOLS_PATH/python_env/idf5.5_py${version}_env/bin/python" ]; then
        corail_env="$IDF_TOOLS_PATH/python_env/idf5.5_py${version}_env"
        break
    fi
done
if [ -z "$corail_env" ]; then
    echo "Environnement Python absent. Lancer ./scripts/setup_macos.sh." >&2
    exit 1
fi
export IDF_PYTHON_ENV_PATH="$corail_env"
export PATH="$IDF_PYTHON_ENV_PATH/bin:$PATH"
. "$IDF_PATH/export.sh" >/dev/null
cd "$corail_project_dir"
exec "$IDF_PYTHON_ENV_PATH/bin/python" "$IDF_PATH/tools/idf.py" "$@"
