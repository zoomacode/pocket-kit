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
	@set -e; for test in state rotation flick gestures slope buttons interaction; do \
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
	@set -e; for screen in home focus compare value level slope-match slope-adjust clock watch dice \
	    amber-home neon-home buttons motion focus-drag portrait-focus portrait-watch portrait-clock; do \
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

.PHONY: wifi forget-wifi
wifi:
	@$(PY) tools/wifi.py $(POSITIONS) --port "$(PORT)" --symbols "$(SYMBOLS)"

forget-wifi:
	@$(PY) tools/wifi.py --port "$(PORT)" --symbols "$(SYMBOLS)" --forget
