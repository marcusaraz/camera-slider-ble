import { useState } from 'react';
import { LayoutChangeEvent, StyleSheet, View } from 'react-native';
import Svg, { Circle, G, Line, Rect, Text as SvgText } from 'react-native-svg';
import { colors } from './theme';

interface Props {
  railLength: number;
  positionMm: number;
  tracking: boolean;
  objectDistance: number;
  objectPosition: number;
  angleDeg: number | null; // reported by the slider, null = not known
}

const HEIGHT = 190;
const PAD = 22;

// Top view: rail on top, object below it. Uniform scale so angles look right.
export function RailView(p: Props) {
  const [width, setWidth] = useState(320);
  const onLayout = (e: LayoutChangeEvent) => setWidth(e.nativeEvent.layout.width);

  const minX = Math.min(0, p.tracking ? p.objectPosition : 0);
  const maxX = Math.max(p.railLength, p.tracking ? p.objectPosition : 0);
  const spanX = Math.max(1, maxX - minX);
  const railY = 36;
  const usableH = HEIGHT - railY - PAD;
  const scale = Math.min((width - 2 * PAD) / spanX, p.tracking ? usableH / Math.max(1, p.objectDistance) : Infinity);
  const offsetX = PAD + ((width - 2 * PAD) - spanX * scale) / 2;
  const sx = (mm: number) => offsetX + (mm - minX) * scale;

  const pos = Math.max(0, Math.min(p.railLength, p.positionMm));
  const cx = sx(pos);
  const ox = sx(p.objectPosition);
  const oy = railY + p.objectDistance * scale;

  // Camera direction: firmware angle = atan2(objectPosition - position, objectDistance)
  const angle = p.tracking
    ? ((p.angleDeg ?? (Math.atan2(p.objectPosition - pos, p.objectDistance) * 180) / Math.PI) * Math.PI) / 180
    : 0;
  const rayLen = 70;

  return (
    <View onLayout={onLayout} style={styles.box}>
      <Svg width={width} height={HEIGHT}>
        {/* rail */}
        <Line x1={sx(0)} y1={railY} x2={sx(p.railLength)} y2={railY} stroke={colors.rail} strokeWidth={6} strokeLinecap="round" />
        <Rect x={sx(0) - 9} y={railY - 14} width={14} height={28} rx={3} fill={colors.muted} />
        <SvgText x={sx(0) - 2} y={railY - 20} fill={colors.muted} fontSize={11} textAnchor="middle">
          Motor
        </SvgText>
        <SvgText x={sx(p.railLength)} y={railY - 20} fill={colors.muted} fontSize={11} textAnchor="end">
          {p.railLength} mm
        </SvgText>

        {p.tracking && (
          <G>
            <Line x1={cx} y1={railY} x2={ox} y2={oy} stroke={colors.muted} strokeWidth={1} strokeDasharray="4 4" />
            <Line x1={ox} y1={railY} x2={ox} y2={oy} stroke={colors.border} strokeWidth={1} strokeDasharray="2 4" />
            <Circle cx={ox} cy={oy} r={9} fill={colors.warn} />
            <SvgText x={ox} y={oy + 24} fill={colors.text} fontSize={11} textAnchor="middle">
              Object
            </SvgText>
          </G>
        )}

        {/* camera direction */}
        <Line
          x1={cx}
          y1={railY}
          x2={cx + Math.sin(angle) * rayLen}
          y2={railY + Math.cos(angle) * rayLen}
          stroke={colors.accent}
          strokeWidth={3}
          strokeLinecap="round"
        />
        {/* carriage */}
        <Rect x={cx - 14} y={railY - 10} width={28} height={20} rx={5} fill={colors.accent} />
      </Svg>
    </View>
  );
}

const styles = StyleSheet.create({
  box: { width: '100%', height: HEIGHT },
});
