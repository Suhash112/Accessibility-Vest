Haptic Navigation Vest (Acessibility Vest):

This is a wearable obstacle aid for visually impaired people, built on a relatively cheap MOLLE tactical vest. Four distance sensors watch the left, centre, right and the ground ahead of the wearer. Small vibration motors against the chest report the info via sequential buzzes, etc. When the floor ahead drops away, a separate haptic driver gives three sharp clicks, so it does not feel like an ordinary alert.

The whole thing costs under 7,000 INR including the vest, and the cost can be lowered way more if the procurement process was streamlined.

It runs off a normal USB power bank.

Status: it works as a prototype. All four sensors and all the motors run together. It hasn't been tested with practical users yet, and it isn't meant to replace a white cane. Tt acts as an extra layer for chest-height obstacles and drop-offs.


How it works:

Each sensor is tied to one motor:

left sensor (XSHUT on GPIO4, address 0x30) to left motor on GPIO15

centre sensor (XSHUT on GPIO5, address 0x31) to centre motor on GPIO16

right sensor (XSHUT on GPIO6, address 0x32) to right motor on GPIO17

ground sensor (XSHUT on GPIO7, address 0x33) to step alert through the DRV2605L (I2C address 0x5A)


All four sensors share one I2C bus (SDA on GPIO8, SCL on GPIO9). They all start up with the same default address, thus the firmware can hold each one in reset with its XSHUT pin and wakes them one at a time, giving each its own address.

The feel of the alerts:

under 60 cm: strong, fast pulses (stop or change direction)
60 cm to 1.2 m: pulses that get stronger as you get closer
1.2 m to 2 m: a faint steady vibration, just a hint that something is there
beyond 2 m: nothing

For the ground sensor, if the reading jumps more than 40 cm above its running baseline, the DRV2605L plays three strong clicks, with a short cooldown so it doesn't repeat over and over for one drop.

Both the strength and the pulse rate change with distance, because pulse rate is much easier to judge by feel than strength alone. Readings are smoothed so one bad reading doesn't set off or cancel an alert.


Hardware:

ESP32-S3 DevKitC (N16R8)
4x VL53L0X distance sensor boards (about 2 m real range)
3x coin vibration motors, each switched by a 2N2222A transistor with a 1k resistor on the base
1x coin motor on a DRV2605L haptic driver (its EN pin has to be tied to 3V3)
MOLLE vest, 10,000 mAh power bank, breadboard/Soldered PCB, jumper wires

The motors currently run from the 3V3 pin.


Files:

AccessibilityVestFinal.ino
The main firmware. Four sensors, three transistor motors and the DRV2605L step alert. It prints the L / C / R / G distances to the Serial Monitor at 115200 baud.

SensorTest.ino
A single-sensor test with an I2C scan. Set MOTOR_TEST_PIN to 15, 16 or 17 and it will also drive one motor. Good for checking each sensor board on its own.

WiringDiagram.png
The wiring for the four sensors and one motor circuit. Copy the motor circuit for GPIO16 and GPIO17.

Setting it up:

1. Install Arduino IDE 2.x.
2. In Boards Manager, install "esp32 by Espressif Systems", version 3.x (As the code uses the newer ledcAttach function, which doesn't exist in 2.x)
3. In Library Manager, install "VL53L0X" by Pololu and "Adafruit DRV2605 Library" (say yes to BusIO dependency).
4. Pick ESP32S3 Dev Module as the board. For the N16R8 set flash to 16 MB and PSRAM to OPI. If you use the native USB port, turn on USB CDC On Boot.
5. Wire it up using the diagram, open AccessibilityVestFinal.ino, upload, and open the Serial Monitor at 115200.


Things to know:

Motor power: the motors share the 3V3 rail with the sensors. When several fire at once the rail can dip, and a sensor can reset, causing it to forget the address it was given and stops answering. The fix is to run motors from 5V, but they weren't working on my test boards. 

Frozen readings: if a sensor times out, the firmware keeps its last good value. Reseat that sensor's five wires and check its XSHUT wire.

A sensor that fails at startup: the firmware should skip it and keeps running instead of crashing.

Sensor limits: the VL53L0X only reaches about 2 m and gets noisy in bright sunlight and on dark, glass or very thin objects. The VL53L1X (4 m) is a better choice in this regard.

Transistor pins: the 2N2222A pin order is different between packages.

Breadboard: jumper wires work loose when you walk. Solder everything to perfboard, or use connectors, before any real-world testing.


What's next for 0.6:

run the motors from 5V and add the capacitor
make the firmware re-start a sensor automatically after repeated timeouts
move from breadboard to soldered perfboard and mount everything on the vest
walk-test with a sighted helper, then with volunteers, and tuning of NEAR_MM, MID_MM and FAR_MM
later, an IMU and GPS, and camera-based object recognition
