import { useCallback, useEffect, useRef, useState } from 'react';
import { PermissionsAndroid, Platform } from 'react-native';
import AsyncStorage from '@react-native-async-storage/async-storage';
import { BleManager, Device, State, Subscription } from 'react-native-ble-plx';
import { SliderLink } from './link';
import {
  base64ToText,
  HM10_CHARACTERISTIC,
  HM10_SERVICE,
  parseStatusLine,
  SliderStatus,
  toBase64,
} from './protocol';

const LAST_DEVICE_KEY = 'slider.lastDevice';
const SCAN_SECONDS = 12;
const STATUS_STALE_MS = 3000;

let manager: BleManager | null = null;
function getManager(): BleManager {
  if (!manager) manager = new BleManager();
  return manager;
}

export interface FoundDevice {
  id: string;
  name: string;
  rssi: number | null;
  likelySlider: boolean; // advertises the HM-10 UART service (FFE0)
}

async function requestAndroidPermissions(): Promise<boolean> {
  if (Platform.OS !== 'android') return true;
  if (Platform.Version >= 31) {
    const res = await PermissionsAndroid.requestMultiple([
      PermissionsAndroid.PERMISSIONS.BLUETOOTH_SCAN,
      PermissionsAndroid.PERMISSIONS.BLUETOOTH_CONNECT,
    ]);
    return Object.values(res).every((r) => r === PermissionsAndroid.RESULTS.GRANTED);
  }
  const res = await PermissionsAndroid.request(PermissionsAndroid.PERMISSIONS.ACCESS_FINE_LOCATION);
  return res === PermissionsAndroid.RESULTS.GRANTED;
}

// Bluetooth (HM-10) link. autoConnect: reconnect to the last used module when Bluetooth is on.
export function useBleSlider(autoConnect: boolean) {
  const [bleState, setBleState] = useState<State>(State.Unknown);
  const [scanning, setScanning] = useState(false);
  const [devices, setDevices] = useState<FoundDevice[]>([]);
  const [connection, setConnection] = useState<SliderLink['connection']>('disconnected');
  const [deviceName, setDeviceName] = useState<string | null>(null);
  const [status, setStatus] = useState<SliderStatus | null>(null);
  const [statusStale, setStatusStale] = useState(true);
  const [error, setError] = useState<string | null>(null);

  const deviceRef = useRef<Device | null>(null);
  const writeWithResponse = useRef(false);
  const rxBuffer = useRef('');
  const lastStatusAt = useRef(0);
  const subs = useRef<Subscription[]>([]);
  const scanTimer = useRef<ReturnType<typeof setTimeout> | null>(null);
  const lastDeviceId = useRef<string | null>(null);
  const userDisconnect = useRef(false);
  const connecting = useRef(false);
  const autoConnectRef = useRef(autoConnect);
  autoConnectRef.current = autoConnect;
  const connectRef = useRef<(id: string) => Promise<void>>(async () => {});

  const clearSubs = () => {
    subs.current.forEach((s) => s.remove());
    subs.current = [];
  };

  const stopScan = useCallback(() => {
    if (scanTimer.current) clearTimeout(scanTimer.current);
    scanTimer.current = null;
    getManager().stopDeviceScan().catch(() => {});
    setScanning(false);
  }, []);

  const startScan = useCallback(async () => {
    setError(null);
    if (!(await requestAndroidPermissions())) {
      setError('Bluetooth permission denied. Allow it in your phone settings.');
      return;
    }
    if ((await getManager().state()) !== State.PoweredOn) {
      setError('Bluetooth is off. Turn it on to continue.');
      return;
    }
    setDevices([]);
    setScanning(true);
    try {
      await getManager().startDeviceScan(null, { allowDuplicates: false }, (err, dev) => {
        if (err) {
          setError(`Scan error: ${err.message}`);
          setScanning(false);
          return;
        }
        if (!dev) return;
        const name = dev.localName ?? dev.name;
        const likelySlider = (dev.serviceUUIDs ?? []).some((u) => u.toLowerCase().includes('ffe0'));
        if (!name && !likelySlider) return;
        setDevices((prev) => {
          const next = prev.filter((d) => d.id !== dev.id);
          next.push({ id: dev.id, name: name ?? 'Unnamed', rssi: dev.rssi, likelySlider });
          return next.sort(
            (a, b) => Number(b.likelySlider) - Number(a.likelySlider) || (b.rssi ?? -999) - (a.rssi ?? -999),
          );
        });
        // Reconnect automatically to the last used slider
        if (autoConnectRef.current && dev.id === lastDeviceId.current && !deviceRef.current) {
          connectRef.current(dev.id);
        }
      });
    } catch (e) {
      setError(`Couldn't start scanning: ${(e as Error).message}`);
      setScanning(false);
      return;
    }
    scanTimer.current = setTimeout(stopScan, SCAN_SECONDS * 1000);
  }, [stopScan]);

  const handleData = useCallback((text: string) => {
    rxBuffer.current += text;
    const lines = rxBuffer.current.split('\n');
    rxBuffer.current = lines.pop() ?? '';
    if (rxBuffer.current.length > 200) rxBuffer.current = ''; // garbage protection
    for (const line of lines) {
      const s = parseStatusLine(line);
      if (s) {
        lastStatusAt.current = Date.now();
        setStatus(s);
        setStatusStale(false);
      }
    }
  }, []);

  const connect = useCallback(
    async (id: string) => {
      if (connecting.current) return;
      connecting.current = true;
      stopScan();
      setError(null);
      setConnection('connecting');
      userDisconnect.current = false;
      try {
        const m = getManager();
        let dev = await m.connectToDevice(id, { timeout: 10000 });
        dev = await dev.discoverAllServicesAndCharacteristics();
        const chars = await dev.characteristicsForService(HM10_SERVICE).catch(() => []);
        const ch = chars.find((c) => c.uuid.toLowerCase() === HM10_CHARACTERISTIC);
        if (!ch) {
          await m.cancelDeviceConnection(id).catch(() => {});
          throw new Error("This device has no HM-10 service (FFE0/FFE1). Make sure you picked the right module.");
        }
        writeWithResponse.current = !ch.isWritableWithoutResponse;
        deviceRef.current = dev;
        rxBuffer.current = '';
        clearSubs();
        subs.current.push(
          dev.monitorCharacteristicForService(HM10_SERVICE, HM10_CHARACTERISTIC, (err, c) => {
            if (err || !c?.value) return;
            handleData(base64ToText(c.value));
          }),
          m.onDeviceDisconnected(id, () => {
            clearSubs();
            deviceRef.current = null;
            setConnection('disconnected');
            setStatus(null);
            setStatusStale(true);
            if (!userDisconnect.current) {
              setError('Connection lost. Scan again to reconnect.');
            }
          }),
        );
        lastDeviceId.current = id;
        AsyncStorage.setItem(LAST_DEVICE_KEY, id).catch(() => {});
        setDeviceName(dev.localName ?? dev.name ?? 'HM-10');
        setConnection('connected');
      } catch (e) {
        deviceRef.current = null;
        setConnection('disconnected');
        setError(`Couldn't connect: ${(e as Error).message}`);
      } finally {
        connecting.current = false;
      }
    },
    [handleData, stopScan],
  );
  connectRef.current = connect;

  const disconnect = useCallback(async () => {
    userDisconnect.current = true;
    const dev = deviceRef.current;
    if (dev) await getManager().cancelDeviceConnection(dev.id).catch(() => {});
  }, []);

  const send = useCallback(async (bytes: Uint8Array): Promise<boolean> => {
    const dev = deviceRef.current;
    if (!dev) {
      setError('The slider is not connected.');
      return false;
    }
    const b64 = toBase64(bytes);
    try {
      if (writeWithResponse.current) {
        await dev.writeCharacteristicWithResponseForService(HM10_SERVICE, HM10_CHARACTERISTIC, b64);
      } else {
        await dev.writeCharacteristicWithoutResponseForService(HM10_SERVICE, HM10_CHARACTERISTIC, b64);
      }
      return true;
    } catch (e) {
      setError(`Couldn't send the command: ${(e as Error).message}`);
      return false;
    }
  }, []);

  // Bluetooth adapter state + auto reconnect on start
  useEffect(() => {
    const m = getManager();
    const sub = m.onStateChange((s) => {
      setBleState(s);
      if (s === State.PoweredOn && autoConnectRef.current && lastDeviceId.current && !deviceRef.current) {
        startScan();
      }
    }, true);
    AsyncStorage.getItem(LAST_DEVICE_KEY)
      .then(async (id) => {
        lastDeviceId.current = id;
        if (id && autoConnectRef.current && (await m.state()) === State.PoweredOn) startScan();
      })
      .catch(() => {});
    return () => {
      sub.remove();
      clearSubs();
      stopScan();
    };
  }, [startScan, stopScan]);

  // Mark status as stale when the slider stops reporting (old firmware or out of range)
  useEffect(() => {
    if (connection !== 'connected') return;
    const t = setInterval(() => {
      setStatusStale(Date.now() - lastStatusAt.current > STATUS_STALE_MS);
    }, 1000);
    return () => clearInterval(t);
  }, [connection]);

  const link: SliderLink = {
    connection,
    deviceName,
    status,
    statusStale,
    error,
    clearError: () => setError(null),
    disconnect,
    send,
  };

  return {
    ...link,
    bleState,
    scanning,
    devices,
    startScan,
    stopScan,
    connect,
  };
}
