#!/usr/bin/env bash
# vscode.sh - put breadbin's code editor, VS Code for the Web, into
# docs/play/code/vscode (not in git, like the wasm builds) and the breadbin
# extension into docs/play/code/ext.
#
# The editor is breadbin's branch of Code - OSS (MIT): the branch "breadbin"
# of $REPO, a few small commits over a VS Code release (Danish keyboard on
# every system, no VS Code name or chat). It is built once ("build"), packed
# ("pack") and put up as a release of that fork; everyone else, and the Pages
# deploy, downloads that archive, checked against its SHA-256 below.
#
#   tools/vscode.sh          download the pinned build (once, into $CACHE) and copy it in
#   tools/vscode.sh build    build the branch from source into $CACHE/vscode-web, and copy it in
#   tools/vscode.sh pack     pack $CACHE/vscode-web as the release archive; prints its SHA-256
#
# VSCODE_URL overrides where the archive comes from (a file:// URL too).
set -euo pipefail

VERSION=1.150.0                     # the VS Code release the branch starts from
BUILD=1                             # breadbin's build of it: one more for every new archive
REPO=jacobandresen/vscode           # the fork, with the branch
BRANCH=breadbin
TAG=breadbin-$VERSION-$BUILD
ARCHIVE=vscode-web-$TAG.tar.gz
SHA256=8720b4dee0623903de163ad11baf061b2056e2abe57e24a6bc2760e840784764
NODE=v24.22.3                       # the Node.js the release's .nvmrc asks for (to build)
ROOT=$(cd "$(dirname "$0")/.." && pwd)
CACHE=${CACHE:-$HOME/.cache/breadbin}
SRC=$CACHE/vscode-$VERSION          # the branch's source
OUT=$CACHE/vscode-web               # the build (the gulp task writes it next to the source)
DEST=$ROOT/docs/play/code
URL=${VSCODE_URL:-https://github.com/$REPO/releases/download/$TAG/$ARCHIVE}
mkdir -p "$CACHE"

build() {
  if [ ! -d "$SRC" ]; then
    git clone -q --depth 1 --branch "$BRANCH" "https://github.com/$REPO.git" "$SRC"
  fi
  [ "$(git -C "$SRC" branch --show-current)" = "$BRANCH" ] || { echo "$SRC is not on the $BRANCH branch" >&2; exit 1; }
  if [ ! -x "$CACHE/node-$NODE-linux-x64/bin/node" ]; then
    (cd "$CACHE"
     curl -fsSLO "https://nodejs.org/dist/$NODE/node-$NODE-linux-x64.tar.xz"
     curl -fsSL "https://nodejs.org/dist/$NODE/SHASUMS256.txt" | grep " node-$NODE-linux-x64.tar.xz\$" | sha256sum -c -
     tar xf "node-$NODE-linux-x64.tar.xz" && rm "node-$NODE-linux-x64.tar.xz")
  fi
  export PATH=$CACHE/node-$NODE-linux-x64/bin:$PATH
  (cd "$SRC"
   # pnpm hands the scripts the node-gyp it builds with; VS Code's preinstall wants to be told it
   export npm_config_node_gyp=${npm_config_node_gyp:-$(dirname "$(readlink -f "$(command -v pnpm)")")/../dist/node_modules/node-gyp/bin/node-gyp.js}
   export ELECTRON_SKIP_BINARY_DOWNLOAD=1 PLAYWRIGHT_SKIP_BROWSER_DOWNLOAD=1
   pnpm install --frozen-lockfile
   NODE_OPTIONS=--max-old-space-size=8192 pnpm run gulp vscode-web-min)
}

pack() {
  [ -f "$OUT/out/vs/workbench/workbench.web.main.internal.js" ] || { echo "no build in $OUT: tools/vscode.sh build" >&2; exit 1; }
  tar -C "$OUT" -czf "$CACHE/$ARCHIVE" out extensions node_modules package.json
  echo "$CACHE/$ARCHIVE: put it up as release $TAG of $REPO, and set SHA256 here to:"
  sha256sum "$CACHE/$ARCHIVE" | cut -d' ' -f1
}

download() {
  if ! echo "$SHA256  $CACHE/$ARCHIVE" | sha256sum -c --status 2>/dev/null; then
    curl -fsSL -o "$CACHE/$ARCHIVE.part" "$URL"
    echo "$SHA256  $CACHE/$ARCHIVE.part" | sha256sum -c --quiet -
    mv "$CACHE/$ARCHIVE.part" "$CACHE/$ARCHIVE"
  fi
  rm -rf "$DEST/vscode"
  mkdir -p "$DEST/vscode"
  tar -C "$DEST/vscode" -xzf "$CACHE/$ARCHIVE"
}

install_build() {
  rm -rf "$DEST/vscode"
  mkdir -p "$DEST/vscode"
  cp -r "$OUT/out" "$OUT/extensions" "$OUT/node_modules" "$OUT/package.json" "$DEST/vscode/"
}

case "${1:-}" in
  build) build; install_build ;;
  pack) pack; exit 0 ;;
  "") download ;;
  *) echo "usage: tools/vscode.sh [build|pack]" >&2; exit 2 ;;
esac
rm -rf "$DEST/ext"
cp -r "$ROOT/tools/vscode-ext" "$DEST/ext"
echo "VS Code $VERSION (breadbin build $BUILD) in $DEST/vscode, the breadbin extension in $DEST/ext"
