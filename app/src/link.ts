import { SliderStatus } from './protocol';

export type ConnectionState = 'disconnected' | 'connecting' | 'connected';
export type LinkMode = 'wifi' | 'bluetooth';

// What the UI needs from a connection, whether it is Wi-Fi (UDP) or Bluetooth (HM-10)
export interface SliderLink {
  connection: ConnectionState;
  deviceName: string | null;
  status: SliderStatus | null;
  statusStale: boolean;
  error: string | null;
  clearError: () => void;
  disconnect: () => void | Promise<void>;
  send: (bytes: Uint8Array) => Promise<boolean>;
}

// Splits a byte stream into "\n" terminated lines
export class LineBuffer {
  private buffer = '';
  push(text: string, onLine: (line: string) => void) {
    this.buffer += text;
    const lines = this.buffer.split('\n');
    this.buffer = lines.pop() ?? '';
    if (this.buffer.length > 200) this.buffer = ''; // garbage protection
    lines.forEach(onLine);
  }
  clear() {
    this.buffer = '';
  }
}
