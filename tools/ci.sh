#!/usr/bin/env bash
# tools/ci.sh - the checks GitHub's Pages workflow runs (.github/workflows/pages.yml),
# plus the C64 games' own, so a push that passes here passes there.
#
#   make ci           # everything (a few minutes)
#   tools/ci.sh fast  # no cargo build/wasm: lint, examples in sync, Studio tests
#
# Installed as a git pre-push hook by `make hooks`.
set -euo pipefail
cd "$(dirname "$0")/.."

mode="${1:-full}"
step() { printf '\n\033[1m== %s\033[0m\n' "$*"; }

# a hash of everything the example generator writes, to see it change nothing
snapshot() { find docs/play/studio/examples docs/play/studio/runtime -type f \
  \( -path '*/gen/*' -o -path '*/assets/*' -o -name 'files.json' -o -name 'project.json' -o -name 'Makefile' -o -name 'README.md' \) \
  -print0 | sort -z | xargs -0 sha256sum | sha256sum; }

if [ "$mode" != fast ]; then
  step "cargo test (warnings are errors)"
  RUSTFLAGS="-D warnings" cargo test --quiet
  step "the engine as WebAssembly"
  RUSTFLAGS="-D warnings" make web
fi

step "ESLint (errors fail the build; the measures are warnings)"
tools/studio/node_modules/.bin/eslint --max-warnings=-1 docs/play tools >/dev/null || {
  tools/studio/node_modules/.bin/eslint docs/play tools | grep -B3 ' error ' || true
  exit 1
}

step "no direct references to blip in the games (only blip-spec and blip-ai), as breadbin's rule says"
# a sound called "blip", the "blip" example group and <blip-deck> are not references
if grep -rnIE '\bblip\b' docs/play/studio/examples docs/play/studio/runtime docs/play/studio/test/*.c docs/play/studio/test/*.h tools/studio/make-examples.mjs README.md \
     --exclude-dir=node_modules --exclude-dir=gen | grep -vE 'blip-(spec|deck|ai)|blip-input|name: .blip.|group: .blip.|name": "blip"|BLIP'; then
  echo "^ direct references to blip: say blip-spec"
  exit 1
fi

step "C readability & formatting (clang-format + clang-tidy)"
tools/lint-c.sh

step "the Studio's examples and generated assets are in sync"
before="$(snapshot)"
node tools/studio/make-examples.mjs >/dev/null
after="$(snapshot)"
if [ "$before" != "$after" ]; then
  echo "make examples changed files: run it and commit the result"
  exit 1
fi

step "the Studio's tests (every example builds without a warning, plays on breadbin.wasm)"
make test-studio

step "the C64 games: every rule of blip-spec"
make -C docs/play/studio rules

step "the C64 games: each .prg builds with cc65"
make -C docs/play/studio c64 2>&1 | tee /tmp/breadbin-c64-build.log
if grep -q 'Warning\|Error' /tmp/breadbin-c64-build.log; then
  echo "cc65 warnings or errors above"
  exit 1
fi

if [ "$mode" != fast ]; then
  step "the C64 games: boot, start and play on breadbin.wasm"
  node docs/play/studio/test/playtest.mjs
fi

printf '\n\033[1;32mci ok\033[0m\n'
