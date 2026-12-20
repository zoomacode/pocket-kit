# Pocket Kit controls

[Installation and first run](../README.md) · [Buttons](#buttons) · [Gestures](#motion-controls) · [Level](#copy-a-slope-with-level) · [Markets](#markets)

Screenshots come from the simulator with fictional market data.

## Try it on this Mac

Double-click **Pocket Kit.command** in Finder for an offline preview using the last local snapshot. Click the tiles and the back arrow. Tap or hold the **A**, **B** and **C** keys to simulate the pads below the screen. Press **Esc** to quit. In Level, the arrow keys tilt the simulated device and Space levels it. The simulator shows a sample battery level.

Press **1** to see the 320×240 layout, **2** for the default double size, or **3** for triple size. The simulator magnifies the same pixels the Core2 draws. Both use [pre-rendered JetBrains Mono and Inter](../include/fonts/README.md) with fixed-width digits.

## Settings and themes

| Terminal | Amber | Neon |
| --- | --- | --- |
| ![Terminal](screenshots/home.png) | ![Amber](screenshots/amber-home.png) | ![Neon](screenshots/neon-home.png) |

Tap **SET** in the top right of Home, or press **S** on the Mac from Home. Tap **Theme** to switch instantly between three looks. The Core2 remembers changes across restarts. The Mac preview keeps its own settings in `build/sim-prefs.txt`.

| Theme | Home screen |
| --- | --- |
| Terminal | Default. Thin frames, colored title strips and live readings in JetBrains Mono. |
| Amber | The same instrument layout in warm amber. The comparison chart retains six distinct colors. |
| Neon | Colorful icons and Inter labels. |

The Terminal and Amber market tile shows the first watchlist symbol. A dot in its title strip indicates cached data. Open Markets to refresh it. The level shows tilt relative to the current zero. The other tiles show the countdown, time, stopwatch and last dice total.

Use the arrows to change brightness from 20% to 100% or set auto-dim to 30 seconds, 1 minute, 2 minutes, 5 minutes or Never. **Vibration** controls button feedback and the Focus completion alert. **Wi-Fi** shows the current connection and market feed status. To configure or change networks, plug in the Core2 and double-click **Set Up Wi-Fi.command** on the Mac.

From the project root, `make preview` runs the simulator with fresh quotes. `make snapshot` refreshes the offline data and renders the screens under `build/screens`. A failed refresh leaves the previous offline file in place. Both commands request public prices and may take several seconds.

## Buttons

| Hold shortcuts | Motion preferences | Adjusting Focus |
| --- | --- | --- |
| ![Button settings](screenshots/buttons.png) | ![Motion settings](screenshots/motion.png) | ![Picking 40 minutes](screenshots/focus-drag.png) |

**Tap** the left, center or right pad for the action above it. The action fires when you release. **Hold** for 0.65 seconds to launch a shortcut instead. A bar at the top shows the destination and fills as you hold. After the shortcut opens, lifting your finger has no further effect. When the display is dim, the first press only wakes it.

With vibration enabled, each pad gives a light pulse on contact. A slightly stronger second pulse marks the moment the hold shortcut launches. The Core2 ignores motion readings during motor pulses and briefly afterward.

Open **SET → Buttons** and tap the arrows on each row to change a shortcut. Changes save immediately. The choices are Home, the six apps and Settings. Tap **Done** to return.

| Screen | A · Left | B · Center | C · Right |
| --- | --- | --- | --- |
| **Default hold shortcuts** | **Home** | **Focus** | **Markets** |
| Home | Level | Stopwatch | Dice |
| Focus | Reset | Start, pause or resume | Skip |
| Stopwatch | Reset when stopped | Start or stop | Lap when running |
| Level | Set zero or reset | Lock edge | Lock back |
| Locked slope | Unlock | Check now if shown | Check now if shown |
| Dice | Change dice count | Roll | Roll |
| Clock | Switch face | Switch face | Switch face |
| Top 6 | Lower left ticker | Lower middle ticker | Lower right ticker |
| Value | Back | Switch 1M / 5D | List |
| Market list | Previous page | Back | Next page |
| Stock chart | Previous symbol | Switch 1D / 1M | Next symbol |
| Settings | Motion | Buttons | Wi-Fi |

If a ticker column has a single entry, its pad opens that entry. In Motion and Wi-Fi, A goes back. Tap any pad to acknowledge a completed Focus session.

## Motion controls

| Focus | Clock | Stopwatch |
| --- | --- | --- |
| ![Portrait timer](screenshots/portrait-focus.png) | ![Portrait clock](screenshots/portrait-clock.png) | ![Portrait stopwatch](screenshots/portrait-watch.png) |

Open **SET → Motion** to choose **Focus + UI**, **Screen only**, or **Off** for rotation. The other three gesture switches are independent. Settings persist on the device.

* **Turn to time.** Open Focus in landscape with the screen facing you and the three pads at the bottom. Turn the device a quarter turn either way and hold for about 0.35 seconds to start or resume. Turn back to pause. Turning the unit flat on a desk leaves the timer alone. The gesture works on rest breaks too. A completed phase waits for acknowledgement.
* **Portrait.** Clock and Stopwatch also rotate. Turning them leaves the timers unchanged. **Screen only** gives Focus this behavior as well. **Off** locks the display in landscape. A, B and C keep their logical left, middle and right actions in portrait.
* **Shake back.** A short shake with several fast reversals goes back one screen. In Dice, shaking rolls instead. Level ignores shakes while a slope is locked. Timer completion alerts still need a tap.
* **Side flick.** Move the entire device a short distance left or right, then stop. Keep the screen facing the same way. A deliberate push and stop works better than twisting your wrist.
* **Desk tilt.** Rest the device face up and level for half a second. Raise the left edge to navigate right, or the right edge to navigate left. Hold at about 25–40 degrees for a quarter second. Rest it flat again before the next tilt.

| Screen | Left and right navigation |
| --- | --- |
| Home | Left opens Focus. Right opens Markets. |
| Focus or Stopwatch | Switch between the two timers without stopping them. |
| Clock | Switch between digital and analog. |
| Markets | Move through Top 6, Value and each page of the watchlist. A single chart cycles through tickers. |
| Level, Dice, Settings | Side navigation is disabled so that movement won't change these screens. |

In the Mac preview, **R** and **L** turn right or left. Press the same key again to return to landscape. **Backspace** simulates shaking. Use **←** and **→** for flicks, or hold **Shift** for desk tilt. In Level the arrows still simulate the bubble. The Mac sends gesture events directly. The motion tests replay synthetic sensor samples.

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
| Clock | Tap the face to switch between analog and digital. USB setup sets local time on the Core2 RTC. Reconnect after a timezone change or if the RTC loses time. |
| Level | Tap Set zero for a relative reading and Reset to return to absolute angles. Use Lock edge or Lock back to copy a slope. |
| Stopwatch | Tap the elapsed time to start or stop. The bottom controls also let you take laps or reset while stopped. The most recent lap is shown. |
| Dice | Choose one or two dice. Tap Roll or shake the device. |

Focus and Stopwatch continue when switching screens. Powering down or restarting clears running timers. The screen dims after one minute of inactivity by default. A tap wakes it.
