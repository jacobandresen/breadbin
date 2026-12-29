#!/usr/bin/env bash
# tools/lint-c.sh - C readability & formatting checks for generated C code and
# C64 game/runtime sources, using clang-format and clang-tidy.
set -euo pipefail
cd "$(dirname "$0")/.."

STUDIO="docs/play/studio"

if ! command -v clang-format >/dev/null 2>&1; then
  echo "lint-c: clang-format not found (install clang-format)"
  exit 1
fi

echo "lint-c: checking C formatting & 80-col line width (clang-format)"
# (runtime/ai/ is blip-ai's, in its own layout)
clang-format --dry-run --Werror \
  "$STUDIO"/runtime/bb*.c "$STUDIO"/runtime/*bb*.h \
  "$STUDIO"/test/*.c "$STUDIO"/test/*.h \
  "$STUDIO"/examples/*/test/*.c \
  "$STUDIO"/examples/*/gen/*.c "$STUDIO"/examples/*/gen/*.h \
  "$STUDIO"/examples/*/src/*.c "$STUDIO"/examples/*/src/*.h

if ! command -v clang-tidy >/dev/null 2>&1; then
  echo "lint-c: clang-tidy not found (install clang-tidy)"
  exit 1
fi

echo "lint-c: running modern C readability checks (clang-tidy)"
for dir in "$STUDIO"/examples/*/; do
  [ -d "$dir/gen" ] || continue
  clang-tidy --quiet "$dir"/gen/assets.c "$dir"/gen/linux.c \
    -- -std=c99 -I"$STUDIO/runtime" -I"$STUDIO/runtime/ai" -I"$dir/gen" -I"$dir/src"
  srcs=("$dir"/src/*.c)
  clang-tidy --quiet "${srcs[@]}" \
    -- -std=c99 -I"$STUDIO/runtime" -I"$STUDIO/runtime/ai" -I"$dir/gen" -I"$dir/src"
done

echo "lint-c: ok"
