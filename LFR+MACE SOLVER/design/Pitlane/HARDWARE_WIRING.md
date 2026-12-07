# Pitlane hardware wiring

Bench-build reference for the Pitlane chassis, classic 5 V ATmega328P Nano, Robojunkies eight-channel analog array, TB6612FNG breakout and two 6 V, 300 RPM N20 motors. The pin map matches [the competition sketch](../../code/Meshmerize/Robot.cpp) and [the commissioning sketch](../../firmware/bringup/bringup.ino).

![Pitlane circuit and wiring](Pitlane_wiring.png)

[Zoomable wiring diagram (SVG)](Pitlane_wiring.svg) · [Pitlane CAD preview](Pitlane_preview.png)

## Power connections

| From | To |
| --- | --- |
| 2S LiPo main connector positive | Inline fuse F1 near the pack, then main switch S1 |
| S1 output | Both regulator IN+ terminals in parallel |
| Pack negative | Common ground distribution point |
| LM2596 IN− and OUT− | Common GND |
| LM2596 OUT+ set to 5.0 V | Removable insulated link J1, then the +5 V bus feeding Nano **5V**, sensor **VCC/+5V** and TB6612 **VCC** |
| 6 V regulator IN− and OUT− | Common GND |
| 6 V regulator OUT+ | TB6612 **VM** directly |
| Nano GND, sensor GND, TB6612 GND pins and both control returns | Common GND |

A 2S LiPo is 7.4 V nominal and 8.4 V fully charged. The proposed final build uses separate 5 V and 6 V regulators. Use a low-dropout buck or a buck-boost regulator for the motor rail, sized for simultaneous motor startup and verified down to the chosen pack cutoff under load. Check the LM2596 still holds 5 V at that minimum input, too. Leave Nano VIN and 3V3 open. Use the pack's main discharge connector for the robot and use the balance connector for balance charging or cell monitoring. Use a 2S cell-voltage cutoff, or monitor per-cell voltage and stop at the pack's specified discharge limit. [TI LM2596 datasheet](https://www.ti.com/lit/ds/symlink/lm2596.pdf) · [Arduino Nano pinout](https://docs.arduino.cc/resources/pinouts/A000005-full-pinout.pdf)

Use soldered wire, perfboard pads or a suitable connector for pack and motor current, including the VM return to the power ground point. Use the mini breadboard for Nano signals and light logic connections. Check its contact groups with a meter before using any rows for +5 V or GND. Size F1 and the DC-rated switch from the measured current and the wiring and connector ratings. J1 can be a small insulated inline connector that opens the LM2596 positive output while leaving the shared ground connected.

Check the actual TB6612 breakout for local bypassing. Toshiba's reference uses 10 µF and 100 nF across each of VCC–GND and VM–GND near the driver. Fit missing capacitors close to the breakout and observe polarity on electrolytics. Check VM during brisk deceleration or reversal as well as during motor start. Get the exact N20 stall-current specification or measure it briefly with a current-limited test supply before selecting the power parts. Use the driver's operating and thermal limits for sizing. Toshiba specifies 1.0 A per channel in its operating range at VM of at least 4.5 V, with the table's stated no-PWM test condition. The headline peak rating is for a single short pulse. [Toshiba TB6612FNG datasheet](https://toshiba.semicon-storage.com/info/datasheet_en_20141001.pdf?did=10660)

## Signal connections

| Nano | Connect to |
| --- | --- |
| A0 | Sensor output 0 |
| A1 | Sensor output 1 |
| A2 | Sensor output 2 |
| A3 | Sensor output 3 |
| A4 | Sensor output 4 |
| A5 | Sensor output 5 |
| A6 | Sensor output 6 |
| A7 | Sensor output 7 |
| D4 | TB6612 STBY |
| D5 | TB6612 PWMA |
| D7 | TB6612 AIN1 |
| D8 | TB6612 AIN2 |
| D6 | TB6612 PWMB |
| D9 | TB6612 BIN1 |
| D10 | TB6612 BIN2 |
| D2 | One contact of the normally open start button. Other contact to GND |
| D12 | 220 Ω resistor in series with the red LED anode. LED cathode to GND (use a bright LED: it is worth 5 points) |
| D3 | Optional SAFE jumper to GND: no arc turns, slower replay (read at every start) |
| D11 | Optional EXPLORE jumper to GND: explore past the finish for a shorter route (read at every start) |

| TB6612 output pair | Connect to |
| --- | --- |
| AO1 and AO2 | Left motor, one wire per output |
| BO1 and BO2 | Right motor, one wire per output |

Identify left and right while facing forward from behind the robot. Some breakouts print A01/B01 with a zero in place of the letter O. Match each sensor wire to the **printed label**, including the two power pins. Check the physical channel order by moving a white strip across the array. If it reads in reverse, set `SENSOR_ORDER_REVERSED` in bring-up and `reverseArray` in the competition settings. For a four-leg tactile switch, use a meter to pick one terminal from each switched contact pair. D13 is the Nano's built-in status LED. [Robojunkies sensor specifications](https://www.robojunkies.com/products/8-sensor-array-analog)

## Final Pitlane CAD review

Reviewed the [assembly preview](Pitlane_preview.png), [OpenSCAD assembly](Pitlane.scad) and [parametric chassis source](source/chassis.py). The finished CAD layout has a 112 mm wheel-centre track, 66 mm axle-to-centre-optics lead, a 47.2 × 37.2 mm breadboard pocket and measured 43.5 × 18.5 mm tyres.

| Area | Check before fastening or ordering |
| --- | --- |
| Front boom and sensor | The central bay widens to 28.4 mm around the nominal 25.4 mm header. Check the actual 10-way plug shell and cable bend with the boom fastened. Run the removable sensor loom through that bay and add strain relief at the deck. The source sets 54 mm hole centres (`SENSOR_PITCH`) with ±3 mm horizontal slots. Dry-fit the array's measured 54 mm pitch before printing final spacers. Verify the nominal 3 mm optical clearance with the actual wheels, rear skid and pack fitted. |
| Centre breadboard | Test-fit the actual mini breadboard and Nano. Insert a USB Mini-B cable before fastening the carrier and check the plug body clears the nearby sidepod. Keep signal jumpers clear of the plug path. |
| Rear carrier | Mount the LM2596 and TB6612 on the 81 × 24 mm insulated perfboard carrier. Keep access to the LM2596 trimmer. Route each twisted motor pair along the inside of the deck and secure it away from the tyres. Keep motor wiring away from the analog sensor loom. |
| Front carrier | Mount the button and red LED on the 52 × 18 mm perfboard. The proposed 6 V module has a 20 × 18 mm board envelope and about 9 mm modelled module height. Include terminals, insulation, wire bends and standoff fasteners when checking fit. |
| Under-deck sled | The CAD pack envelope is the measured 75 × 40 × 20 mm pack. Measure the actual pack, straps, leads and connector before buying or printing. Route leads around the tight top gap and keep S1 reachable. Confirm clearance over bumps with the rear skid installed. |
| Drivetrain | Fit the bracket coupon before committing to the deck print. Check wheel width and spin the wheels past the sidepods and wiring. The rear wing extends about 64.5 mm behind the axle, so verify complete entry into the finish square with the assembled bot. |

## First bench test

1. With the pack and USB disconnected, check connector polarity, the common ground and continuity of each harness wire. Check for shorts between the 5 V and 6 V rails and ground. Leave Nano, sensor and driver disconnected while setting the regulator outputs.
2. Set and measure **5.0 V** and **6.0 V** with a meter, then verify them again under load. Unplug the pack before inserting or removing J1 or moving any wires.
3. Open J1 and leave the pack unplugged for USB upload. Connect the Nano and sensor and confirm the USB-powered logic rail is stable. For serial motor jogs, keep J1 open and supply VM from a current-limited 6 V bench supply with its ground joined to robot GND. Disconnect USB before restoring J1 for battery operation.
4. Lift both wheels. At 115200 baud in the bring-up sketch, use `p` to inspect the sensors and `l` / `r` to jog the expected wheel. If a forward jog turns a wheel backward, swap that motor's two leads or invert its sign in both sketches.
5. Check that the status LED and the button work in the competition sketch. Verify the external red LED at finish. Watch for Nano resets, regulator sag or driver heating before the first floor run. Follow the [competition calibration and run instructions](../../code/README.md#track-procedure).

The exact pack, fuse, switch and motor regulator are pending measured fit and current. Confirm the installed harness and rail performance on the bench.
