# Motorized camera slider: Bluetooth (BLE) firmware and app

[Türkçe](README.tr.md)

A community continuation of the **JJrobots Camera Slider with tracking**. The original company's shop, control app and DEVIA board are no longer available, so this repository keeps the project usable:

- `firmware/CameraSlider_v7_BLE/`: firmware for the DEVIA M0 board (SAMD21) with **HM-10 Bluetooth Low Energy** control. The original Wi-Fi control still works.
- `app/`: a new **iOS and Android** control app (Expo / React Native, `react-native-ble-plx`).
- `docs/hardware.md`: DEVIA board schematic (archived PDF), pin map, how to replace the board, and mechanics.
- `original-firmware/`: the original JJrobots v1.10 code, unchanged, for reference.

Original build guide: <https://www.instructables.com/MOTORIZED-CAMERA-SLIDER-With-TRACKING-SYSTEM-3D-Pr/>

## Wiring the HM-10

The HM-10 is connected to the free **SERVO1/SERVO2** pins and used as a second hardware UART (SERCOM2).

| HM-10 | DEVIA board |
|---|---|
| VCC | 5 V from the servo header (3.3 V for bare modules without a regulator) |
| GND | GND |
| TXD | **D3** (SERVO1, PA09) |
| RXD | **D4** (SERVO2, PA08) |

Both sides use 3.3 V logic, so no level shifter is needed. The baud rate is 9600, the HM-10 factory default.

## Firmware

In the Arduino IDE, select the board **Arduino/Genuino Zero (Native USB Port)** (from the "Arduino SAMD Boards" package), then open and upload `firmware/CameraSlider_v7_BLE/CameraSlider_v7_BLE.ino`.

Changes from v1.10:

- **BLE control:** HM-10 on SERCOM2. Wi-Fi (UDP) and BLE use the same 20-byte commands.
- **Optional Wi-Fi:** set `WIFI_ENABLED 0` in `Configuration.h` for Bluetooth-only use. Start-up skips the ESP8266 setup (a few seconds faster, about 40 s faster if no working ESP8266 is fitted) and the Wi-Fi port is ignored.
- **Status telemetry:** the slider sends state, position, camera angle and countdown over BLE.
- **600 mm travel limit** (`ROBOT_MAX_X`). The rail length coming from the app is clamped.
- **Pan ratio corrected for 80/16 pulleys:** 44.44 steps/degree instead of 32.
- **Non-blocking delayed start:** STOP works during the 15 s countdown.
- **Speed changes no longer block starting:** a speed change while stopped used to make the next start command be rejected.
- Minor fixes (`ESPsendCommand` return value, a TC5 sync wait).

### Calibration

`X_AXIS_STEPS_PER_UNIT = 43.5` is the original value. To check it, set the rail length to 100 mm, start the slider and measure how far the carriage actually travels. The new value is `43.5 × 100 / measured_mm`. Update it in both `Configuration.h` and `app/src/protocol.ts`.

There are no endstops, so "Start" assumes the carriage is at the motor end.

## App

BLE needs native code, so the app does **not** run in Expo Go. Build a development build and test on a real phone, since simulators have no Bluetooth.

```bash
cd app
npm install
npx expo run:ios --device      # Xcode + Apple ID
npx expo run:android --device  # Android SDK
```

To build in the cloud instead: `npx eas-cli@latest build --profile development --platform all`.

Before publishing to the stores, change `com.cameraslider.ble` in `app.json` to your own identifier.

## Protocol

App to slider: 20 bytes, int32 big-endian. BLE service `FFE0`, characteristic `FFE1`.

| Bytes | Field |
|---|---|
| 0–3 | `J0CS` stop · `J1CS` start · `J2CS` continue · `J3CS` delayed start · `J4CS` delayed continue · `J5CS` speed |
| 4–7 | rail length (mm) |
| 8–11 | object distance from the rail (mm), 0 = no tracking |
| 12–15 | object position along the rail (mm) |
| 16–19 | speed 0–100 |

Slider to app: `S,<state>,<position mm>,<angle ×10>,<countdown s>,<rail mm>\n`, where state is 0 = stopped, 1 = moving, 2 = stopping, 3 = countdown.

## License and credits

The original Camera Slider and its firmware are by [JJrobots](https://www.instructables.com/member/jjrobots/) (Jose Julio and Juan Pedro), released under GPL v2. This repository is GPL v2 as well (see `LICENSE`).

This project is not affiliated with JJrobots. The 3D printed parts are not included here; get them from JJrobots' Thingiverse repository, which is linked from the Instructables guide.
