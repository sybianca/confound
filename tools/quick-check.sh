#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# Adapted from Converse, tools/quick-check.sh. Headers, notices and the whole engine suite. No submodules, no JUCE.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
pids=()
objects=()
for source in engine/Engine.cpp tests/EngineTests.cpp tests/Allocations.cpp; do
    object="$work/${source##*/}.o"
    objects+=("$object")
    "${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror -Wno-misleading-indentation \
        -Iengine -c "$source" -o "$object" &
    pids+=("$!")
done
for check in spdx third_party; do
    cmake -DROOT="$PWD" -P "tests/check_$check.cmake" &
    pids+=("$!")
done
status=0
for pid in "${pids[@]}"; do
    wait "$pid" || status=1
done
if ((status)); then exit 1; fi
"${CXX:-c++}" "${objects[@]}" -o "$work/tests"
"$work/tests"
