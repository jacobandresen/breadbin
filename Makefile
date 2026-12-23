.PHONY: web acme vc64web drive studio games vscode examples serve-web test test-studio test-studio-browser quality lint-c ci ci-fast hooks

# The engine (crates/breadbin) as WebAssembly, next to the page that loads it.
web:
	cargo build --release -p breadbin --target wasm32-unknown-unknown
	cp target/wasm32-unknown-unknown/release/breadbin.wasm docs/play/breadbin.wasm

# ACME, the cross-assembler of many C64 demos, as WebAssembly for the Studio tab
# (needs emscripten's emcc).
ACME_COMMIT = 99fae48b1fc44a3fc25b84d51857d36c1d6967e1
acme:
	test -d target/acme || git clone -q https://github.com/meonwax/acme.git target/acme
	git -C target/acme checkout -q $(ACME_COMMIT)
	emcc -O2 -w $$(ls target/acme/src/*.c | grep -v '/_') -o docs/play/acme.mjs \
		-sMODULARIZE -sEXPORT_ES6 -sEXPORT_NAME=createAcme -sINVOKE_RUN=0 -sFORCE_FILESYSTEM \
		-sALLOW_MEMORY_GROWTH -sEXPORTED_RUNTIME_METHODS=FS,callMain -sENVIRONMENT=web

# vc64web (VirtualC64 in WebAssembly, GPL-3.0), the C64 of the player and the
# Studio, served from docs/play/vc64web: this commit of its site, so a running
# breadbin never changes emulator (a newer one comes by changing the commit).
# Its visitor counter (umami) is left out.
VC64WEB_COMMIT = 6c47c4b1ef69c6603159e848337332400a97ccb8
# (Without its script editor and the pictures of its menu: 1.5 MB that breadbin never shows, and a phone would fetch.)
vc64web:
	test -d target/vc64web || git init -q target/vc64web
	git -C target/vc64web cat-file -e $(VC64WEB_COMMIT)^{commit} 2>/dev/null || \
		git -C target/vc64web fetch -q --depth 1 https://github.com/vc64web/vc64web.github.io.git $(VC64WEB_COMMIT)
	rm -rf docs/play/vc64web && mkdir -p docs/play/vc64web
	git -C target/vc64web archive $(VC64WEB_COMMIT) index.html run.html sw.js manifest.json vc64.js vc64.wasm css img js sounds \
		| tar -x -C docs/play/vc64web
	sed -i 's|<script src=https://cloud.umami.is/script.js[^>]*></script>||' docs/play/vc64web/index.html
	sed -i 's|<script src=js/cm6/[^>]*></script>||g; s|<img |<img loading=lazy |g' docs/play/vc64web/index.html
	rm -r docs/play/vc64web/js/cm6

# Pascual DOS, a free 1541 DOS ROM (MIT), with breadbin's patch for fast
# loaders (tools/drive), for the demos that run code on the drive (needs cc65).
PDOS_COMMIT = 02a4b64ab7cf2a2e45b17025db7b2b6fe9351605
drive:
	test -d target/pdos || git clone -q https://github.com/Pascual-Candel-Palazon/Pascual_DOS-1541.git target/pdos
	git -C target/pdos checkout -q -f $(PDOS_COMMIT)
	git -C target/pdos apply $(CURDIR)/tools/drive/breadbin.patch
	$(MAKE) -C target/pdos dos.bin
	node tools/drive/sign.mjs target/pdos/dos.bin docs/play/dos1541.rom

# Breadbin Studio (the Studio tab): cc65, ca65 and ld65 as WebAssembly with the C64
# library and headers (needs a C compiler and emscripten's emcc), and its test
# tools (Node). See tools/studio/README.md.
studio:
	tools/studio/cc65.sh
	cd tools/studio && npm ci

# The Games tab's programs (game.prg in each game's own folder, not in git):
# built from its source with the Studio's cc65 (needs `make studio` once).
games:
	node tools/studio/make-games.mjs

# VS Code for the Web in the Studio tab (docs/play/code/vscode, not in git):
# breadbin's build of its branch, downloaded (pinned, SHA-256 checked), and the
# breadbin extension (tools/vscode.sh build / pack make a new one)
vscode:
	tools/vscode.sh

# What follows from the Studio's example projects (docs/play/studio/examples/*/src and assets): gen/, the file lists.
examples:
	node tools/studio/make-examples.mjs

serve-web: web acme vc64web studio games
	python3 tools/serve.py docs 8064

test:
	cargo test

# The Studio's tests in Node: the formats, cc65 in WebAssembly, the SID player
# (needs `make web` for breadbin.wasm) and the examples.
test-studio:
	cd tools/studio && node --test 'test/unit/*.test.mjs' 'test/build/*.test.mjs'

# ...and in headless Chromium (CHROME=/path/to/chrome): the editors, saving,
# and the games played on vc64web (skipped offline).
test-studio-browser:
	cd tools/studio && node --test --test-concurrency=1 'test/browser/*.test.mjs'

# The code, measured (tools/quality.mjs): lines by part, ESLint's findings,
# unused exports, clippy; each run is added to tools/quality-history.jsonl.
quality:
	node tools/quality.mjs

lint-c:
	tools/lint-c.sh

# Everything GitHub's workflow checks, and the C64 games' rules and playtest, locally
# (tools/ci.sh). `make hooks` runs the fast half before every push.
ci:
	tools/ci.sh

ci-fast:
	tools/ci.sh fast

hooks:
	git config core.hooksPath .githooks
	@echo "pre-push now runs tools/ci.sh fast"
