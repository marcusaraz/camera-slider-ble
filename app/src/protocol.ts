// Camera slider protocol (same as the JJrobots Wi-Fi app, carried over HM-10 BLE).
//
// App -> slider: 20 bytes
//   [0..3]   "J<n>CS"  n: 0 stop, 1 start, 2 continue, 3 delayed start, 4 delayed continue, 5 speed
//   [4..7]   rail length (mm)
//   [8..11]  object-rail distance (mm), 0 = no tracking
//   [12..15] object position along the rail, from the start point (mm)
//   [16..19] speed 0..100
//   all int32 big endian
//
// Slider -> app: text lines
//   S,<state>,<position mm>,<angle 0.1 deg>,<countdown s>,<rail mm>\n

export const HM10_SERVICE = '0000ffe0-0000-1000-8000-00805f9b34fb';
export const HM10_CHARACTERISTIC = '0000ffe1-0000-1000-8000-00805f9b34fb';

// Must match firmware/CameraSlider_v7_BLE/Configuration.h
export const RAIL_MAX_MM = 600;
export const RAIL_MIN_MM = 10;
export const X_STEPS_PER_MM = 43.5;
export const MIN_SPEED_STEPS = 1;
export const MAX_SPEED_STEPS = 2500;
export const DELAYED_START_SECONDS = 15;

export enum Command {
  Stop = 0,
  Start = 1,
  Continue = 2,
  DelayedStart = 3,
  DelayedContinue = 4,
  Speed = 5,
}

export interface SliderParams {
  railLength: number;
  tracking: boolean;
  objectDistance: number;
  objectPosition: number;
  speed: number; // 0..100
}

export const DEFAULT_PARAMS: SliderParams = {
  railLength: RAIL_MAX_MM,
  tracking: false,
  objectDistance: 500,
  objectPosition: 300,
  speed: 30,
};

export type SliderState = 'stopped' | 'moving' | 'stopping' | 'countdown';

export interface SliderStatus {
  state: SliderState;
  positionMm: number;
  angleDeg: number;
  countdown: number;
  railLength: number;
}

const STATES: SliderState[] = ['stopped', 'moving', 'stopping', 'countdown'];

export function clamp(v: number, min: number, max: number): number {
  return Math.min(max, Math.max(min, v));
}

export function encodeCommand(cmd: Command, p: SliderParams): Uint8Array {
  const bytes = new Uint8Array(20);
  const view = new DataView(bytes.buffer);
  bytes[0] = 0x4a; // J
  bytes[1] = 0x30 + cmd;
  bytes[2] = 0x43; // C
  bytes[3] = 0x53; // S
  const withParams = cmd >= Command.Start && cmd <= Command.DelayedContinue;
  if (withParams) {
    view.setInt32(4, Math.round(clamp(p.railLength, RAIL_MIN_MM, RAIL_MAX_MM)), false);
    view.setInt32(8, p.tracking ? Math.round(Math.max(1, p.objectDistance)) : 0, false);
    view.setInt32(12, Math.round(p.objectPosition), false);
  }
  if (cmd !== Command.Stop) {
    view.setInt32(16, Math.round(clamp(p.speed, 0, 100)), false);
  }
  return bytes;
}

export function parseStatusLine(line: string): SliderStatus | null {
  const parts = line.trim().split(',');
  if (parts.length < 6 || parts[0] !== 'S') return null;
  const n = parts.slice(1).map(Number);
  if (n.some((x) => !Number.isFinite(x))) return null;
  return {
    state: STATES[n[0]] ?? 'stopped',
    positionMm: n[1],
    angleDeg: n[2] / 10,
    countdown: n[3],
    railLength: n[4],
  };
}

// Same mapping as the firmware: speed^3/1000 -> 0..1000 -> steps/s
export function speedToMmPerSec(speed: number): number {
  const cameraSpeed = Math.pow(clamp(speed, 0, 100), 3) / 1000;
  const steps = (cameraSpeed / 1000) * (MAX_SPEED_STEPS - MIN_SPEED_STEPS) + MIN_SPEED_STEPS;
  return steps / X_STEPS_PER_MM;
}

export function formatDuration(seconds: number): string {
  if (!Number.isFinite(seconds)) return '-';
  const s = Math.round(seconds);
  const h = Math.floor(s / 3600);
  const m = Math.floor((s % 3600) / 60);
  const r = s % 60;
  if (h > 0) return `${h} sa ${m} dk`;
  if (m > 0) return `${m} dk ${r} sn`;
  return `${r} sn`;
}

// Base64 helpers (react-native-ble-plx sends/receives base64 strings)
const B64 = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/';

export function toBase64(bytes: Uint8Array): string {
  let out = '';
  for (let i = 0; i < bytes.length; i += 3) {
    const a = bytes[i];
    const b = i + 1 < bytes.length ? bytes[i + 1] : 0;
    const c = i + 2 < bytes.length ? bytes[i + 2] : 0;
    const n = (a << 16) | (b << 8) | c;
    out += B64[(n >> 18) & 63] + B64[(n >> 12) & 63];
    out += i + 1 < bytes.length ? B64[(n >> 6) & 63] : '=';
    out += i + 2 < bytes.length ? B64[n & 63] : '=';
  }
  return out;
}

export function base64ToText(b64: string): string {
  let out = '';
  let buffer = 0;
  let bits = 0;
  for (const ch of b64) {
    const v = B64.indexOf(ch);
    if (v < 0) continue; // skips '=' and whitespace
    buffer = (buffer << 6) | v;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out += String.fromCharCode((buffer >> bits) & 0xff);
    }
  }
  return out;
}
