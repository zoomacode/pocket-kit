export PLATFORMIO_CORE_DIR := $(CURDIR)/.platformio
export PLATFORMIO_SETTING_ENABLE_TELEMETRY := no
PY := .venv/bin/python
PIO := .venv/bin/pio
SYMBOLS ?= $(shell if test -f symbols.local; then cat symbols.local; else echo VOO,QQQ,DIA,IWM,GLD; fi)
PORT ?= auto
POSITIONS ?= $(if $(wildcard portfolio.local.json),--positions portfolio.local.json,)

.PHONY: firmware setup test simulator demo screenshots preview offline sync flash cache snapshot status load

firmware:
	$(PIO) run

setup:
	uv venv --python 3.11 --allow-existing .venv
	uv pip install --python $(PY) -r requirements.txt

test:
	mkdir -p build
	@set -e; for test in state rotation flick gestures slope buttons interaction wifi_setup clock_effect idle_clock activity media_controls knock video; do \
		$(CXX) -Wall -Wextra -Werror -std=c++17 -Iinclude tests/$$test.cpp -o build/test-$$test; \
		build/test-$$test; echo "$$test passed"; \
	done
	$(PY) -m unittest discover -s tests -v

simulator:
	./sim/build.sh

# Keep demo assets independent of real symbol lists, positions and snapshots.
demo: simulator
	$(PY) tools/demo.py | build/pocket

screenshots: simulator
	mkdir -p docs/screenshots
	$(PY) tools/demo.py > build/demo.txt
	build/pocket --screens build/demo-screens < build/demo.txt
	@set -e; for screen in home settings tools videos player photos memo recording focus compare value level slope-match slope-adjust clock watch activity activity-log portrait-activity dice \
	    frame-settings slideshow photo-crt photo-noise idle-settings idle-photos \
	    amber-home neon-home buttons motion focus-drag portrait-focus portrait-watch portrait-clock \
	    wifi wifi-connected wifi-list wifi-keyboard clock-digital clock-orbit clock-flip clock-field \
	    clock-nixie clock-vfd portrait-orbit portrait-flip portrait-field portrait-nixie portrait-vfd; do \
		magick build/demo-screens/$$screen.bmp -strip docs/screenshots/$$screen.png; \
	done

preview: simulator
	@$(PY) tools/feed.py $(POSITIONS) --stdout --symbols "$(SYMBOLS)" | build/pocket --cache build/feed.txt

offline: simulator
	build/pocket --cache build/feed.txt </dev/null

cache:
	@umask 077 && mkdir -p build && $(PY) tools/feed.py $(POSITIONS) --once --symbols "$(SYMBOLS)" > build/feed.new && mv build/feed.new build/feed.txt

snapshot: simulator cache
	@umask 077 && build/pocket --screens build/screens < build/feed.txt

sync:
	@$(PY) tools/feed.py $(POSITIONS) --port "$(PORT)" --symbols "$(SYMBOLS)"

status:
	@$(PY) tools/load.py --port "$(PORT)"

load:
	@$(PY) tools/load.py --cache build/feed.txt $(POSITIONS) --port "$(PORT)" --symbols "$(SYMBOLS)"

flash: firmware
	$(PY) tools/flash.py --port "$(PORT)"

.PHONY: wifi forget-wifi export-laps photos export-memos
photos: export DIR := $(value DIR)
photos: build/photo-focus
	@test -n "$$DIR" || { echo 'Choose a folder with make photos DIR="/path/to/photos"'; exit 1; }
	@$(PY) tools/media.py photos --port "$(PORT)" --folder "$$DIR"

build/photo-focus: tools/photo_focus.swift
	@mkdir -p build/SwiftModuleCache
	@xcrun swiftc -module-cache-path build/SwiftModuleCache $< -o $@

export-memos:
	@$(PY) tools/media.py memos --port "$(PORT)"

export-laps:
	@$(PY) tools/export_laps.py --port "$(PORT)"

wifi:
	@$(PY) tools/wifi.py $(POSITIONS) --port "$(PORT)" --symbols "$(SYMBOLS)"

forget-wifi:
	@$(PY) tools/wifi.py --port "$(PORT)" --symbols "$(SYMBOLS)" --forget

.PHONY: videos
videos: export SRC := $(value SRC)
videos: export CARD := $(value CARD)
videos:
	@set -- --port "$(PORT)"; \
	if test -n "$$SRC"; then set -- "$$@" --source "$$SRC"; fi; \
	if test -n "$$CARD"; then set -- "$$@" --card "$$CARD"; fi; \
	$(PY) tools/video.py "$$@"
