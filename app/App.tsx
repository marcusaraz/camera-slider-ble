import { useEffect, useRef, useState } from 'react';
import {
  ActivityIndicator,
  Pressable,
  ScrollView,
  StyleSheet,
  Switch,
  Text,
  TextInput,
  View,
} from 'react-native';
import { StatusBar } from 'expo-status-bar';
import { SafeAreaProvider, SafeAreaView } from 'react-native-safe-area-context';
import Slider from '@react-native-community/slider';
import AsyncStorage from '@react-native-async-storage/async-storage';
import { State } from 'react-native-ble-plx';
import {
  clamp,
  Command,
  DEFAULT_PARAMS,
  DELAYED_START_SECONDS,
  encodeCommand,
  formatDuration,
  RAIL_MAX_MM,
  RAIL_MIN_MM,
  SliderParams,
  SliderState,
  speedToMmPerSec,
} from './src/protocol';
import { useBleSlider } from './src/useBleSlider';
import { useWifiSlider, WIFI_PASSWORD } from './src/useWifiSlider';
import { LinkMode } from './src/link';
import { RailView } from './src/RailView';
import { colors } from './src/theme';

const PARAMS_KEY = 'slider.params';
const MODE_KEY = 'slider.mode';
const SPEED_SEND_INTERVAL_MS = 150;

const STATE_LABEL: Record<SliderState, string> = {
  stopped: 'Stopped',
  moving: 'Moving',
  stopping: 'Stopping…',
  countdown: 'Countdown',
};

export default function App() {
  return (
    <SafeAreaProvider>
      <SafeAreaView style={styles.safe} edges={['top', 'left', 'right']}>
        <StatusBar style="light" />
        <Main />
      </SafeAreaView>
    </SafeAreaProvider>
  );
}

function Main() {
  const [mode, setMode] = useState<LinkMode>('wifi');
  const ble = useBleSlider(mode === 'bluetooth');
  const wifi = useWifiSlider();
  const slider = mode === 'wifi' ? wifi : ble;
  const [params, setParams] = useState<SliderParams>(DEFAULT_PARAMS);
  const loaded = useRef(false);
  const lastSpeedSent = useRef(0);
  const speedTimer = useRef<ReturnType<typeof setTimeout> | null>(null);

  // Load / save settings
  useEffect(() => {
    AsyncStorage.getItem(PARAMS_KEY)
      .then((raw) => {
        if (raw) setParams({ ...DEFAULT_PARAMS, ...JSON.parse(raw) });
      })
      .catch(() => {})
      .finally(() => (loaded.current = true));
  }, []);
  useEffect(() => {
    if (loaded.current) AsyncStorage.setItem(PARAMS_KEY, JSON.stringify(params)).catch(() => {});
  }, [params]);
  useEffect(() => {
    AsyncStorage.getItem(MODE_KEY)
      .then((m) => {
        if (m === 'wifi' || m === 'bluetooth') setMode(m);
      })
      .catch(() => {});
  }, []);

  // Only one link is active at a time
  const { stopScan: bleStopScan, disconnect: bleDisconnect } = ble;
  const { connect: wifiConnect, disconnect: wifiDisconnect } = wifi;
  useEffect(() => {
    if (mode === 'wifi') {
      bleStopScan();
      bleDisconnect();
      wifiConnect();
    } else {
      wifiDisconnect();
    }
  }, [mode, bleStopScan, bleDisconnect, wifiConnect, wifiDisconnect]);

  const changeMode = (m: LinkMode) => {
    setMode(m);
    AsyncStorage.setItem(MODE_KEY, m).catch(() => {});
  };

  const connected = slider.connection === 'connected';
  const st = slider.status;
  const state: SliderState = st?.state ?? 'stopped';
  const isStopped = state === 'stopped';
  const isRunning = state === 'moving' || state === 'countdown';

  const update = (patch: Partial<SliderParams>) => setParams((p) => ({ ...p, ...patch }));
  const send = (cmd: Command, p: SliderParams = params) => slider.send(encodeCommand(cmd, p));

  // Live speed changes while moving (throttled)
  const onSpeedChange = (v: number) => {
    const speed = Math.round(v);
    const next = { ...params, speed };
    setParams(next);
    // Without status (stale) the state is unknown: send anyway, the firmware ignores it when stopped
    if (!connected || (!slider.statusStale && state !== 'moving')) return;
    const wait = SPEED_SEND_INTERVAL_MS - (Date.now() - lastSpeedSent.current);
    if (speedTimer.current) clearTimeout(speedTimer.current);
    const fire = () => {
      lastSpeedSent.current = Date.now();
      send(Command.Speed, next);
    };
    if (wait <= 0) fire();
    else speedTimer.current = setTimeout(fire, wait);
  };

  const mmPerSec = speedToMmPerSec(params.speed);
  const travelTime = params.railLength / mmPerSec;
  // Without status the app can't know if the slider is stopped; the firmware rejects a start while moving
  const canStart = connected && (isStopped || slider.statusStale);

  return (
    <ScrollView style={styles.scroll} contentContainerStyle={styles.content} keyboardShouldPersistTaps="handled">
      <View style={styles.header}>
        <Text style={styles.title}>Camera Slider</Text>
        <ConnectionPill connection={slider.connection} name={slider.deviceName} />
      </View>

      {slider.error && (
        <Pressable onPress={slider.clearError} style={styles.errorBox}>
          <Text style={styles.errorText}>{slider.error}</Text>
          <Text style={styles.errorHint}>Tap to dismiss</Text>
        </Pressable>
      )}

      <View style={styles.segment}>
        {(['wifi', 'bluetooth'] as LinkMode[]).map((m) => (
          <Pressable
            key={m}
            onPress={() => changeMode(m)}
            accessibilityRole="button"
            accessibilityState={{ selected: mode === m }}
            style={[styles.segmentItem, mode === m && styles.segmentItemActive]}
          >
            <Text style={[styles.segmentText, mode === m && styles.segmentTextActive]}>
              {m === 'wifi' ? 'Wi-Fi' : 'Bluetooth'}
            </Text>
          </Pressable>
        ))}
      </View>

      {!connected && mode === 'wifi' ? (
        <Card title="Connection">
          <Text style={styles.muted}>Opening the Wi-Fi link…</Text>
          <Button label="Connect" onPress={wifi.connect} />
        </Card>
      ) : !connected ? (
        <Card title="Connection">
          {ble.bleState !== State.PoweredOn && ble.bleState !== State.Unknown && (
            <Text style={styles.muted}>Bluetooth is off or permission was not granted.</Text>
          )}
          <Button
            label={ble.scanning ? 'Scanning…' : 'Find slider'}
            onPress={ble.scanning ? ble.stopScan : ble.startScan}
            disabled={slider.connection === 'connecting'}
          />
          {slider.connection === 'connecting' && (
            <View style={styles.row}>
              <ActivityIndicator color={colors.accent} />
              <Text style={styles.muted}>  Connecting…</Text>
            </View>
          )}
          {ble.devices.map((d) => (
            <Pressable key={d.id} style={styles.deviceRow} onPress={() => ble.connect(d.id)}>
              <View style={{ flex: 1 }}>
                <Text style={styles.deviceName}>{d.name}</Text>
                <Text style={styles.small}>{d.likelySlider ? 'HM-10 UART (FFE0)' : d.id}</Text>
              </View>
              <Text style={styles.small}>{d.rssi ?? ''} dBm</Text>
            </Pressable>
          ))}
          {!ble.scanning && ble.devices.length === 0 && (
            <Text style={styles.muted}>
              Turn on the slider and tap "Find slider". HM-10 modules usually show up as "HMSoft", "BT05" or
              "MLT-BT05".
            </Text>
          )}
        </Card>
      ) : (
        <Card title="Status">
          <View style={styles.rowBetween}>
            <Text style={[styles.stateText, { color: stateColor(state) }]}>
              {slider.statusStale ? 'Waiting for data…' : STATE_LABEL[state]}
            </Text>
            {mode === 'bluetooth' && (
              <Pressable onPress={slider.disconnect}>
                <Text style={styles.link}>Disconnect</Text>
              </Pressable>
            )}
          </View>
          {state === 'countdown' && <Text style={styles.countdown}>{st?.countdown ?? 0}</Text>}
          <View style={styles.statsRow}>
            <Stat label="Position" value={st ? `${st.positionMm} mm` : '-'} />
            <Stat label="Camera angle" value={st ? `${st.angleDeg.toFixed(1)}°` : '-'} />
            <Stat label="Rail" value={st ? `${st.railLength} mm` : '-'} />
          </View>
          <View style={styles.progressTrack}>
            <View
              style={[
                styles.progressFill,
                { width: `${st ? clamp((st.positionMm / Math.max(1, st.railLength)) * 100, 0, 100) : 0}%` },
              ]}
            />
          </View>
          {slider.statusStale && mode === 'bluetooth' && (
            <Text style={styles.small}>
              The slider isn't sending status. Check that firmware v1.20-BLE is installed and HM-10 TX is wired to D3.
            </Text>
          )}
          {slider.statusStale && mode === 'wifi' && (
            <Text style={styles.small}>
              No reply from the slider yet. In your phone's Wi-Fi settings, join the network named SLIDER followed by
              two characters (password {WIFI_PASSWORD}), then come back. Commands are sent even while no status
              arrives.
            </Text>
          )}
        </Card>
      )}

      <Card title="Top view">
        <RailView
          railLength={params.railLength}
          positionMm={st?.positionMm ?? 0}
          tracking={params.tracking}
          objectDistance={params.objectDistance}
          objectPosition={params.objectPosition}
          angleDeg={connected && st ? st.angleDeg : null}
        />
      </Card>

      <Card title="Settings">
        <NumberField
          label="Rail length (travel)"
          unit="mm"
          value={params.railLength}
          min={RAIL_MIN_MM}
          max={RAIL_MAX_MM}
          onChange={(v) => update({ railLength: v })}
          hint={`Up to ${RAIL_MAX_MM} mm. The carriage moves back and forth over this distance.`}
        />
        <View style={[styles.rowBetween, { marginTop: 6 }]}>
          <View style={{ flex: 1 }}>
            <Text style={styles.label}>Object tracking</Text>
            <Text style={styles.small}>The camera keeps pointing at the object while moving.</Text>
          </View>
          <Switch
            value={params.tracking}
            onValueChange={(v) => update({ tracking: v })}
            trackColor={{ true: colors.accent, false: colors.border }}
          />
        </View>
        {params.tracking && (
          <>
            <NumberField
              label="Object Distance"
              unit="mm"
              value={params.objectDistance}
              min={1}
              max={100000}
              onChange={(v) => update({ objectDistance: v })}
              hint="Perpendicular distance from the object to the rail."
            />
            <NumberField
              label="Object Position on Rail"
              unit="mm"
              value={params.objectPosition}
              min={-100000}
              max={100000}
              onChange={(v) => update({ objectPosition: v })}
              hint="Measured from the start point (motor end)."
            />
          </>
        )}
        {!isStopped && connected && (
          <Text style={styles.small}>Changes apply the next time you start.</Text>
        )}
      </Card>

      <Card title="Speed">
        <View style={styles.rowBetween}>
          <Text style={styles.speedValue}>{params.speed}</Text>
          <Text style={styles.muted}>
            ≈ {mmPerSec < 1 ? mmPerSec.toFixed(2) : mmPerSec.toFixed(1)} mm/s · one pass {formatDuration(travelTime)}
          </Text>
        </View>
        <Slider
          minimumValue={0}
          maximumValue={100}
          step={1}
          value={params.speed}
          onValueChange={onSpeedChange}
          minimumTrackTintColor={colors.accent}
          maximumTrackTintColor={colors.border}
          thumbTintColor={colors.accent}
        />
        <Text style={styles.small}>
          Low values are very slow, for time-lapse. Speed changes apply instantly while moving.
        </Text>
      </Card>

      <Card title="Control">
        <Text style={styles.small}>
          Before start, move the carriage to the motor end
          {params.tracking ? ' and point the camera at the object' : ''}.
        </Text>
        <View style={styles.buttonGrid}>
          <Button label="Start" onPress={() => send(Command.Start)} disabled={!canStart} primary />
          <Button label="Continue" onPress={() => send(Command.Continue)} disabled={!canStart} />
        </View>
        <View style={styles.buttonGrid}>
          <Button
            label={`Delayed start (${DELAYED_START_SECONDS} s)`}
            onPress={() => send(Command.DelayedStart)}
            disabled={!canStart}
          />
          <Button
            label="Delayed continue"
            onPress={() => send(Command.DelayedContinue)}
            disabled={!canStart}
          />
        </View>
        <Pressable
          onPress={() => send(Command.Stop)}
          disabled={!connected}
          style={({ pressed }) => [styles.stopButton, !connected && styles.disabled, pressed && { opacity: 0.8 }]}
        >
          <Text style={styles.stopText}>STOP</Text>
        </Pressable>
      </Card>
    </ScrollView>
  );
}

function stateColor(s: SliderState): string {
  switch (s) {
    case 'moving':
      return colors.ok;
    case 'countdown':
      return colors.warn;
    case 'stopping':
      return colors.warn;
    default:
      return colors.text;
  }
}

function ConnectionPill({ connection, name }: { connection: string; name: string | null }) {
  const color = connection === 'connected' ? colors.ok : connection === 'connecting' ? colors.warn : colors.muted;
  const label = connection === 'connected' ? name ?? 'Connected' : connection === 'connecting' ? 'Connecting' : 'Not connected';
  return (
    <View style={[styles.pill, { borderColor: color }]}>
      <View style={[styles.dot, { backgroundColor: color }]} />
      <Text style={[styles.pillText, { color }]} numberOfLines={1}>
        {label}
      </Text>
    </View>
  );
}

function Card({ title, children }: { title: string; children: React.ReactNode }) {
  return (
    <View style={styles.card}>
      <Text style={styles.cardTitle}>{title}</Text>
      {children}
    </View>
  );
}

function Stat({ label, value }: { label: string; value: string }) {
  return (
    <View style={styles.stat}>
      <Text style={styles.small}>{label}</Text>
      <Text style={styles.statValue}>{value}</Text>
    </View>
  );
}

function Button(props: { label: string; onPress: () => void; disabled?: boolean; primary?: boolean }) {
  return (
    <Pressable
      onPress={props.onPress}
      disabled={props.disabled}
      accessibilityRole="button"
      style={({ pressed }) => [
        styles.button,
        props.primary && styles.buttonPrimary,
        props.disabled && styles.disabled,
        pressed && { opacity: 0.8 },
      ]}
    >
      <Text style={styles.buttonText}>{props.label}</Text>
    </Pressable>
  );
}

function NumberField(props: {
  label: string;
  unit: string;
  value: number;
  min: number;
  max: number;
  hint?: string;
  onChange: (v: number) => void;
}) {
  const [text, setText] = useState(String(props.value));
  useEffect(() => setText(String(props.value)), [props.value]);
  const commit = () => {
    const n = parseInt(text.replace(/[^\d-]/g, ''), 10);
    const v = Number.isFinite(n) ? clamp(n, props.min, props.max) : props.value;
    setText(String(v));
    if (v !== props.value) props.onChange(v);
  };
  return (
    <View style={styles.field}>
      <View style={styles.inputRow}>
        <Text style={[styles.label, styles.fieldLabel]}>{props.label}</Text>
        <TextInput
          style={styles.input}
          value={text}
          onChangeText={setText}
          onEndEditing={commit}
          onBlur={commit}
          keyboardType="numbers-and-punctuation"
          returnKeyType="done"
          selectTextOnFocus
          accessibilityLabel={props.label}
        />
        <Text style={styles.unit}>{props.unit}</Text>
      </View>
      {props.hint && <Text style={styles.small}>{props.hint}</Text>}
    </View>
  );
}

const styles = StyleSheet.create({
  safe: { flex: 1, backgroundColor: colors.bg },
  scroll: { flex: 1 },
  content: { padding: 16, paddingBottom: 48, gap: 12 },
  header: { flexDirection: 'row', alignItems: 'center', justifyContent: 'space-between', marginBottom: 4 },
  title: { color: colors.text, fontSize: 24, fontWeight: '700' },
  pill: {
    flexDirection: 'row',
    alignItems: 'center',
    borderWidth: 1,
    borderRadius: 999,
    paddingHorizontal: 10,
    paddingVertical: 4,
    maxWidth: 170,
  },
  dot: { width: 8, height: 8, borderRadius: 4, marginRight: 6 },
  pillText: { fontSize: 13, fontWeight: '600' },
  card: { backgroundColor: colors.card, borderRadius: 14, padding: 14, borderWidth: 1, borderColor: colors.border, gap: 8 },
  cardTitle: { color: colors.muted, fontSize: 13, fontWeight: '700', textTransform: 'uppercase', letterSpacing: 0.6 },
  row: { flexDirection: 'row', alignItems: 'center' },
  rowBetween: { flexDirection: 'row', alignItems: 'center', justifyContent: 'space-between', gap: 8 },
  muted: { color: colors.muted, fontSize: 14 },
  small: { color: colors.muted, fontSize: 12 },
  label: { color: colors.text, fontSize: 15, fontWeight: '600' },
  link: { color: colors.accent, fontSize: 14 },
  segment: {
    flexDirection: 'row',
    backgroundColor: colors.card,
    borderRadius: 12,
    borderWidth: 1,
    borderColor: colors.border,
    padding: 3,
  },
  segmentItem: { flex: 1, minHeight: 40, borderRadius: 9, alignItems: 'center', justifyContent: 'center' },
  segmentItemActive: { backgroundColor: colors.border },
  segmentText: { color: colors.muted, fontSize: 15, fontWeight: '600' },
  segmentTextActive: { color: colors.text },
  errorBox: { backgroundColor: '#3A1D20', borderColor: colors.danger, borderWidth: 1, borderRadius: 12, padding: 12 },
  errorText: { color: '#FFD7D9', fontSize: 14 },
  errorHint: { color: '#C98B8F', fontSize: 11, marginTop: 4 },
  deviceRow: {
    flexDirection: 'row',
    alignItems: 'center',
    paddingVertical: 10,
    borderTopWidth: StyleSheet.hairlineWidth,
    borderTopColor: colors.border,
  },
  deviceName: { color: colors.text, fontSize: 16, fontWeight: '600' },
  stateText: { fontSize: 20, fontWeight: '700' },
  countdown: { color: colors.warn, fontSize: 56, fontWeight: '800', textAlign: 'center' },
  statsRow: { flexDirection: 'row', gap: 8 },
  stat: { flex: 1 },
  statValue: { color: colors.text, fontSize: 18, fontWeight: '600', fontVariant: ['tabular-nums'] },
  progressTrack: { height: 6, borderRadius: 3, backgroundColor: colors.border, overflow: 'hidden' },
  progressFill: { height: 6, backgroundColor: colors.accent },
  field: { gap: 2, marginTop: 4 },
  inputRow: { flexDirection: 'row', alignItems: 'center', gap: 8 },
  fieldLabel: { flex: 1 },
  input: {
    width: 92,
    textAlign: 'right',
    color: colors.text,
    backgroundColor: colors.bg,
    borderWidth: 1,
    borderColor: colors.border,
    borderRadius: 10,
    paddingHorizontal: 10,
    paddingVertical: 8,
    fontSize: 17,
    fontVariant: ['tabular-nums'],
  },
  unit: { color: colors.muted, fontSize: 15, width: 30 },
  speedValue: { color: colors.text, fontSize: 32, fontWeight: '700', fontVariant: ['tabular-nums'] },
  buttonGrid: { flexDirection: 'row', gap: 8 },
  button: {
    flex: 1,
    minHeight: 48,
    borderRadius: 12,
    backgroundColor: colors.border,
    alignItems: 'center',
    justifyContent: 'center',
    paddingHorizontal: 8,
  },
  buttonPrimary: { backgroundColor: colors.accent },
  buttonText: { color: colors.text, fontSize: 15, fontWeight: '600', textAlign: 'center' },
  disabled: { opacity: 0.4 },
  stopButton: {
    marginTop: 4,
    minHeight: 64,
    borderRadius: 14,
    backgroundColor: colors.danger,
    alignItems: 'center',
    justifyContent: 'center',
  },
  stopText: { color: '#fff', fontSize: 22, fontWeight: '800', letterSpacing: 1 },
});
