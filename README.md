# Pocket Kit for M5Stack Core2

Turn a Core2 into a pocket toolkit with ten apps. Rotate it to start a Pomodoro or mark a lap, copy a shelf’s slope, compare six stock charts or shake it to roll dice. Add a microSD card for a photo frame, video player and voice recorder. All the tools work offline with Markets showing the last prices it received.

| Home | Focus | Markets |
| --- | --- | --- |
| ![Six live tiles on the terminal home screen](docs/screenshots/home.png) | ![Pomodoro ready for a 25-minute session](docs/screenshots/focus.png) | ![Six fictional holdings on one chart](docs/screenshots/compare.png) |

[Install](#install-on-the-core2) · [Try the simulator](#try-the-mac-simulator) · [More tools](#more-tools) · [Controls and screenshots](docs/controls.md) · [Set up Wi-Fi](#set-up-wi-fi) · [Markets](#optional-market-data)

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

Click **MORE → Activity**, press **B** to start and press **R** twice a few seconds apart to log two laps. The simulator keeps laps in memory. Photo Frame shows generated landscapes and Voice Memo simulates recording and playback silently. The simulator never opens your photo library or microphone.

| Terminal | Amber | Neon |
| --- | --- | --- |
| ![Terminal theme](docs/screenshots/home.png) | ![Amber theme](docs/screenshots/amber-home.png) | ![Neon theme](docs/screenshots/neon-home.png) |

See the [illustrated controls guide](docs/controls.md) for portrait layouts, gestures, shortcuts and chart controls.

## More tools

Tap **MORE** on Home or swipe across the tiles. The three pads now open **Activity**, **Photo Frame** and **Voice Memo**, from left to right.

| More tools | Activity | Photo Frame |
| --- | --- | --- |
| ![Four tools and their saved counts](docs/screenshots/tools.png) | ![Running lap timer](docs/screenshots/activity.png) | ![Generated landscape in the slideshow](docs/screenshots/photos.png) |

* **[Activity](docs/controls.md#activity)** — Tap **Start**, then turn the upright device 90°, tap **Lap** or lay it flat and knock twice on the desk beside it. Each split starts the next lap. **Stop** saves the final interval. Laps persist in internal flash without an SD card.
* **[Photo Frame](docs/controls.md#photo-frame)** — Send a folder of pictures from your Mac over USB, or tap **Demo** in an empty gallery. In **SET**, choose **Random** to shuffle, switch between **Fill** and **Fit** for portraits, or adjust timing and CRT effects.
* **[Voice Memo](docs/controls.md#voice-memo)** — Press **B** to record up to 60 seconds, **B** again to save and **A** to play the clip on the built-in speaker.
* **[Videos](docs/controls.md#videos)** — Tap the fourth row for movies and folders of clips. Swipe vertically for volume and horizontally to seek.

For photos, videos and memos, insert a **FAT32 microSD** card and tap **Retry** or **Rescan** if prompted. For USB transfers, finish any recording, stop playback and Activity, then close serial monitors and stop `make sync`. Connect the Core2 and run the command you need from the project folder.

| Task | Command | Result |
| --- | --- | --- |
| Copy the full lap log | `make export-laps` | New CSV in `build/laps/` |
| Add photos | `brew install imagemagick` once, then `make photos DIR="$HOME/Pictures/Core2"` | Skips existing photos and prepares missing portrait crops locally. Replace the example folder with your own. |
| Add short videos | `brew install ffmpeg` once, then `make videos` | Choose a movie or folder in the Mac picker. For longer movies, [use a card reader](#add-videos). |
| Copy all voice memos | `make export-memos` | New timestamped folder of WAV files in `build/memos/` |

**Privacy** — These transfers leave originals in place. The Core2 stores lap times, photos, videos and audio unencrypted. Anyone with USB access can export laps and memos. Keep the card, exports and flash backups private.

### Add videos

Install a recent FFmpeg with `brew install ffmpeg`. Run `make videos` to choose one local movie or a folder of clips. The Mac prepares a copy for the Core2 and sends it over USB. Use unprotected files such as MOV, MP4 or M4V. Apple TV downloads with protected tracks cannot be imported. No MP4 conversion is needed beforehand.

USB moves about 10 KB per second. **For long videos use a card reader.** Power off the Core2, mount the FAT32 card on your Mac, and replace the sample volume and source paths below. Omitting `SRC` opens the picker.

```sh
make videos CARD="/Volumes/MY_CARD" SRC="$HOME/Movies/Family clips"
make videos CARD="/Volumes/MY_CARD" SRC="$HOME/Movies/Weekend.mov"
```

Eject the card in Finder, put it back in the Core2 and power on. Open **MORE → Videos**. Tap a movie to play or a folder to browse its clips and **Play all**. See the [gesture guide](docs/controls.md#videos).

The importer reads the selected folder's top level. Clips with the same folder label appear together in title order, so use names like `01 Arrival` and `02 Picnic`. The card holds up to 256 indexed videos under `/PocketKit/Videos`. Each .PKV file contains 320 × 240 JPEG frames at 10 fps, optional 16 kHz mono audio and a seek index. Aspect ratio is preserved. Each file must be under 2 GiB and at most 200,000 frames. Allow space on the Mac for the converted movie and temporary audio. Importing identical output again skips the transfer.

## Clock faces

After one minute of inactivity, your saved clock face appears automatically. To see your photos instead, open [SET → Idle screen](docs/controls.md#idle-screen) and change **Show** to **Photo Frame**. You can hide the corner clock, adjust the delay or tap **Preview**. Tap anywhere to return to the screen you left.

Open Clock from Home and tap the face to cycle through Analog, Digital, Orbit, Flip, Field, Nixie and VFD. Use A to step back or C to advance. The Core2 remembers the last face you used, even after you power it off. All seven faces work in [portrait and landscape](docs/controls.md#clock-faces).

| Orbit | Flip | Field |
| --- | --- | --- |
| ![Three luminous time rings](docs/screenshots/clock-orbit.png) | ![Split-flap clock](docs/screenshots/clock-flip.png) | ![Field watch with date window](docs/screenshots/clock-field.png) |

| Nixie | VFD |
| --- | --- |
| ![Amber tube clock](docs/screenshots/clock-nixie.png) | ![Green fluorescent calculator display](docs/screenshots/clock-vfd.png) |

## Set up Wi-Fi

### On the Core2

1. Open **SET → Wi-Fi → Scan networks**. If connected, tap **Change network** instead. Pick a protected 2.4 GHz network marked **WPA**. Use **Next** for more results.
2. Enter the password and tap **Join**. Use **ABC** for capitals, **123** for digits and **#+=** for more symbols. **Show** reveals the end of the password. Tap **Hide** to mask it again.
3. Wait for **Connected**. The device saves the new network only after joining it. If the attempt fails, edit the password and retry. The previous saved network remains available.

| Start a scan | Select a network | Enter the password |
| --- | --- | --- |
| ![Wi-Fi setup](docs/screenshots/wifi.png) | ![Fictional Wi-Fi list](docs/screenshots/wifi-list.png) | ![On-screen keyboard](docs/screenshots/wifi-keyboard.png) |

The keyboard supports 8–63 printable ASCII characters. Use the Mac option for a hidden network or a password containing other characters. Open networks, enterprise sign-in and captive portals are unsupported. The Core2 stores one password in unencrypted flash. To remove it on the device, choose **Forget** and confirm.

### From a Mac over USB

1. Plug the Core2 into the Mac with a data cable. Stop `make sync` with Ctrl-C and close any serial monitors.
2. Double-click **Set Up Wi-Fi.command** in the project folder, or run `make wifi` from that folder in Terminal.
3. Enter the name of a password-protected **2.4 GHz** network. Type the password at the next prompt and press Return. The characters stay hidden.
4. After the device restarts, open **SET → Wi-Fi** and look for **Connected**. Open **Markets** to refresh prices.

USB setup also sends your local time, watchlist and any configured holdings. It replaces the saved network immediately and restarts the device, clearing active timers. To remove the network over USB, run `make forget-wifi`.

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
| Standalone refresh | **SET → Wi-Fi** or `make wifi` | Connect to a protected 2.4 GHz network, then open Markets to fetch prices. |
| Live Mac preview | `make preview` | Runs the simulator with current quote requests. |
| Offline Mac preview | `make snapshot` then `make offline` | Saves a private local snapshot and opens it in the simulator. |

Top 6 ranks USD positions by current dollar value. Value estimates what those same positions were worth using today’s share counts. The data comes from Yahoo Finance chart requests and can be delayed or unavailable. The [Markets guide](docs/controls.md#markets) explains the calculation and its limits.

**Privacy** — Price requests include ticker symbols. Share counts and the combined value stay on your Mac and Core2. Wi-Fi credentials and saved holdings are stored in unencrypted device flash. Keep local files, the `build/` directory and `backups/` private. To clear the current share counts, run `make sync POSITIONS=` and stop after the watchlist appears. Old flash blocks and backups may retain data.

## Development

* `make test` runs the native C++ interaction and sensor tests plus the Python tool tests.
* `make simulator` rebuilds the desktop app. The Finder launchers `Pocket Kit.command` and `Set Up Wi-Fi.command` use the same project folder.
* `brew install imagemagick` and `make screenshots` regenerate the public PNGs using only [the synthetic feed](tools/demo.py). Keep private captures from `make snapshot` out of commits.
* The [font notes](include/fonts/README.md) describe the shared JetBrains Mono and Inter glyphs and include both SIL Open Font License texts.
