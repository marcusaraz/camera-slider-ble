import { useCallback, useEffect, useRef, useState } from 'react';
import { AppState } from 'react-native';
import SliderUdp from '../modules/slider-udp/src/SliderUdpModule';
import { ConnectionState, LineBuffer, SliderLink } from './link';
import { base64ToText, parseStatusLine, SliderStatus, toBase64 } from './protocol';

// The slider creates its own Wi-Fi network "SLIDERxx" (password 87654321).
// Commands go to the ESP8266 at 192.168.4.1:2222. The firmware sends status lines to
// 192.168.4.2:2223, the address the first phone that joins the network usually gets.
export const WIFI_SLIDER_IP = '192.168.4.1';
export const WIFI_COMMAND_PORT = 2222;
export const WIFI_STATUS_PORT = 2223;
export const WIFI_PASSWORD = '87654321';

const STATUS_STALE_MS = 3000;

export function useWifiSlider(): SliderLink & { connect: () => void } {
  const [connection, setConnection] = useState<ConnectionState>('disconnected');
  const [status, setStatus] = useState<SliderStatus | null>(null);
  const [statusStale, setStatusStale] = useState(true);
  const [error, setError] = useState<string | null>(null);

  const open = useRef(false);
  const lines = useRef(new LineBuffer());
  const lastStatusAt = useRef(0);

  // Status lines from the slider
  useEffect(() => {
    const sub = SliderUdp.addListener('onMessage', (msg) => {
      lines.current.push(base64ToText(msg.data), (line) => {
        const s = parseStatusLine(line);
        if (s) {
          lastStatusAt.current = Date.now();
          setStatus(s);
          setStatusStale(false);
        }
      });
    });
    return () => sub.remove();
  }, []);

  const openSocket = useCallback(async () => {
    try {
      await SliderUdp.open(WIFI_STATUS_PORT);
      open.current = true;
      setConnection('connected');
    } catch (e) {
      open.current = false;
      setConnection('disconnected');
      setError(`Couldn't open the Wi-Fi link: ${(e as Error).message}`);
    }
  }, []);

  // UDP has no connection: "connected" means the app is ready to send and listen.
  // Whether the slider answers shows up as fresh or stale status.
  const connect = useCallback(() => {
    if (open.current) return;
    setError(null);
    setConnection('connecting');
    openSocket();
  }, [openSocket]);

  const disconnect = useCallback(() => {
    open.current = false;
    SliderUdp.close();
    lines.current.clear();
    setConnection('disconnected');
    setStatus(null);
    setStatusStale(true);
  }, []);

  // The user usually leaves the app to join the slider's network. Reopen the socket on return so
  // it is bound to the current Wi-Fi network.
  useEffect(() => {
    const sub = AppState.addEventListener('change', (s) => {
      if (s === 'active' && open.current) openSocket();
    });
    return () => sub.remove();
  }, [openSocket]);

  const send = useCallback(async (bytes: Uint8Array): Promise<boolean> => {
    if (!open.current) {
      setError('Wi-Fi is not ready. Tap Connect.');
      return false;
    }
    try {
      await SliderUdp.send(WIFI_SLIDER_IP, WIFI_COMMAND_PORT, toBase64(bytes));
      return true;
    } catch (e) {
      setError(`Couldn't send the command: ${(e as Error).message}. Is your phone on the SLIDER Wi-Fi?`);
      return false;
    }
  }, []);

  useEffect(() => {
    if (connection !== 'connected') return;
    const t = setInterval(() => {
      setStatusStale(Date.now() - lastStatusAt.current > STATUS_STALE_MS);
    }, 1000);
    return () => clearInterval(t);
  }, [connection]);

  useEffect(
    () => () => {
      if (open.current) SliderUdp.close();
    },
    [],
  );

  return {
    connection,
    deviceName: 'SLIDER Wi-Fi',
    status,
    statusStale,
    error,
    clearError: () => setError(null),
    connect,
    disconnect,
    send,
  };
}
