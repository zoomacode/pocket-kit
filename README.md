# Pocket Kit for M5Stack Core2

Turn a Core2 into a pocket toolkit with six apps. Rotate it to start a Pomodoro, copy a shelf’s slope, compare six stock charts or shake it to roll dice. The clock, stopwatch, timers, dice and level work offline. Markets keeps the last prices it received.

| Home | Focus | Markets |
| --- | --- | --- |
| ![Six live tiles on the terminal home screen](docs/screenshots/home.png) | ![Pomodoro ready for a 25-minute session](docs/screenshots/focus.png) | ![Six fictional holdings on one chart](docs/screenshots/compare.png) |

[Install](#install-on-the-core2) · [Try the simulator](#try-the-mac-simulator) · [Controls and screenshots](docs/controls.md) · [Set up Wi-Fi](#set-up-wi-fi) · [Markets](#optional-market-data)

The simulator renders the same 320 × 240 interface as the device. All screenshot prices, quantities and symbols are fictional.

## Install on the Core2

This guide uses **macOS** and a standard **16 MB [M5Stack Core2](https://docs.m5stack.com/en/core/Core2)**. You’ll need a USB-C data cable. You can use Pocket Kit without Wi-Fi, an SD card or a brokerage account.

### 1. Build the firmware

Install the Xcode command line tools with `xcode-select --install` if needed. With [Homebrew](https://brew.sh/) installed, run the following in Terminal.

```sh
brew install uv
git clone https://github.com/zoomacode/pocket-kit.git
cd pocket-kit
make setup
make firmware
make test
```

The first build downloads the ESP32 toolchain and libraries. The project keeps Python packages in `.venv/` and PlatformIO files in `.platformio/` and `.pio/`. To explore the interface before changing the device, [try the simulator](#try-the-mac-simulator).

### 2. Back up and flash

**Flashing replaces the firmware on the connected board.** Close serial monitors, disconnect other ESP32 boards and connect just the intended Core2. Automatic detection identifies USB bridges, so check the port if several devices are connected.

```sh
make flash
```

The installer reads the full flash to a timestamped file under `backups/` and checks that it contains 16 MB before uploading. The backup can take about 13 minutes at 230400 baud. Leave the cable connected until the upload finishes. Keep the backup private because it can contain credentials and personal data.

If detection fails, run `ls /dev/cu.*` and give the correct port explicitly. Replace the sample port in both commands.

```sh
make flash PORT=/dev/cu.usbserial-EXAMPLE
make status PORT=/dev/cu.usbserial-EXAMPLE
```

### 3. Check the first boot

Look for six tiles on the screen. Run `make status` with other serial tools stopped. A working device should report `Core2 320x240`, `touch=1`, `imu=1` and `storage=1`. Opening the serial port may restart the device and clear running timers. Empty charts are normal before the first sync.

* **Focus** — Drag up or down on the idle digits. Each five-minute change gives a small tick. Tap Start or turn the upright device to portrait. Turn back to pause.
* **Level** — Hold still, tap the center to lock the suggested reference, then move to a second surface. Follow the correction until the panel turns green.
* **A, B and C** — Tap for the actions along the bottom of the screen. Hold for 0.65 seconds to open Home, Focus or Markets. Change these shortcuts in **SET → Buttons**. **SET → Vibration** controls haptics and completion alerts.

| Copy a slope | Adjust it | Match |
| --- | --- | --- |
| ![Level ready to lock a surface](docs/screenshots/level.png) | ![Raise the right side by 3.2 degrees](docs/screenshots/slope-adjust.png) | ![A steady match within half a degree](docs/screenshots/slope-match.png) |

## Try the Mac simulator

After the firmware build, run the following from the project root. This demo works without a connected board or live market data.

```sh
brew install pkg-config sdl2
make demo
```

Click the tiles, drag the timer digits and tap or hold the **A**, **B** and **C** keys. Press **R** or **L** to rotate and **Esc** to quit. In Level, use the arrows to tilt, **E** to stand the device upright and **Space** to reset. The simulator cannot reproduce physical vibration or test hardware sensors.

| Terminal | Amber | Neon |
| --- | --- | --- |
| ![Terminal theme](docs/screenshots/home.png) | ![Amber theme](docs/screenshots/amber-home.png) | ![Neon theme](docs/screenshots/neon-home.png) |

See the [illustrated controls guide](docs/controls.md) for portrait layouts, gestures, shortcuts and chart controls.

## Set up Wi-Fi

Wi-Fi is optional. Once configured, the Core2 can refresh Markets without a USB connection.

1. Plug the Core2 into the Mac with a data cable. Stop `make sync` with Ctrl-C and close any serial monitors.
2. Double-click **Set Up Wi-Fi.command** in the project folder, or run `make wifi` from that folder in Terminal.
3. Enter the name of a password-protected **2.4 GHz** network. Type the password at the next prompt and press Return. The characters stay hidden.
4. After the device restarts, open **SET → Wi-Fi** and look for **Connected**. Open **Markets** to refresh prices.

Setup also sends your local time, watchlist and any configured holdings. Restarting clears active timers. The password is stored in unencrypted device flash. To change networks, repeat setup. To remove the network, connect over USB and run `make forget-wifi`.

## Optional market data

The default watchlist has five example ETFs. To replace it, create `symbols.local` in the project root with up to 12 distinct, comma-separated tickers. To enable Top 6 and Value, create `portfolio.local.json` with positive share counts for a subset of those tickers. For example, these two local files would display three positions.

**symbols.local**

```text
VOO,QQQ,DIA,IWM,GLD
```

**portfolio.local.json**

```json
{"VOO": 1.25, "QQQ": 2, "DIA": 3}
```

Choose a connection method. Only one program can use the serial port at a time.

| Goal | Command | Behavior |
| --- | --- | --- |
| One-time USB load | `make cache && make load` | Downloads charts, sets the local clock, loads the watchlist and checks saved data after a restart. |
| Ongoing USB refresh | `make sync` | Sends the clock and prices while connected. Stop with Ctrl-C. |
| Standalone refresh | `make wifi` | Prompts for a protected 2.4 GHz network over USB. After restart, open Markets to fetch prices. Use `make forget-wifi` to remove the saved network. |
| Live Mac preview | `make preview` | Runs the simulator with current quote requests. |
| Offline Mac preview | `make snapshot` then `make offline` | Saves a private local snapshot and opens it in the simulator. |

Top 6 ranks USD positions by current dollar value. Value estimates what those same positions were worth using today’s share counts. The data comes from Yahoo Finance chart requests and can be delayed or unavailable. The [Markets guide](docs/controls.md#markets) explains the calculation and its limits.

**Privacy** — Price requests include ticker symbols. Share counts and the combined value stay on your Mac and Core2. Wi-Fi credentials and saved holdings are stored in unencrypted device flash. Keep local files, the `build/` directory and `backups/` private. To clear the current share counts, run `make sync POSITIONS=` and stop after the watchlist appears. Old flash blocks and backups may retain data.

## Development

* `make test` runs the native C++ interaction and sensor tests plus the Python tool tests.
* `make simulator` rebuilds the desktop app. The Finder launchers `Pocket Kit.command` and `Set Up Wi-Fi.command` use the same project folder.
* `brew install imagemagick` and `make screenshots` regenerate the public PNGs using only [the synthetic feed](tools/demo.py). Keep private captures from `make snapshot` out of commits.
* The [font notes](include/fonts/README.md) describe the shared JetBrains Mono and Inter glyphs and include both SIL Open Font License texts.
