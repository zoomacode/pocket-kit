# Pocket Kit controls

[Installation and first run](../README.md) · [Buttons](#buttons) · [Gestures](#motion-controls) · [More tools](#more-tools) · [Level](#copy-a-slope-with-level) · [Markets](#markets)

Screenshots come from the simulator with fictional market data.

## Try it on this Mac

Double-click **Pocket Kit.command** in Finder for an offline preview using the last local snapshot. Click the tiles and the back arrow. Tap or hold the **A**, **B** and **C** keys to simulate the pads below the screen. Press **Esc** to quit. In Level, the arrow keys tilt the simulated device and Space levels it. The simulator shows a sample battery level.

Press **1** to see the 320×240 layout, **2** for the default double size, or **3** for triple size. The simulator magnifies the same pixels the Core2 draws. Both use [pre-rendered JetBrains Mono and Inter](../include/fonts/README.md) with fixed-width digits.

## Settings and themes

| Terminal | Amber | Neon |
| --- | --- | --- |
| ![Terminal](screenshots/home.png) | ![Amber](screenshots/amber-home.png) | ![Neon](screenshots/neon-home.png) |

Tap **SET** in the top right of Home, or press **S** on the Mac from Home. Tap **Theme** to switch instantly between three looks. The Core2 remembers changes across restarts. The Mac preview and offline simulator keep their own settings in `build/sim-prefs.txt`. The demo starts fresh.

| Theme | Home screen |
| --- | --- |
| Terminal | Default. Thin frames, colored title strips and live readings in JetBrains Mono. |
| Amber | The same instrument layout in warm amber. The comparison chart retains six distinct colors. |
| Neon | Colorful icons and Inter labels. |

The Terminal and Amber market tile shows the first watchlist symbol. A dot in its title strip indicates cached data. Open Markets to refresh it. The level shows tilt relative to the current zero. The other tiles show the countdown, time, stopwatch and last dice total.

Use the arrows to change brightness from 20% to 100% or set auto-dim to 30 seconds, 1 minute, 2 minutes, 5 minutes or Never. **Vibration** controls button feedback, Pomodoro ticks and completion alerts.

### Idle screen

| Settings | Photo Frame selected | Idle slideshow |
| --- | --- | --- |
| ![Idle screen in Settings](screenshots/settings.png) | ![Idle screen controls](screenshots/idle-settings.png) | ![Full-screen photo with the time in the bottom right](screenshots/idle-photos.png) |

Open **SET → Idle screen**. Tap **Show** to switch between **Clock** (default) and **Photo Frame**. Use **After** to choose **30 sec**, **1 min** (default), **2 min**, **5 min** or **Off**. The Core2 saves changes immediately. **Auto-dim** controls brightness independently.

* **Clock** uses your last watch face. You can change it here or in Clock.
* **Photo Frame** plays the [slideshow](#photo-frame) without its header or buttons. **Corner clock** shows the time at the bottom right and can be switched off. Adjust the style, speed, shuffle and portrait framing in **MORE → Photo Frame → SET**. If there are no photos or the card cannot be read, the clock takes over.

Tap **Preview** to see the idle screen immediately, even if the delay is off. Tap anywhere or press a pad to return to the previous screen. The first press only dismisses the idle screen. Passwords stay masked on return.

The stopwatch and Pomodoro continue counting. The clock rotates and photos stay in landscape. A quarter turn or desk double knock can still mark a lap and bring Activity back. A Pomodoro alarm takes priority. The clock needs a valid local time. When the video player is open, Photo Frame is displaying photos or Voice Memo is recording or playing, the device keeps the chosen brightness and skips the idle screen.

### Wi-Fi

Open **SET → Wi-Fi → Scan networks** to join from the device. When connected, use **Change network** to browse available networks. Use **ABC** for capitals, **123** for numbers, **#+=** for more symbols, and **Del** to remove a character. Tap **Join** when ready. The back arrow cancels a scan or connection attempt. For [USB setup](../README.md#set-up-wi-fi), the Mac launcher **Set Up Wi-Fi.command** is still available.

| Without a network | Already connected |
| --- | --- |
| ![Scan networks](screenshots/wifi.png) | ![Change network](screenshots/wifi-connected.png) |

In the simulator, Wi-Fi is a demo with fictional networks. Use a dummy password of at least eight characters to test the keyboard. **Offline test** demonstrates a failed connection. No Mac network settings are changed.

From the project root, `make preview` runs the simulator with fresh quotes. `make snapshot` refreshes the offline data and renders the screens under `build/screens`. A failed refresh leaves the previous offline file in place. Both commands request public prices and may take several seconds.

## Buttons

| Hold shortcuts | Motion preferences | Adjusting Focus |
| --- | --- | --- |
| ![Button settings](screenshots/buttons.png) | ![Motion settings](screenshots/motion.png) | ![Picking 40 minutes](screenshots/focus-drag.png) |

**Tap** the left, center or right pad for the action above it. The action fires when you release. **Hold** for 0.65 seconds to launch a shortcut instead. A bar at the top shows the destination and fills as you hold. After the shortcut opens, lifting your finger has no further effect. When the display is dim, the first press only wakes it.

With vibration enabled, each pad gives a light pulse on contact. A slightly stronger second pulse marks the moment the hold shortcut launches. The Core2 ignores motion readings during motor pulses and briefly afterward.

Open **SET → Buttons** and tap the arrows on each row to change a shortcut. Changes save immediately. The choices are Home, the six Home tiles, Activity and Settings. Tap **Done** to return.

| Screen | A · Left | B · Center | C · Right |
| --- | --- | --- | --- |
| **Default hold shortcuts** | **Home** | **Focus** | **Markets** |
| Home | Level | Stopwatch | Dice |
| More tools | Activity | Photo Frame | Voice Memo |
| Focus | Reset | Start, pause or resume | Skip |
| Stopwatch | Reset when stopped | Start or stop | Lap when running |
| Activity | Log | Start or stop | Lap or retry save |
| Lap log | Newer | Activity | Older |
| Photo Frame | Previous photo | Pause, play or retry | Next photo or Demo |
| Frame settings | — | Done | — |
| Idle screen settings | Preview | Done | Done |
| Video library | Previous page | Rescan or play folder | Next page |
| Video player | Previous clip | Play or pause | Next clip |
| Voice Memo | Play or stop | Record, save or retry | Next memo |
| Level | Set zero or reset | Lock edge | Lock back |
| Locked slope | Unlock | Check now if shown | Check now if shown |
| Dice | Change dice count | Roll | Roll |
| Clock | Previous face | Next face | Next face |
| Top 6 | Lower left ticker | Lower middle ticker | Lower right ticker |
| Value | Back | Switch 1M / 5D | List |
| Market list | Previous page | Back | Next page |
| Stock chart | Previous symbol | Switch 1D / 1M | Next symbol |
| Settings | Motion | Buttons | Wi-Fi |

If a ticker column has a single entry, its pad opens that entry. In Motion, A goes back. The Wi-Fi pads follow the visible bottom controls. Tap any pad to acknowledge a completed Focus session.

## Clock faces

In Clock, tap a face to advance, or flick left or right to move in either direction. The selection survives a restart. Rotation keeps the same face. After the auto-dim delay, Clock stays at 85% of your chosen brightness and responds to the first tap. Select **Never** to keep it at full chosen brightness.

| Analog | Digital |
| --- | --- |
| ![Analog face](screenshots/clock.png) | ![Digital face](screenshots/clock-digital.png) |

| Orbit | Flip | Field |
| --- | --- | --- |
| ![Portrait time rings](screenshots/portrait-orbit.png) | ![Portrait split-flap display](screenshots/portrait-flip.png) | ![Portrait field watch](screenshots/portrait-field.png) |

Orbit's outer, middle and inner rings track hours, minutes and seconds. Flip stacks hours above minutes in portrait. Field moves the date window to keep it clear of the hands.

| Nixie | VFD |
| --- | --- |
| ![Portrait amber tube clock](screenshots/portrait-nixie.png) | ![Portrait calculator display](screenshots/portrait-vfd.png) |

Nixie draws amber digits behind fine mesh in curved glass tubes. VFD glows green under smoked glass, with fine wires across the digits and the current weekday lit above them. Both keep their own colors across themes. In portrait, hours sit above minutes. Every couple of minutes on average, one or two digits flicker, go dark briefly and recover. The gaps vary and timekeeping continues throughout. Choose any of the other five faces for a steady display.

## Motion controls

| Focus | Clock | Stopwatch |
| --- | --- | --- |
| ![Portrait timer](screenshots/portrait-focus.png) | ![Portrait clock](screenshots/portrait-clock.png) | ![Portrait stopwatch](screenshots/portrait-watch.png) |

Open **SET → Motion** to choose **Focus + UI**, **Screen only**, or **Off** for rotation. Other gestures have independent settings. Settings persist on the device.

* **Turn to time.** Open Focus in landscape with the screen facing you and the three pads at the bottom. Turn the device a quarter turn either way and hold for about 0.35 seconds to start or resume. Turn back to pause. Turning the unit flat on a desk leaves the timer alone. The gesture works on rest breaks too. A completed phase waits for acknowledgement.
* **Portrait.** Clock and Stopwatch also rotate. Turning them leaves the timers unchanged. **Screen only** gives Focus this behavior as well. In [Activity](#activity), a quarter turn marks a lap in either rotation mode. **Off** locks the display in landscape. A, B and C keep their logical left, middle and right actions in portrait.
* **Shake back.** A short shake with several fast reversals goes back one screen. In Dice, shaking rolls instead. Level ignores shakes while a slope is locked. Timer completion alerts still need a tap.
* **Side flick.** Move the entire device a short distance left or right, then stop. Keep the screen facing the same way. A deliberate push and stop works better than twisting your wrist.
* **Desk tilt.** Rest the device face up and level for half a second. Raise the left edge to navigate right, or the right edge to navigate left. Hold at about 25–40 degrees for a quarter second. Rest it flat again before the next tilt.
* **Lap knock.** [Activity](#activity) can detect two quick knocks on the desk using the accelerometer. Set sensitivity to **Normal**, **Sensitive**, **Firm** or **Off**.

| Screen | Left and right navigation |
| --- | --- |
| Home | Left opens Focus. Right opens Markets. |
| More tools | Return to Home. |
| Focus or stopped Activity | Open Stopwatch. Timers keep running. |
| Stopwatch | Left opens Focus. Right opens Activity. |
| Photo Frame or Voice Memo | Previous or next photo or saved memo. |
| Clock | Cycle through the seven faces. |
| Markets | Move through Top 6, Value and each page of the watchlist. A single chart cycles through tickers. |
| Level, Dice, Settings | Side navigation is disabled so that movement won't change these screens. |

In the Mac preview, **R** and **L** turn right or left. Press the same key again to return to landscape. **Backspace** simulates shaking. Use **←** and **→** for flicks, or hold **Shift** for desk tilt. In Level the arrows still simulate the bubble. The Mac sends gesture events directly. The motion tests replay synthetic sensor samples.

## More tools

Tap **MORE** beside **SET** or swipe horizontally across Home. Tap any row to open it. **A**, **B** and **C** open the first three tools. Swipe back to return to the six tiles. The rows show saved counts, **Live** during an Activity session or **No SD** when the card is unavailable.

| More tools | Photo Frame | Voice Memo |
| --- | --- | --- |
| ![Second Home screen](screenshots/tools.png) | ![Photo slideshow controls](screenshots/photos.png) | ![Selected voice memo](screenshots/memo.png) |

Activity uses internal flash. For photos, videos and audio, insert a **FAT32 microSD** card, open the tool and tap **Retry** if needed. The Mac simulator uses generated scenery, silent mock audio and a temporary lap log. It never reads your pictures or activates your microphone.

### Activity

| Current lap | Portrait | Lap log |
| --- | --- | --- |
| ![Current lap and total time](screenshots/activity.png) | ![Activity after a quarter turn](screenshots/portrait-activity.png) | ![Recent laps with end time, trigger and duration](screenshots/activity-log.png) |

1. Open **MORE → Activity** or swipe across the Stopwatch digits. The two timers run independently. Tap **Start** to begin a new session.
2. Hold the screen facing you, turn 90° either way and hold steady for about 0.35 seconds. Each quarter turn saves a lap and starts the next. A flat rest or direct half turn does nothing. On the Mac, press **R** to turn and **R** again to turn back.
3. For hands-free laps, put the Core2 flat, screen up, on a hard surface. Let it settle for half a second. Knock twice beside it about a quarter second apart. **Knock again** appears after the first hit. The second saves a lap and starts the next. The USB log labels these laps `knock`. Press **K** in the Mac preview to simulate a pair.
4. Tap **Lap** for a manual split. For manual laps only, turn off both **Rotation** and **Lap knock** in **SET → Motion**. Activity ignores shakes, flicks and desk tilts while running. A turn or knock pair can mark a lap through either idle screen. In other apps the timer keeps counting and motion won't mark laps.
5. Tap **Stop** to save the final interval. **Log** shows the last 12 saved laps, four per page, newest first. The first column gives the session and lap number. Use **Newer** and **Older** to browse.

If taps don’t register, try **SET → Motion → Lap knock → Sensitive** or move closer. A desk mat or soft case may absorb the vibration. Choose **Firm** if typing or other bumps trigger a lap.

Run `make export-laps` over USB after stopping. The new CSV in `build/laps/` includes all saved sessions, lap numbers, local start and end times, lap and total milliseconds, trigger and orientation. If the clock is unset, timestamps are blank and durations still work.

If a write fails, timing stops. Press **C · Retry** before restarting to save the pending lap. If storage is unavailable, Start is disabled. Pocket Kit only initializes a blank log partition and leaves unreadable existing data alone.

### Photo Frame

Put the images you want to send directly in one folder on the Mac. Install ImageMagick once with `brew install imagemagick`. Connect the Core2 over USB, stop other serial tools, then run `make photos DIR="$HOME/Pictures/Core2"` with your folder path.

The uploader processes files in name order, skipping hidden files, symlinks and subfolders. It converts formats such as JPEG, PNG and HEIC locally, strips metadata and fits the whole photo into 320 × 240. You can run the same command again. It compares the fitted JPEG contents against the card and skips matches even if a file was renamed. Images that produce a different JPEG get a new slot. Removing a photo from the Mac folder leaves its copy on the card.

For vertical photos, the Mac also makes a full-screen 4:3 crop. Apple Vision runs locally and helps keep faces and other subjects in view. The crop can zoom up to 2× further for a small subject. Without a detection, the Mac uses the center. The first repeat upload of an older portrait adds just the missing crop under `/PocketKit/Zoom`. Both views share one gallery slot. Use **Fit** to see the entire image.

For direct card loading, use baseline JPEGs up to 96 KiB named `/PocketKit/Photos/P0000001.JPG`, `P0000002.JPG` and so on. Only the Mac uploader creates portrait crops.

Open **MORE → Photo Frame**. In an empty gallery, **Demo** previews three generated landscapes without writing anything to the card. Swipe left for the next picture or right for the previous one. Tap the image to hide or reveal controls. **B** pauses the slideshow or resumes it.

Tap **SET** inside Photo Frame to configure the following options. Your choices survive a restart.

| Setting | Choices | Default |
| --- | --- | --- |
| Style | Clean, CRT, CRT + noise | Clean |
| Next photo | 5, 10 or 30 seconds, 1 or 5 minutes | 10 seconds |
| Hide bars | 2, 4, 8 or 15 seconds | 4 seconds |
| Order | In order, Random | In order |
| Portrait | Fill, Fit | Fill |

| Clean | CRT | CRT + noise |
| --- | --- | --- |
| ![Full-screen landscape](screenshots/slideshow.png) | ![CRT scanlines and curved edges](screenshots/photo-crt.png) | ![CRT with subtle moving grain](screenshots/photo-noise.png) |

The [frame settings](screenshots/frame-settings.png) pause automatic changes until you return. **Random** shuffles once per visit and plays every photo before repeating. **Prev** retraces that order. The first tap when the bars are hidden only reveals them. The CRT effect is drawn on the display and leaves the files untouched.

### Videos

| Library | Playback with CRT |
| --- | --- |
| ![Films and folders in the video library](screenshots/videos.png) | ![Player with the timeline and volume](screenshots/player.png) |

[Prepare videos on your Mac](../README.md#add-videos). Open **MORE → Videos** and tap a title. Inside a folder, choose **Play all** or tap a clip to start there. Playback continues through the remaining titles, then stops. A movie opened from the library root plays on its own.

| Gesture | Action |
| --- | --- |
| Swipe up or down | Raise or lower speaker volume |
| Swipe right or left over the picture | Seek forward or back, up to 90 seconds per swipe |
| Drag the visible timeline | Seek anywhere in the movie |
| Tap the left or right third | Previous or next clip in the same folder, wrapping at the ends |
| Tap the middle | Pause or resume |
| Tap the upper right style button | Cycle through Clean, CRT scanlines and CRT+ with moving grain |
| Tap the back arrow | Return to the folder or library |

The controls hide after a few seconds of playback. Tap the middle to pause and bring them back. The simulator uses a still landscape and silent playback to preview the controls.

### Voice Memo

![Voice Memo recording with elapsed time and a live level meter](screenshots/recording.png)

Open **MORE → Voice Memo** and tap **Record**. Look for **REC** and a moving input meter. Tap **Save** when done. The Core2 also ends and saves the recording at 60 seconds, when you leave the screen or when a Focus alarm interrupts. If saving fails, keep the device powered, check the card and tap **Retry**. The unsaved recording is held in memory.

Tap the side arrows to select a recording, then **Play** to listen through the speaker. Memos are 16 kHz, 16-bit mono WAV files under `/PocketKit/Memos`. Stop playback and run `make export-memos` to copy all saved memos into a new folder under `build/memos/`.

**Privacy** — [USB exports](../README.md#more-tools) keep the originals on the device or card. The files are unencrypted and exports need no password. Keep the Core2, card and exported files private.

## Copy a slope with Level

| Pick a reference | Correct the slope | Hold steady |
| --- | --- | --- |
| ![Level](screenshots/level.png) | ![Raise right](screenshots/slope-adjust.png) | ![Matched](screenshots/slope-match.png) |

1. Rest the Core2 on the reference surface. Once steady, tap the middle of the screen to use the lock shown in the header. It suggests **Edge** when upright and **Back** when lying flatter. You can always pick either button directly, especially **Lock back** when pressed against a wall.
   * **Lock edge** copies the slope along the bottom edge. A positive angle means the right end is lower. You can tip the display toward you without changing the reading.
   * **Lock back** compares tilt in two directions. Press the back flush against a wall or lay it on a surface. Keep the same edge pointing up on both walls, or pointing the same way on both tabletops.
2. Move to the second surface using the same contact points. If the transfer was so gentle that the prompt stays on screen, tap **Check now**.
3. Follow the hint to adjust the second surface. The big number is the remaining angular difference. With **Lock back**, the reference is the inclination from face up, and the difference also accounts for the direction of tilt.
4. Hold within 0.5° for about 0.4 seconds. A green check and **MATCHED** appear. The screen brightens briefly and the check stays visible while aligned. Move again to compare another surface, or tap **Unlock** or the back arrow to release the reference.

The reference is independent of **Set zero** and lasts until unlocked or restarted. The 0.5° threshold is for casual alignment. Gravity alone cannot measure a compass heading or the angle between two vertical walls.

In the Mac preview, press **E** to stand the device up or lay it flat. Use **←** and **→** to lower the left or right edge, and **↑** and **↓** to change the front-to-back tilt. Hold **Shift** for 0.1° steps. **Space** returns the device to flat.

## Markets

| Comparison | Combined value |
| --- | --- |
| ![Fictional ticker comparison](screenshots/compare.png) | ![Illustrative holdings](screenshots/value.png) |

1. **Top 6** ranks known USD positions by share count times the latest available price. The color keys run from largest to smallest, left to right. Each line starts at 0% on the first common trading date. Tap **1M** to switch to **5D** or tap a ticker to inspect it.
2. **Value** shows the estimated combined dollar value of exactly those six holdings. Tap a point to see its date and estimated value. Tap it again for the latest estimate. **Saved** marks cached data.
3. **List** includes watch-only symbols too. Tap the page number for the next five. Tap any ticker for its one-day or one-month chart. The quote timestamp is UTC. A fund with one daily valuation can have a single point in the one-day view.

The group plots use up to a month of daily closes, or the last five common sessions. The value for each date is the sum of shares times closing price for the six selected symbols. Shares stay fixed across the chart. Trades, deposits, distributions and cash balances are excluded. This estimates the value of a fixed group of positions. It cannot reproduce historical brokerage balances or total investment returns.

The optional local watchlist in `symbols.local` supports up to 12 comma-separated tickers. The optional `portfolio.local.json` maps a subset to positive share counts, with one combined quantity per ticker. For example, `{"AAA": 1.25, "BBB": 3}` uses fictitious symbols. Share counts are a snapshot and do not sync from a broker automatically. Update the local file after a trade and run `make snapshot` for the offline simulator or `make sync` for the device. The comparison waits for the data needed to rank positions. Without a portfolio, Markets opens the watchlist.

The feed uses Yahoo Finance chart data. Quotes can be delayed and the endpoint can change or rate-limit requests. The Mac fetches prices every five minutes. The device can refresh the active screen over Wi-Fi while awake. No account credentials, order placement or trading functions are involved.

## Other tools

| Clock | Stopwatch | Dice |
| --- | --- | --- |
| ![Analog clock](screenshots/clock.png) | ![Stopwatch](screenshots/watch.png) | ![Dice](screenshots/dice.png) |

| App | Controls |
| --- | --- |
| Focus | Drag up or down on the idle time digits or use the minus and plus buttons to set 5–60 minutes in five-minute steps. Each step you scroll gives one short haptic tick. Start, pause, reset or skip with the bottom controls. A tap on the digits leaves the timer idle. A partially completed session keeps its duration until reset. The four marks above the countdown light up with completed sessions. Breaks are five minutes, with 15 minutes after four completed sessions. A completion alert waits for a tap before the next phase. |
| Clock | Tap to cycle through seven faces. USB setup sets local time on the Core2 RTC. Reconnect after a timezone change or if the RTC loses time. |
| Level | Tap Set zero for a relative reading and Reset to return to absolute angles. Use Lock edge or Lock back to copy a slope. |
| Stopwatch | Tap the elapsed time to start or stop. The bottom controls also let you take laps or reset while stopped. The most recent lap is shown. |
| Dice | Choose one or two dice. Tap Roll or shake the device. |

Focus and Stopwatch continue when switching screens. Powering down or restarting clears running timers. By default, the [idle screen](#idle-screen) appears after one minute. Tap to return to the previous screen.
