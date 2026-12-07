# Meshmerize robot — hardware-specific development

Status: `Pitlane` 3D-printable CAD, AutoCAD `.dwg` assembly, and optimized Nano competition firmware are ready for printing, wiring, and track commissioning. All 8 printable STLs in [design/Pitlane/print](design/Pitlane/print) were exported in OpenSCAD 2021.01 with zero non-manifold warnings. The VS Code firmware project in [code](code/README.md) implements dry-run mapping and fast replay (including 500 Hz PD control, arc turns, and look-ahead braking). Both desktop C++ suites (`robot_test`, `course_test`, built with `-Werror`) pass on Linux g++, including a full simulated drive using the CAD geometry. Nano upload, RAM check on the AVR build and physical track tuning are pending; see the match-day checklist in [code/README.md](code/README.md#match-day-checklist).

## Confirmed hardware (measured from parts)

| Item | Evidence / Measured Spec |
| --- | --- |
| N20 motors | 6 V, 300 RPM, two motors (`12 × 10 mm`, `~15.5 mm` can + `~9 mm` gearbox, `10 mm` D-shaft) |
| Motor brackets | White N20 U-brackets (`~25 mm` overall, `16–18 mm` mounting pitch, M2/M3 tabs) |
| Wheels | Rubber-treaded N20 wheels, `~43.5 mm` diameter (`18.5 mm` tyre width envelope in CAD) |
| Sensor | Robojunkies curved 8-sensor analog array; `94 × 14 × 3 mm`, `54 mm` mounting pitch, `~11.8 mm` optical pitch, `3.3–5 V`, `~120 mA`, with `6 mm` green spacers + M3 hardware |
| Controller | Nano-style ATmega328P clone photographed; reserve all A0–A7 for sensors |
| Driver | TB6612FNG red breakout (`20.32 × 20.32 mm`, `17.78 mm` pin-row spacing) |
| Regulator | LM2596S-ADJ step-down module (`~43.5 × 21 mm` with diagonal M3 holes) |
| Battery | User pack: `75 × 40 × 20 mm` |
| Switch & finish LED | `KAN-28` (`18 × 12 × 10 mm`) main power switch (check latching vs momentary before using on `D2`); 5 mm red LEDs + `220 Ω` resistors |

## CAD layout (`design/Pitlane`)

Open [Pitlane.scad](design/Pitlane/Pitlane.scad) (or [Pitlane_assembly.dwg](design/Pitlane/Pitlane_assembly.dwg) / [Pitlane_chassis.dwg](design/Pitlane/Pitlane_chassis.dwg) in AutoCAD). Parametric source lives in [chassis.py](design/Pitlane/source/chassis.py).

* **Footprint:** `130.50 mm` W × `146.48 mm` L × `59.34 mm` H (`112.0 mm` wheel-centre track, well inside the `220 mm` competition cube).
* **Printable STLs (`design/Pitlane/print/`):**
  1. `Bracket_coupon.stl` (print first to verify motor bracket & tyre clearance)
  2. `Deck.stl` (main chassis plate, breadboard pocket, motor & carrier mounts)
  3. `Battery_sled.stl` (under-deck tray for `75 × 40 × 20 mm` battery)
  4. `Sensor_boom.stl` (front wing / sensor mount at `66 mm` axle lead, `51.4–56.6 mm` slots for `54 mm` pitch)
  5. `Rear_skid.stl` (`29.0 mm` height matched to `43.5 mm` wheels)
  6. `Rear_wing.stl` (optional rear wing)
  7. `Sled_spacer.stl` (print ×4, `22.2 mm` tall)
  8. `Boom_spacer.stl` (print ×2, `13.4 mm` tall)
  *(No `Sensor_spacer.stl` needed — reuse the `6 mm` green spacers already fitted to your sensor for `3.0 mm` optical floor clearance.)*

Suggested print settings: flat on bed, `0.2 mm` layers, 4 perimeters, 30–40% infill, PLA/PETG.

## Power architecture

The LM2596 is a buck (step-down) converter; it cannot boost voltage and has ~1.5–2 V dropout. Use [POWER_OPTIONS.md](POWER_OPTIONS.md) for rail sizing:
- Adjust the existing LM2596S-ADJ to **5.00 V** before connecting electronics → Nano `5V`, Robojunkies array `+5V`, TB6612 `VCC` (shared ground).
- Supply TB6612 `VM` from a dedicated **6.0 V** low-dropout regulator (>=2 A continuous) for the 6 V N20 motors. Do not power motors through the Nano, and do not feed unregulated 8.4 V directly into 6 V motors.

## Wiring / commissioning

See [bringup.ino](firmware/bringup/bringup.ino). Sensor labels `0..7` connect to `A0..A7` respectively; `+5V` and `GND` are in the middle of the 10-pin header between `4` and `3`.

| Nano | Destination |
| --- | --- |
| D5 | TB6612 PWMA (left) |
| D6 | TB6612 PWMB (right) |
| D7, D8 | AIN1, AIN2 |
| D9, D10 | BIN1, BIN2 |
| D4 | STBY |
| D2 | Momentary normally-open start button to GND (do not use a latching `KAN-28` switch on `D2`) |
| D12 | Red finish LED via `220 Ω` series resistor to GND |
| A0–A7 | Array outputs `0–7` |

At `300 RPM` and `43.5 mm` wheel diameter, ideal no-load speed is `pi * 0.0435 * 300 / 60 = 0.683 m/s`. Calibrate `dutyMsPerCm`, `reverseArray`, `leftSign`/`rightSign`, and `Settings.h` speeds on the assembled robot using [code/README.md](code/README.md).
