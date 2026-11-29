# Hardware notes: JJrobots DEVIA control board

The DEVIA Robotics Control Board v1.0 was made by JJrobots for the Camera Slider, PyBot arm, iBoardbot, Sphere-o-bot and other kits. As of 2026 the jjrobots.com shop no longer responds and the board seems to be out of production.

## Schematic and documentation

- **Schematic (PDF, in this repo):** [`docs/devia/DEVIA-board-SCHEMATIC.pdf`](devia/DEVIA-board-SCHEMATIC.pdf). Its title block reads "JJSM0_V4_R3, JJRobots Brain M0", dated 12/06/2019. It was downloaded from the Internet Archive copy of jjrobots.com: <https://web.archive.org/web/20230723045033/https://jjrobots.com/wp-content/uploads/2019/09/DEVIA-board-SCHEMATIC.pdf>. JJrobots never stated a license for it; it is included here only to keep the documentation of this discontinued board available.
- DEVIA product page (archived): <https://web.archive.org/web/20240314110539/https://jjrobots.com/product/devia-robotics-control-board-v1-0/>
- Camera Slider build guide (Instructables): <https://www.instructables.com/MOTORIZED-CAMERA-SLIDER-With-TRACKING-SYSTEM-3D-Pr/>

No PCB layout or Gerber files for the DEVIA board were found on GitHub or in the archive.

### What the schematic shows

- **Power:** VIN from the 2.1 mm jack goes to a 7805 (5 V) and then an AMS1117 (3.3 V). The stepper drivers take VIN for the motors and 3.3 V for logic.
- **Steppers:** SMOTOR1 is STEP D5 / DIR D6, SMOTOR2 is STEP D7 / DIR D8, SMOTOR3 is STEP D9 / DIR D10. All three share ENABLE D11 and the microstep line A4. Servo 3 and 4 (header J15) share D9/D10 with motor 3.
- **Servo header J6** (D3, D4) has **5 V** and GND, which is where the HM-10 connects in this project.
- **SERIAL header J7:** RXD/TXD (PB23/PB22, the Arduino Zero `Serial` on SERCOM5) with +3.3 V and GND. A 3.3 V tolerant BLE module could also go here with only a one-line firmware change (use `Serial` instead of `BLESerial`).
- **Wi-Fi:** ESP-12 on D0/D1 (`Serial1`).
- **Other parts:** ICM-20600 IMU on I2C (used by the B-robot, not the slider), D12 drives a MOSFET on the aux output J16 (VIN switched), sensor header J17 (A3, D13), LEDs on A1 (green) and A2 (red), a user button on PB03, and native USB.

## Replacing the DEVIA board

[marcplouhinec/diy-robotic-arm](https://github.com/marcplouhinec/diy-robotic-arm) has a small carrier PCB (EasyEDA, schematic, PCB PDF and Gerbers) that replaces the DEVIA board with off-the-shelf modules:

| DEVIA | Replacement on that PCB |
|---|---|
| ATSAMD21G18 | OCROBOT ALPHA D21G18A (Arduino Zero compatible SAMD21 board) |
| Driver sockets | RAMPS 1.4/1.6 with A4988 or TMC2208 drivers |
| ESP-12 | WEMOS D1 mini (ESP8266) on D0/D1 |
| 7805 + 1117 | 12 V to 5 V/3.3 V step-down module |

Its wiring uses the **same Arduino pins as DEVIA**: X STEP/DIR D5/D6, Y STEP/DIR D7/D8, Z D9/D10, ENABLE D11, servos on D3/D4 with 5 V, LEDs on A1/A2, ESP on D0/D1. With an Arduino Zero pin mapping, this firmware should run on it unchanged, including the HM-10 on the servo header. This has not been tested.

Differences to watch:

- **Microstepping:** A4 is not wired. Set 1/16 with the RAMPS jumpers under each driver.
- **Wi-Fi is optional:** the D1 mini needs ESP8266 AT firmware to act like the DEVIA's ESP-12. Without it, set `WIFI_ENABLED 0` in `Configuration.h`; otherwise the Wi-Fi setup waits for its timeouts (about 40 s) at every power-on. Bluetooth works either way.
- **Licensing and sourcing:** the repository states no license, so ask the author before you order or share its Gerbers. The OCROBOT board may be hard to find outside China; any SAMD21 board that uses the Arduino Zero pin mapping (same PAxx pins behind D5 to D8) can work.
- The RAMPS board is built for an Arduino Mega. Only its driver sockets and connectors are used; its "5 V" logic rail is fed with 3.3 V on that PCB.

## What the board is

- MCU: ATSAMD21G18 (Arduino/Genuino Zero compatible, native USB). In the Arduino IDE select **Arduino/Genuino Zero (Native USB Port)**.
- Wi-Fi: on-board ESP8266 on `Serial1` at 115200 baud (AT firmware, used as a transparent UDP bridge).
- 3 stepper driver sockets (Pololu footprint). The Camera Slider uses 2× TMC2208 (about 0.7 A RMS, Vref ≈ 0.9 V).
- 2 servo outputs, 2 LEDs, 12 V DC jack (2.1 mm).

## Pin map used by the firmware

Taken from `firmware/CameraSlider_v7_BLE`. The SAMD21 port pins are from the original JJrobots code comments.

| Arduino pin | SAMD21 | Function |
|---|---|---|
| D11 | PA16 | Stepper ENABLE (LOW = motors on) |
| D5 | PA15 | MOTOR1 STEP (rail / X) |
| D6 | PA20 | MOTOR1 DIR |
| D7 | PA21 | MOTOR2 STEP (camera pan / Y) |
| D8 | PA06 | MOTOR2 DIR |
| D9 | PA07 | MOTOR3 STEP (unused by the slider) |
| D10 | PA18 | MOTOR3 DIR (unused) |
| A4 | – | Microstepping select (HIGH = 1/16 according to the original code) |
| D3 | PA09 | SERVO1 → **HM-10 TXD** (SERCOM2 PAD1, RX) |
| D4 | PA08 | SERVO2 → **HM-10 RXD** (SERCOM2 PAD0, TX) |
| D12 | PA19 | Auxiliary output (kept LOW) |
| A1 | – | Green LED |
| A2 | – | Red LED |
| D0 / D1 | PA11 / PA10 | `Serial1` to the ESP8266 |

The stepper STEP pulses are generated in the TC3 (motor 2) and TC5 (motor 1) interrupts by writing the port registers directly. Moving the firmware to another board means changing those `PORT_PAxx` writes in `Steppers.ino` as well as the `pinMode` calls.

## Mechanics (Camera Slider)

- Rail: 2020 V-slot aluminium profile, 3 V-wheels on the carriage.
- Rail drive: NEMA17 with a 20-tooth GT2 pulley and a GT2 belt.
- Camera pan: NEMA17 on the carriage, 16-tooth GT2 pulley driving a 3D printed 80-tooth pulley on a 6002RS bearing, so 5:1 (`Y_MOTOR_REDUCTION 5`).
- 3D printed parts: JJrobots' Thingiverse repository (linked from the Instructables guide).
