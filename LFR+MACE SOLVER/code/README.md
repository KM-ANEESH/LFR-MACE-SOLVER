# Meshmerize | Nano firmware

Open **Meshmerize.code-workspace** in VS Code. **Meshmerize/Robot.cpp** reads the eight sensors and controls the motors. **Meshmerize/CourseMap.cpp** learns the junctions and selects the route. Adjust chassis settings in **Meshmerize/Settings.h**.

## Build and upload

In Arduino IDE, choose **File > Open** and select [Meshmerize.ino](Meshmerize/Meshmerize.ino) for the competition firmware, [motor_check.ino](../firmware/motor_check/motor_check.ino) for motor tests, or [sensor_check.ino](../firmware/sensor_check/sensor_check.ino) for sensor tests. Select **Arduino Nano**, **ATmega328P**, and the COM port that appears when you connect the USB data cable. Click **Upload**. The saved competition build and its checksums are in [build/nano-verified](build/nano-verified/).

Press **Ctrl+Shift+B** to build. The first build installs any missing Arduino CLI or AVR core automatically. To install or repair the tools separately, use Terminal → Run Task → **Install Arduino tools on C**. With a Nano connected, **Upload to Nano** asks for the COM port and bootloader. Choose atmega328 first. Older Nano clones may need atmega328old for upload. The setup task needs internet access. It installs Arduino CLI and arduino:avr 1.8.6 under C:\Users\Aneesh\AppData\Local\MeshmerizeTools. EEPROM ships with the AVR core. Builds go under code/build. No VS Code extension is required.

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

See ../README.md and ../POWER_OPTIONS.md for the existing hardware and power layout. Before a floor run, use the bring-up sketch with wheels raised to verify the two forward motor directions and sensor order. Copy any polarity changes into Settings.h before building the competition sketch.

## Track procedure

1. On first boot, the built-in LED flashes once per second. Place all eight sensor faces over a white sample at running height and tap the button. At two flashes per second, place all eight over the dark background and tap again. A steady status LED means ready. A single flash again means insufficient contrast on at least one channel.
2. Place the bot centred on the start line facing into the maze. Tap and release once on the organiser's signal. At a junction the bot takes an unused exit, preferring straight to save a pivot. When it has tried every exit at the current junction, it takes the shortest known way to one with an unused exit. Sustained wide white lights the red LED. The bot drives a short distance into the square, stops and saves the route. Wait for the steady built-in LED before cycling power.
3. Return the bot to the same start position and heading. Tap once for actual-run replay. Calibration and the route survive a power cycle. Pressing the button during motion stops the motors. A rapid status blink indicates a stop or fault. For an actual-run restart, place it back at the **start** and tap. Replay starts at the first turn.
4. For a **new practice maze**, hold the stationary bot's button for two seconds and release. Repeat the white and black samples. Successful recalibration clears the previous route. Do this before the dry run on a new arena.

### Geometry and tuning

Use a 30 mm white line, a 90-degree corner, a T, a cross, a dead end and a 400 mm white square. Use the installed sensor height, wheels and battery. First verify that when the line lies to the right, the left wheel speeds up. Then tune one parameter at a time.

| Observation | Adjustment |
| --- | --- |
| Axle stops before or past the branch centre | Time travel from initial outer-sensor detection to axle alignment at probePWM. Enter that time as probeMs. |
| Centre sensors pick up the old line during a turn | Measure a quarter turn and a reversal at pivotPWM. Set quarterMinMs and backMinMs to exclude the wrong line while allowing acquisition of the intended exit. |
| Replay arc turns overshoot or exit too early | Adjust arcOuterPWM, arcInnerPWM, arcDelayMs, and arcMinMs so a 90-degree sweep completes cleanly; set useArcTurns = false to fall back to in-place pivots on low-grip surfaces. |
| False double-trigger right after a corner | Raise postTurnBlankMs (or rely on useLookAhead = true, which gates junctions over the first 40% / up to 8 cm of each planned corridor). |
| Cross triggers finish, or the chassis parks outside the square | Time the broad-white pattern at a slow crossing and at the finish. Set finishMs above the longest crossing interval. finishTravelCm measures the total advance from first wide white at parkPWM. Its 16 cm default covers the 6.6 cm sensor lead and the 5.4 cm rear deck with margin for battery sag. Verify with the real chassis. |
| Oscillation or overshoot | Start by lowering learnPWM and replayPWM if the physical floor is slick. Tune proportionalPWM, then derivativePWMms. Increase learnStraightPWM and replayStraightPWM only after repeated clean crossings and corners. On replay, useLookAhead slows toward replayPWM within lookAheadBrakingCm of a turn. |
| Dead end confused with track loss | A blank after centred tracking starts the deadEndMs check. After strong sideways error the bot steers toward the last sighting for up to lineRecoveryMs. Check both behaviours on tape at race speed. |
| Distances disagree across speeds or opposite directions | Drive a measured 100 cm under load at two constant PWMs to find motorDeadbandPWM, then set dutyMsPerCm to (PWM - motorDeadbandPWM) * elapsed ms / 100. |
| Estimated fastest route takes too many turns | Measure learnCsPerCm, replayCsPerCm, quarterTurnCs, and aboutTurnCs at a junction in centiseconds so both dry-run backtracking and replay planning avoid unnecessary pivots. |

### Which path gets saved?

The Nano records each corridor it traverses. A node records the directions of its exits and its estimated position. The eight optical channels see the exits. Forward motor commands integrated over time estimate corridor length. On a known corridor the stored link identifies the far end. On a new approach the bot accepts a revisited junction only when the position, exits and available return connection agree. Wheel slip can still cause missed or mistaken matches.

With **preferShortestDistance = true**, the Nano finds the shortest measured distance to the finish on the observed graph. Among equal distances, it uses the estimated quickest route including turn costs. This is the competition default because the rules award points for the shortest path. With the setting **false**, the estimated quickest route may take a longer corridor to avoid pivots. A hidden shortcut can remain unexplored when the bot first reaches the finish.

The map holds 48 nodes, including the start, bends, intersections, dead ends and finish. If observations conflict or the map fills, the bot switches to left-hand exploration and keeps a physically travelled turn sequence with dead ends removed. This fallback can revisit loops. After the finish, the optional bench serial report at 115200 baud says **Mapped route**, **Travelled route**, or **Route unavailable**. The Nano stores up to 192 turns and their count in 49 bytes, down from 193 bytes. On boot it can also read a valid route saved by the earlier firmware. For a new course, recalibrate to clear the old route.

### Match timing and restarts

Page 4 of the supplied PDF allows **3:00 dry and 2:30 actual**. Dry overrun comes out of actual-run time. The firmware reports elapsed milliseconds and compares a continuous dry attempt with the team’s **2:00 practice target** after stopping. It continues seeking the finish past 2:00. The organisers keep the official clock.

Checkpoints are unmarked. The rules allow three restarts across both runs. After an interrupted dry attempt, the bot can explore from the designated checkpoint, but it cannot identify the missing start-to-checkpoint path. It saves a replay route only after a continuous dry run. An actual-run restart reloads the saved route from the start.

## Verification

In VS Code, use **Terminal → Run Task → Test firmware and course planner**. It uses MinGW g++ on this PC. The same task can run from the code folder:

```powershell
.\board.ps1 -Action Test
```

The controller suite supplies synthetic ADC, button, clock and EEPROM values. The planner suite uses a PC-only reconstruction of Figure 1 with approximate centreline distances. The ideal test explored 18.34 m and saved a 6.58 m replay with 17 decisions. An independent calculation over the entire fixture also gave 6.58 m. With a repeatable +/-1 cm error on individual measurements, the dry route changed to 19.00 m and replay stayed at 6.58 m. Hardware time and distance depend on the real course, battery, sensor position and traction.

The full-drive test runs the production controller against eight simulated optical readings. Wheel outputs move a differential-drive model across 30 mm tape and a 400 mm finish square. Simulated time runs from button release until the bot parks. Each replay starts after the firmware reloads its EEPROM route. The original baseline settings (`maxPWM = 135`, `tickMs = 5`, in-place pivots) produced the timings below in the C++ suite; the updated high-speed / arc-turn firmware compiles cleanly with `-Werror` and achieved ~54.5 s dry / ~14.1 s replay (nominal) and ~58.9 s dry / ~15.4 s replay (90%/92% wheels) in a Python `TrackRun` model (host `.exe` execution was blocked by local Windows Application Control policy).

| Baseline (original Settings.h, C++ suite) | Dry run | Saved-route replay |
| --- | ---: | ---: |
| Nominal, both wheels | 1:41.11 | 0:32.58 |
| Left at 90%, right at 92% of nominal | 1:49.27 | 0:35.05 |

The model assumes a 108 mm wheel track, 66 mm optical lead, 10 mm optical pitch, 3 mm optical transition, and 4200 PWM-ms/cm at nominal speed. Motor response is instantaneous and the model has no tyre slip. The optical pitch and motor conversion need measurement on the assembled robot. The fixture is compiled only by the desktop test task.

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
