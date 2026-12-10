#!/usr/bin/env bash
# Tests du pré/post-traitement réel, comparé à Pillow/NumPy; aucun port série.
set -euo pipefail
corail_project_dir="$(cd "$(dirname "$0")/.." && pwd -P)"
corail_test_binary="$(mktemp /tmp/corail-tiny-gesture-test.XXXXXX)"
trap 'rm -f "$corail_test_binary"' EXIT
corail_sdk_flags=()
if [ "$(uname -s)" = "Darwin" ]; then
    corail_sdk="$(xcrun --show-sdk-path)"
    corail_sdk_flags=(-isysroot "$corail_sdk" -isystem "$corail_sdk/usr/include/c++/v1")
fi
"${CXX:-clang++}" -std=c++17 -Wall -Wextra -Werror -pedantic \
    "${corail_sdk_flags[@]}" \
    -I "$corail_project_dir/main" "$corail_project_dir/tests/tiny_gesture_test.cpp" \
    -o "$corail_test_binary"
"$corail_test_binary"
"${CORAIL_TEST_PYTHON:-python3}" "$corail_project_dir/tests/compare_author_reference.py" "$corail_test_binary"

"${CXX:-clang++}" -std=c++17 -Wall -Wextra -Werror -pedantic \
    "${corail_sdk_flags[@]}" \
    -I "$corail_project_dir/main" "$corail_project_dir/tests/snapshot_protocol_test.cpp" \
    -o "$corail_test_binary"
"$corail_test_binary"
