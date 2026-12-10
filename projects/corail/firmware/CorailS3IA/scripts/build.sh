#!/usr/bin/env bash
# Cette commande compile uniquement; elle n'ouvre aucun port USB/série.
set -e
corail_script_dir="$(cd "$(dirname "$0")" && pwd -P)"
exec "$corail_script_dir/idf.sh" -DIDF_TARGET=esp32s3 -DCORAIL_FRAME_DIAGNOSTIC=OFF build
