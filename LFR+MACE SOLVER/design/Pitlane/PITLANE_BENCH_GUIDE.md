# Pitlane on cardboard

Use this guide for a stationary test with your **black Power-Tek wall adapter**, **blue adjustable board**, and **computer USB cable**. Keep the wheels in the air while checking the wiring and motors.

[Open the power photo diagram](Pitlane_bench_power.png) · [Open the signal and motor photo diagram](Pitlane_bench_signals.png)

![Photo wiring guide for the adapter, blue converter, Nano and motor driver](Pitlane_bench_power.png)

## Find the parts

| Find this | What it does |
| --- | --- |
| Black adapter with two wall pins and a round plug at the end of its lead | Supplies 12 V for the motors through the blue board |
| Blue board with a large grey block, two silver cylinders, and a tiny brass screw | Reduces the adapter voltage to 6.0 V. The screw adjusts the output |
| Long, narrow board with a small USB socket | The Arduino Nano, which reads the sensor and tells the wheels what to do |
| Small square board with a black chip and two rows of holes or pins | The motor driver. Look for markings such as `VM`, `VCC`, `STBY`, `PWMA` and `PWMB` |
| Long, curved black strip with ten connector pins | The sensor that reads the line under the front of the robot |
| Two small metal motors with brass gearboxes and two tabs each | The left and right wheel motors |

The photos of the adapter and blue board are from your bench. The other photos show reference parts. The small driver in your build may have a different board colour or pin layout. Read the tiny lettering next to each pin on your board, using a phone camera to zoom if needed. [Arduino Nano photo](https://store.arduino.cc/products/arduino-nano) · [Robojunkies sensor photo](https://www.robojunkies.com/products/8-sensor-array-analog) · [Pololu driver reference](https://www.pololu.com/product/713/pictures) · [Pololu motor appearance reference](https://www.pololu.com/product/992/pictures)

## 1. Set up the cardboard and test the sensor on USB

1. Unplug the wall adapter and the Nano's USB cable. Set the cardboard flat and fasten the boards so they cannot twist and pull the wires. Mount the front strip with its optical side facing the table and its pins accessible. For now, leave the wheels off or support the body so the wheels turn freely.
2. If using the mini breadboard, seat the Nano across its centre gap. A jumper goes in a free hole in the **same connected five-hole group** as the Nano pin it needs. The opposite side of the gap is a separate group. Use the meter's continuity setting on the unpowered breadboard if you are unsure which holes share a group. If a board has bare solder holes, have the metal pin strip soldered in before attaching jumper wires. Keep the motor power on direct wires.
3. Connect the sensor pin marked **+5V** or **VCC** to Nano **5V**. Connect sensor **GND** to Nano **GND**. Add eight more wires. Printed sensor `0` goes to Nano `A0`, printed `1` to `A1`, and so on through `7` to `A7`. The sensor's power pins are in the middle of its signal labels. Match the printed numbers individually.
4. Plug the Nano into the computer with a **Mini-B USB data cable**. Keep the wall adapter unplugged. In Arduino IDE, open [bringup.ino](../../firmware/bringup/bringup.ino), choose **Arduino Nano** and its **Port**, and click **Upload**. Choose **ATmega328P** for the processor. If the upload fails with the correct port and cable, try **ATmega328P (Old Bootloader)**.
5. Open **Serial Monitor** and select **115200 baud**. Send lower-case `p`. It should print eight readings. Slide a piece of white paper past the sensors over a darker surface. The readings under the paper should change. If no reading changes, unplug USB and recheck the sensor's power and the eight wires. [Arduino Nano getting started](https://docs.arduino.cc/tutorials/nano/nano-getting-started/)

## 2. Set the blue board to 6.0 V before connecting it to the driver

Have a digital multimeter, an insulated matching round **female DC socket** for the adapter's plug, four insulated wires for the converter and a small screwdriver. The blue board in your photo appears to have bare solder pads. Have the four wires soldered securely to the marked pads with all power disconnected. If you don't have a meter yet, you can finish the USB sensor test above while keeping the adapter unplugged.

1. Plug the adapter's round lead into the matching socket. Keep the socket's low-voltage terminals separate. On the meter, put the black probe in **COM** and the red probe in **VΩ**. Select **DC volts** (solid line over dashed line), **20 V** range if manual. Power the adapter and touch one probe to each socket terminal. A reading near **+12 V** means the red probe is on the adapter's positive terminal. A reading near **−12 V** means the probes are reversed. Identify and mark the two terminals, then unplug the adapter at the wall.
2. Find the four tiny labels on the blue board, usually **IN+**, **IN−**, **OUT+**, **OUT−**. `IN` means the pair from the adapter socket. `OUT` means the pair that will go to the robot. Wire socket positive to **IN+** and socket negative to **IN−**. Keep both output wires disconnected from the robot and prevent their bare ends from touching.
3. Power the adapter. Put the meter's black probe on **OUT−** and red probe on **OUT+**. With the meter still on DC volts, turn the little brass screw slowly with the screwdriver. Watch the meter and aim for **+6.0 V**. If the output rises, turn in the other direction. If you can't identify the four labels or obtain a steady positive reading, stop at this step.
4. Once the meter shows **+6.0 V**, unplug the adapter at the wall before moving any wires. The blue board's output will feed only the motor driver's **VM** and **GND**. Leave the Nano's **VIN** empty. The Nano and sensor keep getting their power through USB. [TI adjustable step-down converter reference](https://www.ti.com/product/LM2596)

![Photo wiring guide for sensor signals, driver inputs and motor connections](Pitlane_bench_signals.png)

## 3. Add the driver with both power sources unplugged

| From | Connect to |
| --- | --- |
| Blue board **OUT+** | Motor driver **VM** |
| Blue board **OUT−** | Motor driver **GND** with a direct wire |
| Nano **GND** | Same ground connection as blue board OUT−, driver GND and sensor GND |
| Nano **5V** | Motor driver **VCC** and the sensor's **+5V** or **VCC** |

**VM** feeds the wheels. **VCC** powers the small chip. Both need their own voltage as shown. **GND** is the common return wire that lets the boards communicate. If your driver has multiple GND pins, join the GND pins to the same return. Leave the converter's **OUT+** separate from the Nano's **5V**. [Toshiba motor-driver pin definitions](https://toshiba.semicon-storage.com/info/datasheet_en_20141001.pdf?did=10660)

Add these seven jumper wires one at a time.

| Nano label | Small motor driver label |
| --- | --- |
| D4 | STBY |
| D5 | PWMA |
| D7 | AIN1 |
| D8 | AIN2 |
| D6 | PWMB |
| D9 | BIN1 |
| D10 | BIN2 |

## 4. Jog one motor at a time

1. With USB and the adapter disconnected, connect the two tabs of the **left motor** to **AO1** and **AO2**. Run one wire to each tab. Some driver boards look like they say `A01` with a zero. Use the **A** pair for the left wheel, as seen from behind the robot facing forward.
2. Check that the wheel is elevated and can spin. Plug in USB and open Serial Monitor again. Then plug in the wall adapter. Send lower-case **`l`**, the letter L. The left wheel should spin briefly. If it goes backward, unplug both power sources and swap the two wires at that motor. Reconnect and retest.
3. Unplug both power sources and connect the two tabs of the **right motor** to **BO1** and **BO2**. Repeat with **`r`**. If a motor does not move, check for about 6 V from **VM** to **GND** and recheck the seven wires. If the adapter cycles, the voltage drops sharply or anything heats up quickly, unplug the adapter. Its **12 V / 1 A** label alone can't establish whether it can start both motors together.
4. With the wheels still raised, take a white reading with **`w`** and a dark reading with **`b`** in the commissioning sketch. Keep the sensor at the intended running height. Send **`p`** to check all eight readings again.

## 5. Add the start button and red light

- **Start button:** Use a normally open pushbutton. Connect one contact to Nano **D2** and the other to **GND**. If the button has four legs, use continuity mode with power unplugged. Pick two legs that connect **only while you hold it down**.
- **Red finish light:** Wire **D12 → 330 Ω resistor → long leg of the red LED**. Connect the short leg to **GND**. The resistor limits current. If the LED leads are trimmed equal, the flat edge of a typical round LED marks the short-leg side. Use the competition sketch to test the finish light.
- **Test the start button with the wheels raised:** In the commissioning sketch, after capturing both surfaces, send **`f`** and tap the button to start following. Send **`x`** or tap the button again to stop. Use the [competition sketch instructions](../../code/README.md#track-procedure) for maze learning and finish-light behaviour after the bench tests pass.
