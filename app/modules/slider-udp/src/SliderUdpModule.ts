import { NativeModule, requireNativeModule } from 'expo';

import { SliderUdpModuleEvents } from './SliderUdp.types';

// Minimal UDP socket: one socket bound to listenPort, used to receive and to send.
declare class SliderUdpModule extends NativeModule<SliderUdpModuleEvents> {
  open(listenPort: number): Promise<void>;
  send(host: string, port: number, base64: string): Promise<void>;
  close(): void;
}

export default requireNativeModule<SliderUdpModule>('SliderUdp');
