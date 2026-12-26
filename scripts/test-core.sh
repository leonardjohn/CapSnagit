#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic -Werror -Isrc src/core/workspace.cpp src/core/stitch.cpp tests/core_tests.cpp -o "$tmp/core_tests"
"$tmp/core_tests"
python3 tests/validate_project.py
