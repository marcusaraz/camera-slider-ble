# Hardware notes: JJrobots DEVIA control board

The DEVIA Robotics Control Board v1.0 was made by JJrobots for the Camera Slider, PyBot arm, iBoardbot, Sphere-o-bot and other kits. As of 2026 the jjrobots.com shop no longer responds and the board seems to be out of production.

## Schematic and documentation

JJrobots published a schematic PDF. The original link is dead, but the Internet Archive has copies:

- DEVIA board schematic (PDF): <https://web.archive.org/web/20230723045033/https://jjrobots.com/wp-content/uploads/2019/09/DEVIA-board-SCHEMATIC.pdf>
- DEVIA product page: <https://web.archive.org/web/20240314110539/https://jjrobots.com/product/devia-robotics-control-board-v1-0/>
- Camera Slider build guide (Instructables): <https://www.instructables.com/MOTORIZED-CAMERA-SLIDER-With-TRACKING-SYSTEM-3D-Pr/>

No PCB layout or Gerber files for the DEVIA board were found on GitHub. The schematic is not included in this repository because its license was never stated. Use the archived link above.

For a replacement built from off-the-shelf parts (a SAMD21 board, RAMPS 1.6, A4988 drivers and an ESP8266), see [marcplouhinec/diy-robotic-arm](https://github.com/marcplouhinec/diy-robotic-arm). It targets the PyBot arm, but it replaces the same DEVIA board, and it includes its own schematic and Gerber files (no license stated, so check with the author before reusing them).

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
