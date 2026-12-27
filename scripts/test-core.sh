#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic -Werror -Isrc src/core/workspace.cpp src/core/stitch.cpp tests/core_tests.cpp -o "$tmp/core_tests"
"$tmp/core_tests"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic -Werror -Isrc src/core/media_plan.cpp tests/media_plan_tests.cpp -o "$tmp/media_plan_tests"
"$tmp/media_plan_tests"
python3 tests/validate_project.py
