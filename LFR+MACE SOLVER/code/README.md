# Meshmerize | Nano firmware

Open **Meshmerize.code-workspace** in VS Code. **Meshmerize/Robot.cpp** reads the eight sensors and controls the motors. **Meshmerize/CourseMap.cpp** learns the junctions and selects the route. Adjust chassis settings in **Meshmerize/Settings.h**.

## Build and upload

In Arduino IDE, choose **File > Open** and select [Meshmerize.ino](Meshmerize/Meshmerize.ino) for the competition firmware, [motor_check.ino](../firmware/motor_check/motor_check.ino) for motor tests, or [sensor_check.ino](../firmware/sensor_check/sensor_check.ino) for sensor tests. Select **Arduino Nano**, **ATmega328P**, and the COM port that appears when you connect the USB data cable. Click **Upload**. Build outputs go under `code/build/` and are not committed; record the SHA-256 of the `.hex` you flash before depositing the bot, since code changes after deposit are not allowed.

Press **Ctrl+Shift+B** to build. The first build installs any missing Arduino CLI or AVR core automatically. To install or repair the tools separately, use Terminal → Run Task → **Install Arduino tools on C**. With a Nano connected, **Upload to Nano** asks for the COM port and bootloader. Choose atmega328 first. Older Nano clones may need atmega328old for upload. The setup task needs internet access. It installs Arduino CLI and arduino:avr 1.8.6 under `%LOCALAPPDATA%\MeshmerizeTools`. On Linux or macOS use the Arduino IDE or `arduino-cli compile --fqbn arduino:avr:nano Meshmerize`. EEPROM ships with the AVR core. Builds go under code/build. No VS Code extension is required.

## Pin map

| Nano | Connection |
| --- | --- |
| A0–A7 | Robojunkies analog outputs 0–7 |
| D5 / D6 | TB6612 PWMA (left) / PWMB (right) |
| D7 / D8 | AIN1 / AIN2 |
| D9 / D10 | BIN1 / BIN2 |
| D4 | STBY |
| D2 | Normally open start button to GND |
| D12 | Red finish LED through a series resistor to GND |
| D13 | Built-in status LED |
| D3 | Optional **SAFE** jumper to GND: no arc turns, replay at 150/190 PWM |
| D11 | Optional **EXPLORE** jumper to GND: explore past the finish (see below) |

Both jumpers are read at every start, so they can be fitted or removed between runs without reflashing. Code changes after the bot is deposited are not allowed, so these are the only on-site behaviour switches.

See ../README.md and ../POWER_OPTIONS.md for the existing hardware and power layout. Before a floor run, use the bring-up sketch with wheels raised to verify the two forward motor directions and sensor order. Copy any polarity changes into Settings.h before building the competition sketch.

## Track procedure

1. On first boot, the built-in LED gives one short flash per second. Place all eight sensor faces over a white sample at running height (the finish box works well) and tap the button. At two short flashes per second, place all eight over the dark background and tap again. One short flash per second again means insufficient contrast on at least one channel.

   **While stationary, the built-in LED always shows what the next tap will do:**

   | LED | Next tap |
   | --- | --- |
   | Steady on | Route saved: **replay** (actual run) |
   | Slow blink, 1 Hz | No route: **dry run from START**, route is saved |
   | Fast blink, 4 Hz | Dry run was interrupted: single tap = **checkpoint explore** (not saved); **double tap** = fresh dry run from START (saved) |
   | Flicker, 10 Hz for 2 s | A stop or fault just happened, then one of the patterns above |

2. Place the bot centred on the start line facing into the maze. Tap and release once on the organiser's signal; the bot moves 0.2 s after release. At a junction the bot takes an unused exit, preferring straight to save a pivot. When it has tried every exit at the current junction, it takes the shortest known way to one with an unused exit. Sustained wide white lights the red LED, which then stays lit even if the bot is stopped or drifts over the box edge while parking. The bot drives about 20 cm from the box edge, stops and saves the route. Wait for the steady built-in LED before cycling power.
3. Return the bot to the same start position and heading. Tap once for actual-run replay. Calibration and the route survive a power cycle. Pressing the button during motion stops the motors. For an actual-run restart, place it back at the **start** and tap. Replay starts at the first turn.
4. **Recalibrate without losing the route:** hold the stationary bot's button until the built-in LED turns on (2 s), release, then repeat the white and black samples. The saved route is kept.
5. **New maze:** keep holding until the LED starts flickering (5 s), release, then repeat the samples. This clears the saved route and the interrupted-dry-run flag. Do this before the dry run on a new arena.

### Geometry and tuning

Use a 30 mm white line, a 90-degree corner, a T, a cross, a dead end and a 400 mm white square. Use the installed sensor height, wheels and battery. First verify that when the line lies to the right, the left wheel speeds up. Then tune one parameter at a time.

| Observation | Adjustment |
| --- | --- |
| Axle stops before or past the branch centre | Time travel from initial outer-sensor detection to axle alignment at probePWM. Enter that time as probeMs. |
| Centre sensors pick up the old line during a turn | Measure a quarter turn and a reversal at pivotPWM. Set quarterMinMs and backMinMs to exclude the wrong line while allowing acquisition of the intended exit. |
| Replay arc turns overshoot or exit too early | Arcs start arcStartMm after the side sensors first see the branch (distance, not time, so T, + and one-sided junctions match). Adjust arcStartMm, arcOuterPWM, arcInnerPWM and arcMinMs so a 90-degree sweep ends on the new line; set arcExitCm to how far along the new corridor the axle ends. Fit the SAFE jumper to fall back to in-place pivots without reflashing. |
| False double-trigger right after a corner | Raise postTurnBlankMs (or rely on useLookAhead = true, which gates junctions over the first 40% / up to 8 cm of each planned corridor). |
| Cross triggers finish, or the chassis parks outside the square | Time the broad-white pattern at a slow crossing and at the finish. Set finishMs above the longest crossing interval. finishTravelCm measures the total advance from first wide white at parkPWM. Its 20 cm default puts the axle 13.4 cm inside the box: 6.7 cm clear behind the CAD deck tail and about 19 cm clear ahead of the nose. Verify with the real chassis. |
| Oscillation or overshoot | Start by lowering learnPWM and replayPWM if the physical floor is slick. Tune proportionalPWM, then derivativePWMms. Increase learnStraightPWM and replayStraightPWM only after repeated clean crossings and corners. On replay, useLookAhead slows toward replayPWM within lookAheadBrakingCm of a turn. |
| Dead end confused with track loss | A blank after centred tracking is a dead end only after deadEndCm (3 cm) of black, so tape joints are ignored. After strong sideways error the bot steers toward the last sighting for lineRecoveryMs, then pivots that way for lineSearchMs before faulting. Check both behaviours on tape at race speed. |
| Distances disagree across speeds or opposite directions | Drive a measured 100 cm under load at two constant PWMs to find motorDeadbandPWM, then set dutyMsPerCm to (PWM - motorDeadbandPWM) * elapsed ms / 100. |
| Estimated fastest route takes too many turns | Measure learnCsPerCm, replayCsPerCm, quarterTurnCs, and aboutTurnCs at a junction in centiseconds so both dry-run backtracking and replay planning avoid unnecessary pivots. |

### Which path gets saved?

The Nano records each corridor it traverses. A node records the directions of its exits and its estimated position. The eight optical channels see the exits. Forward motor commands integrated over time estimate corridor length. On a known corridor the stored link identifies the far end. On a new approach the bot accepts a revisited junction only when the position, exits and available return connection agree. Wheel slip can still cause missed or mistaken matches.

With **preferShortestDistance = true**, the Nano finds the shortest measured distance to the finish on the observed graph. Among equal distances, it uses the estimated quickest route including turn costs. This is the competition default because the rules award points for the shortest path. With the setting **false**, the estimated quickest route may take a longer corridor to avoid pivots. A hidden shortcut can remain unexplored when the bot first reaches the finish.

The map holds 48 nodes, including the start, bends, intersections, dead ends and finish. A revisited junction is matched to the nearest compatible mapped junction within a tolerance that grows with the loop being closed (odometryDriftPct of the mapped distance back plus the new corridor, capped at maxMatchCm); exits seen on only one visit are merged, not treated as a conflict. If a known corridor's length disagrees badly or the map fills, the bot switches to left-hand exploration and keeps a physically travelled turn sequence with dead ends removed. This fallback can revisit loops. After the finish, the optional bench serial report at 115200 baud says **Mapped route**, **Travelled route**, or **Route unavailable**. The Nano stores up to 192 turns and their count in 49 bytes, down from 193 bytes. On boot it can also read a valid route saved by the earlier firmware. For a new course, use the 5 s hold to clear the old route.

### Explore past the finish (EXPLORE jumper on D11)

Without the jumper the dry run ends the first time the bot reaches the box, so a shorter route behind an unexplored exit is never seen, and the 30 shortest-path points and the replay-time points depend on that. With the jumper:

1. On first reaching the box the bot stops and **saves the best route found so far** (a fault after this still leaves a valid route).
2. It works out whether any unexplored exit could still give a shorter route: known distance from START to that junction plus straight-line distance to the box, compared with the best route. If none can, it parks as usual.
3. Otherwise it reverses to where it first saw the box, U-turns, explores only those exits, and returns to the box once nothing useful is left, or earlier if dryBudgetMs (150 s) would be exceeded. The red LED lights on the final arrival.

On the sample arena this adds ~18 s of dry time with no gain; on the hidden-shortcut test arena it turns a 2.5 m route into a 1.5 m one. **Ask the organisers whether the bot may leave the box after reaching it** before using this in a match.

### Calibrating odometry (dutyMsPerCm, motorDeadbandPWM, odometryDriftPct)

The firmware prints a line per junction at 115200 baud during a dry run: `J cm=<leg length> exits=<bits> move=<turn>`. On a practice board:

1. Lay a straight 100 cm line with a T at the end. Run at two battery levels. If `cm` reads 100·k, multiply dutyMsPerCm by k.
2. Repeat with learnPWM/learnStraightPWM changed by ±30. If short legs read long relative to long legs, raise motorDeadbandPWM.
3. Run a square loop several times. The worst disagreement between the mapped and true positions over the loop, as a percentage of the loop, is the minimum odometryDriftPct.
4. The finish report also prints `Untouched RAM bytes` on the Nano; keep it above ~150.

Wheel encoders would remove most of this error. N20 motors with magnetic encoders are a drop-in size; one channel per wheel on D3 (INT1) and D11 (pin-change) would need the SAFE/EXPLORE jumpers moved, and the leg odometry in `tick()` to count pulses instead of PWM·ms.

### Hardware hardening

- Solder or hot-glue the Nano and every breadboard jumper. A loose sensor wire looks like a dead end, and a glitch on D2 stops the bot as if the button were pressed.
- Add 220–470 µF across TB6612 VM–GND (short-brake and reversal push current back into a buck regulator) plus 100 nF across each motor's terminals.
- Distance is PWM × time, valid only while the 6 V motor rail is regulated. Find the pack voltage where it drops out, start every run at ≥ 8.0 V, and keep a charged identical spare.
- The rear skid now has a 4 mm dome (re-export `Rear_skid.stl` with OpenSCAD: `python design/Pitlane/source/export_parts.py`). Polish it or add PTFE tape; marking the arena disqualifies. Check at full-speed braking that the sensor board never touches the floor.

### Match timing and restarts

Page 4 of the supplied PDF allows **3:00 dry and 2:30 actual**. Dry overrun comes out of actual-run time. The firmware reports elapsed milliseconds and compares a continuous dry attempt with the team’s **2:00 practice target** after stopping. It continues seeking the finish past 2:00. The organisers keep the official clock.

Checkpoints are unmarked. The rules allow three restarts across both runs. After an interrupted dry attempt, a single tap explores from the designated checkpoint with the mapper (not wall-following, so it cannot circle a loop), but it cannot identify the missing start-to-checkpoint path, so that attempt is not saved. If the bot is instead placed at START (for example for the actual run when no route was saved), **double-tap**: it runs a full mapped exploration from START and saves the route. An actual-run restart reloads the saved route from the start.

## Verification

In VS Code, use **Terminal → Run Task → Test firmware and course planner**. It uses MinGW g++ on this PC. The same task can run from the code folder:

```powershell
.\board.ps1 -Action Test
```

On Linux or macOS, from the `code` folder:

```sh
for t in robot course; do g++ -std=c++11 -O2 -Wall -Wextra -Werror -Itest/mock test/${t}_test.cpp Meshmerize/CourseMap.cpp -o /tmp/${t}_test && /tmp/${t}_test; done
```

The controller suite supplies synthetic ADC, button, clock and EEPROM values. The planner suite uses a PC-only reconstruction of Figure 1 with approximate centreline distances. The ideal test explored 18.34 m and saved a 6.58 m replay with 17 decisions. An independent calculation over the entire fixture also gave 6.58 m. With a repeatable +/-1 cm error, and with a harsher case (east-west legs read 6% long, north-south 4% short, and 16 side exits missed on revisits), replay stays at 6.58 m. The original exact-match loop closure abandoned mapping in the harsher case. A second arena hides a 150 cm shortcut behind a 250 cm first route; with the explore jumper the bot finds and saves the 150 cm route. Hardware time and distance depend on the real course, battery, sensor position and traction.

The full-drive test runs the production controller against eight simulated optical readings. Wheel outputs move a differential-drive model across 30 mm tape and a 400 mm finish square. Simulated time runs from button release until the bot parks. Each replay starts after the firmware reloads its EEPROM route. Current results (Linux g++, `-O2`):

| Arena / wheels | Dry run | Saved-route replay | Saved route |
| --- | ---: | ---: | ---: |
| Figure 1, nominal | 56.3 s | 15.6 s | 6.58 m (optimum) |
| Figure 1, left 90% / right 92% | 60.9 s | 15.3 s | 6.58 m |
| Figure 1, explore jumper | 74.8 s | 15.6 s | 6.58 m (no gain, +18 s dry) |
| Hidden shortcut, no jumper | 6.9 s | 5.2 s | 2.50 m |
| Hidden shortcut, explore jumper | 17.2 s | 3.9 s | 1.50 m (optimum) |

The model uses the Pitlane CAD geometry: 112 mm wheel track, 66 mm optical lead, 11.8 mm optical pitch, 6.7 mm-behind-axle deck tail (the parking check), 3 mm optical transition and 4200 PWM-ms/cm at nominal speed. Motor response is instantaneous with no deadband and no tyre slip, so real times will be longer (a review estimated 70–85 s dry and 16–20 s replay). The earlier README quoted a Python `TrackRun` model that is not in this repository; those numbers have been replaced. The fixture is compiled only by the desktop test task.

## Match-day checklist

1. Before depositing: build, flash, record the `.hex` SHA-256; run a full dry + replay on the practice board with the jumpers you intend to use.
2. Charged pack (≥ 8.0 V) fitted; spare charged.
3. Calibration (1 minute allowed): hold 5 s (LED flickers) for a new arena, release, white sample on the finish box, black sample on the floor. The LED then blinks at 1 Hz: next tap = dry run.
4. Dry run: tap on the signal. Avoid dry restarts: a checkpoint restart cannot save a route.
5. LED steady = route saved, next tap replays. Carry the bot to START with the same heading. Tap on the signal.
6. If a replay faults, restart from START (single tap). On the second replay restart, consider fitting the SAFE jumper first.
7. If the dry run never completed (LED blinking at 4 Hz), the actual run must start at START: **double-tap** so the bot maps from START and saves the route.

## References

- [Supplied Techfest Meshmerize problem statement](../Meshemerize_Problem_Statement_compressed_9j4WcWa.pdf) — competition rules, finish, timings and restart positions.
- [Team hardware and wiring notes](../README.md) and [Pitlane chassis CAD](../design/Pitlane/Pitlane.scad).
- Earlier build references: [RawanMostafa08 Nano maze solver](https://github.com/RawanMostafa08/MazeSolver-LineFollower), [King of Maze on Instructables](https://www.instructables.com/Line-Follower-Robot-King-of-Maze/), [King of Maze on Hackster](https://www.hackster.io/school-of-iot/line-follower-robot-king-of-maze-500732). The Instructables body and Hackster page could not be retrieved during implementation.
- [Pololu 3pi maze solving](https://www.pololu.com/docs/0J21/8) — turn selection and route simplification.
- The forum discussion motivated testing cancellation of dead-end turns. Its linked tutorial assumes a maze without loops. [Arduino Forum](https://forum.arduino.cc/t/line-maze-solver-w-shortest-path-algorithm/353640) · [EmbedJournal](https://embedjournal.com/shortest-path-line-follower-robot-logic-revealed/)
- The Technex team's README describes an eight-channel QTR RC array, PID and a modified left-hand rule for overhead markers. This Nano uses calibrated analog values and two-sample side-exit detection. [MazeExplorer 2019](https://github.com/nishantkr18/MazeExplorer-2k19-Technex)
- King of Maze describes map learning and weighted shortest-path search. Its encoder-based distance measurement informed the distinction between measured wheel travel and this bot's estimated distances. The competition build plans entirely onboard. [Hackaday project](https://hackaday.io/project/190483-line-follower-robot-king-of-maze) · [Build instructions](https://hackaday.io/project/190483/instructions)
- [Arduino Nano](https://docs.arduino.cc/hardware/nano), [Robojunkies eight-sensor analog array](https://www.robojunkies.com/products/8-sensor-array-analog), [Toshiba TB6612FNG datasheet](https://toshiba.semicon-storage.com/info/datasheet_en_20141001.pdf?did=10660).
- [Arduino CLI getting started](https://docs.arduino.cc/arduino-cli/getting-started/) — board core, compilation and upload.
