# Motorized camera slider: Wi-Fi and Bluetooth app and firmware

[Türkçe](README.tr.md)

A community continuation of the **JJrobots Camera Slider with tracking**. The original company's shop, control app and DEVIA board are no longer available, so this repository keeps the project usable. The new app connects to the slider in two ways:

- **Wi-Fi**, with no extra hardware, through the board's own ESP8266.
- **Bluetooth** (optional), through an HM-10 BLE module added to the board.

Repository contents:

- `firmware/CameraSlider_v7_BLE/`: firmware for the DEVIA M0 board (SAMD21). It accepts the same commands over Wi-Fi and Bluetooth and reports status on both.
- `app/`: a new **iOS and Android** control app (Expo / React Native). `app/modules/slider-udp/` is a small native UDP module (Swift and Kotlin) for the Wi-Fi link.
- `docs/hardware.md`: the DEVIA board schematic (archived PDF), pin map, how to replace the board, and mechanics.
- `original-firmware/`: the original JJrobots v1.10 code, unchanged, for reference.

Original build guide: <https://www.instructables.com/MOTORIZED-CAMERA-SLIDER-With-TRACKING-SYSTEM-3D-Pr/>

## Firmware

In the Arduino IDE, select the board **Arduino/Genuino Zero (Native USB Port)** (from the "Arduino SAMD Boards" package), then open and upload `firmware/CameraSlider_v7_BLE/CameraSlider_v7_BLE.ino`.

Changes from v1.10:

- **Status telemetry:** the slider sends state, position, camera angle and countdown over both Wi-Fi and Bluetooth (5 Hz while moving, 1 Hz when stopped).
- **BLE control:** HM-10 on SERCOM2. Wi-Fi (UDP) and BLE use the same 20-byte commands.
- **Optional Wi-Fi:** set `WIFI_ENABLED 0` in `Configuration.h` for Bluetooth-only use. Start-up skips the ESP8266 setup (a few seconds faster, about 40 s faster if no working ESP8266 is fitted) and the Wi-Fi port is ignored.
- **600 mm travel limit** (`ROBOT_MAX_X`). The rail length coming from the app is clamped.
- **Pan ratio corrected for 80/16 pulleys:** 44.44 steps/degree instead of 32.
- **Non-blocking delayed start:** STOP works during the 15 s countdown.
- **Speed changes no longer block starting:** a speed change while stopped used to make the next start command be rejected.
- Minor fixes (`ESPsendCommand` return value, a TC5 sync wait).

### Calibration

`X_AXIS_STEPS_PER_UNIT = 43.5` is the original value. To check it, set the rail length to 100 mm, start the slider and measure how far the carriage actually travels. The new value is `43.5 × 100 / measured_mm`. Update it in both `Configuration.h` and `app/src/protocol.ts`.

There are no endstops, so "Start" assumes the carriage is at the motor end.

## Wiring the HM-10 (Bluetooth only)

Skip this if you use Wi-Fi. The HM-10 connects to the free **SERVO1/SERVO2** pins and is used as a second hardware UART (SERCOM2).

| HM-10 | DEVIA board |
|---|---|
| VCC | 5 V from the servo header (3.3 V for bare modules without a regulator) |
| GND | GND |
| TXD | **D3** (SERVO1, PA09) |
| RXD | **D4** (SERVO2, PA08) |

Both sides use 3.3 V logic, so no level shifter is needed. The baud rate is 9600, the HM-10 factory default.

## App

Bluetooth and UDP need native code, so the app does **not** run in Expo Go. Build a development build and test on a real phone, since simulators have neither Bluetooth nor the slider's Wi-Fi network.

```bash
cd app
npm install
npx expo run:ios --device      # Xcode + Apple ID
npx expo run:android --device  # Android SDK
```

To build in the cloud instead: `npx eas-cli@latest build --profile development --platform all`.

Before publishing to the stores, change `com.cameraslider.ble` in `app.json` to your own identifier.

### Using it

Pick **Wi-Fi** or **Bluetooth** at the top of the app; the choice is remembered.

**Over Wi-Fi:**

1. Power the slider and wait 5–10 s. It creates a Wi-Fi network whose name starts with `SLIDER`.
2. Join that network in your phone's Wi-Fi settings (password `87654321`), then go back to the app.
3. On iPhone, allow "local network" access when asked.
4. Position and camera angle appear in the status card.

The slider's network has no internet. The phone keeps using mobile data for the internet, and slider commands still go over Wi-Fi (on Android the app binds its socket to the Wi-Fi network for this).

The firmware sends status to `192.168.4.2`, which is the address the first device to join the slider's network gets. If another device joined first, commands still work but live position may not show. In that case disconnect the other device and restart the slider.

**Over Bluetooth:** tap **Find slider** and pick the HM-10 (usually `HMSoft`, `BT05` or `MLT-BT05`). The app reconnects to the last module automatically.

## Protocol

App to slider: 20 bytes, int32 big-endian.

| Bytes | Field |
|---|---|
| 0–3 | `J0CS` stop · `J1CS` start · `J2CS` continue · `J3CS` delayed start · `J4CS` delayed continue · `J5CS` speed |
| 4–7 | rail length (mm) |
| 8–11 | object distance from the rail (mm), 0 = no tracking |
| 12–15 | object position along the rail (mm) |
| 16–19 | speed 0–100 |

- **Wi-Fi:** UDP to `192.168.4.1:2222`. Status lines arrive at `192.168.4.2:2223`.
- **BLE:** service `FFE0`, characteristic `FFE1` (write without response and notify).

Slider to app: `S,<state>,<position mm>,<angle ×10>,<countdown s>,<rail mm>\n`, where state is 0 = stopped, 1 = moving, 2 = stopping, 3 = countdown.

## License and credits

The original Camera Slider and its firmware are by [JJrobots](https://www.instructables.com/member/jjrobots/) (Jose Julio and Juan Pedro), released under GPL v2. This repository is GPL v2 as well (see `LICENSE`).

This project is not affiliated with JJrobots. The 3D printed parts are not included here; get them from JJrobots' Thingiverse repository, which is linked from the Instructables guide.
