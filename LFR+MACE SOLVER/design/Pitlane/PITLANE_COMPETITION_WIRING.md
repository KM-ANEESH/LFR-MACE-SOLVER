# Pitlane competition wiring

Use this layout for the battery-powered Pitlane with the **Arduino Nano on the mini breadboard**. The breadboard carries the sensor, logic power and control wires. The battery, motor supply and motor wires connect directly through the power harness and the motor driver.

- [Competition power and motor diagram](Pitlane_competition_power.png)
- [Nano and breadboard connection diagram](Pitlane_competition_breadboard.png)

The blue converter photo is from your bench. The Nano, sensor and motor photos are references. The red driver is illustrated. Check the labels on your parts before connecting wires. [Arduino Nano](https://store.arduino.cc/products/arduino-nano) · [Robojunkies sensor](https://www.robojunkies.com/products/8-sensor-array-analog) · [Pololu motor appearance reference](https://www.pololu.com/product/992/pictures)

## 1. Seat the Nano on the breadboard

1. Unplug the battery and USB. Use the **17-column mini breadboard** fitted in the centre of Pitlane. Face the board up, with the middle slot running left to right and the Nano's USB socket pointing left. Count columns **1 to 17** from left to right. The top five rows are **A to E** and the bottom five are **F to J**. These are diagram coordinates, even if your board has no printed letters.
2. Put the Nano's upper pin strip into **C2 through C16** and its lower strip into **G2 through G16**. This leaves one spare column at each end. Check that the Nano labels match the diagram before connecting anything.
3. On each number, holes **A–E** share one connection and **F–J** share another. The centre gap separates the two. For example, **A10** connects to the Nano leg at **C10**. It is electrically separate from **J10** and from **A9**. This mini breadboard uses its groups of five for power distribution.

Use a meter in continuity mode to check each occupied group with the board unpowered. Use slim insulated solid-core leads at **H13** and **B13** so the lead fits next to the Nano body. Press the Nano fully in, keep the USB socket clear and secure the wires to the chassis so a bump cannot pull them out. [Arduino Nano pinout](https://docs.arduino.cc/resources/pinouts/A000005-full-pinout.pdf) · [Pitlane breadboard model](source/chassis.py)

## 2. Connect the battery, switch and two voltage boards

1. Read the actual battery label first. This diagram assumes **2S LiPo, 7.4 V nominal and 8.4 V fully charged**. Current CAD allows a **75 × 40 × 20 mm** pack body. Check the real pack, plug and wire exit before fastening the sled. Use the matching **main discharge connector** for robot power and check polarity with a meter. Use the balance connector for the appropriate balance charger or cell monitor.
2. From the battery's **positive** wire, connect an **inline fuse** near the pack, then the **main on/off switch**. Use the KAN-28 only after verifying that it latches and has a suitable DC voltage and current rating. With it disconnected, a meter in continuity mode can identify the two contacts that stay connected in the ON position. Select the fuse, switch and wiring for the measured motor load and circuit ratings.
3. Split the wire coming **out of** the switch into two branches. One goes to **IN+** on the blue adjustable LM2596. The other goes to **IN+** on the separate proposed **6 V motor regulator**. Both boards receive battery voltage in parallel. Join battery negative and both boards' **IN−** and **OUT−** terminals at a shared **GND junction**.
4. With the Nano, sensor and driver disconnected, set and measure the regulators. On the blue board, place the meter across **OUT+** and **OUT−**, and adjust the brass screw to **5.0 V**. Check the separate motor regulator delivers **6.0 V** across its output pair. Switch off and unplug the pack before wiring the outputs.
5. Take the **5.0 V OUT+** through the removable **5 V disconnect** to breadboard **H13**. This is an insulated plug in the wire. The earlier schematic calls that plug J1. Take the **6.0 V OUT+** directly to **VM** on the motor driver. Wire the driver's **GND** directly back to the common GND junction. **VM** is motor power and **VCC** is the driver's 5 V logic supply. Leave the Nano's **VIN** and **3V3** empty.

The 6 V regulator is a separate part. Choose a low-dropout buck or buck-boost whose real current rating covers both motors starting under load, within the driver's limits. Check whether both rails hold their voltage at the lowest intended pack voltage under load. Use a two-cell voltage monitor and stop at the pack's specified limit, or use a suitable cutoff. Use a 2S balance charger with the pack disconnected from the robot. [TI LM2596 datasheet](https://www.ti.com/lit/ds/symlink/lm2596.pdf) · [Toshiba TB6612FNG datasheet](https://toshiba.semicon-storage.com/info/datasheet_en_20141001.pdf?did=10660)

Toshiba's reference circuit places **10 µF and 100 nF** across **VM–GND** and another **10 µF and 100 nF** across **VCC–GND**, close to the driver. Check what the actual breakout already has and fit any missing bypass capacitors close to the driver. For a polarized capacitor the negative lead goes to GND. [Toshiba reference application circuit](https://toshiba.semicon-storage.com/info/datasheet_en_20141001.pdf?did=10660#page=7)

## 3. Put one wire in each indicated breadboard hole

Keep battery and USB disconnected while wiring. Check the printed labels on the actual motor driver and sensor strip. The sensor's 5 V and GND pins are among the output labels.

| Breadboard hole | Nano pin it reaches | Other end of the wire |
| --- | --- | --- |
| H13 | 5V | 5.0 V regulator OUT+ through the 5 V disconnect |
| I13 | 5V | Sensor +5V or VCC |
| J13 | 5V | Motor driver VCC |
| I15 | GND | Common GND junction |
| J15 | GND | Sensor GND |
| J5 | A0 | Sensor output 0 |
| J6 | A1 | Sensor output 1 |
| J7 | A2 | Sensor output 2 |
| J8 | A3 | Sensor output 3 |
| J9 | A4 | Sensor output 4 |
| J10 | A5 | Sensor output 5 |
| J11 | A6 | Sensor output 6 |
| J12 | A7 | Sensor output 7 |
| A4 | D10 | Motor driver BIN2 |
| A5 | D9 | Motor driver BIN1 |
| A6 | D8 | Motor driver AIN2 |
| A7 | D7 | Motor driver AIN1 |
| A8 | D6 | Motor driver PWMB |
| A9 | D5 | Motor driver PWMA |
| A10 | D4 | Motor driver STBY |
| A12 | D2 | One contact of the momentary start button |
| A13 | GND | Other contact of the momentary start button |
| A2 | D12 | **220 Ω resistor**, then the red LED's long leg |
| B13 | GND | Red LED's short leg |

The two Nano GND pins link **A13/B13** and **I15/J15** when the Nano is seated. Verify continuity across those points with the power disconnected. If the button has four legs, pick two that have continuity only while you press it. If the LED's legs were cut to the same length, the flat edge of a typical round LED marks its short-leg side. The resistor stays in series with the LED. The motor driver signal pin map matches the competition firmware. [Robojunkies sensor](https://www.robojunkies.com/products/8-sensor-array-analog) · [Competition firmware pin definitions](../../code/Meshmerize/Robot.cpp)

| Driver output | Destination |
| --- | --- |
| AO1 and AO2 | Two tabs of the **left motor** |
| BO1 and BO2 | Two tabs of the **right motor** |

Identify left and right while looking forward from behind the robot. Some breakouts print a zero in `A01` or `B01` where the table uses the letter O. Route both wires of each motor directly from the driver to the motor tabs. The motor returns go through the driver, so neither motor tab goes to a breadboard ground hole.

## 4. Check the build before a floor run

1. With power off, check polarity, verify each breadboard group and meter for unintended shorts between **5 V**, **6 V** and **GND**. Check the path from common GND to the Nano, driver and sensor. Support the wheels clear of the bench.
2. Measure the unloaded 5.0 V and 6.0 V outputs first. Switch off, connect the harness, then recheck **Nano 5V to GND**, **driver VCC to GND**, and **driver VM to GND** with the circuit powered. If either rail drops or jumps sharply when a motor starts or stops, power off and check the supply and wiring.
3. For USB programming, unplug the battery and open the 5 V disconnect. For serial sensor and motor direction checks, use the [bench bring-up guide](PITLANE_BENCH_GUIDE.md) with the wheels raised. Confirm sensor order by moving a white strip from robot left to right, then check that `l` and `r` drive the named wheel forward. If sensor order is reversed, invert it in the firmware settings. If a wheel turns backward, swap that motor's two leads with power off.
4. After the bench checks, upload the competition sketch with the battery unplugged and 5 V disconnect open. Unplug USB, close the 5 V disconnect and reconnect the battery. If the onboard status LED flashes slowly, place all sensors over the white sample and tap the start button. At the faster flash, place them over the dark sample and tap again. A steady onboard LED means ready. Start at the line facing into the maze. The **external red LED** lights at the finish. Wait for the onboard LED to return to steady, then bring the robot back to the same start position and heading for replay. [Competition upload, calibration and run instructions](../../code/README.md#track-procedure)
