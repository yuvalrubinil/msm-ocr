import { useState } from 'react';
import { StyleSheet, Text, View, type ColorValue, type StyleProp, type ViewStyle } from 'react-native';
import { GAP, LINE, measure, parseLatex, spoken, type Division, type Node } from './math';

export interface LatexProps {
  /** From `Exercise.latex`. Only what this SDK writes can be drawn, not all of LaTeX. */
  latex: string;
  /** The largest font size. It's drawn smaller if it doesn't fit. Default 40. */
  size?: number;
  color?: ColorValue;
  /** Needs a size of its own, such as `flex: 1`: the exercise is drawn in the middle of it. */
  style?: StyleProp<ViewStyle>;
}

/** Draws an exercise. */
export function Latex({ latex, size = 40, color = 'black', style }: LatexProps) {
  const [space, setSpace] = useState({ width: 0, height: 0 });
  const math = parseLatex(latex);
  const needs = measure(math);
  const fit = Math.min(size, space.width / (needs.width || 1), space.height / (needs.height || 1));
  return (
    <View style={[styles.space, style]} accessible accessibilityLabel={spoken(math)} onLayout={({ nativeEvent: { layout } }) => setSpace({ width: layout.width, height: layout.height })}>
      {fit > 0 && math.division && <LongDivision bar={math.division} rows={math.rows as Node[][]} size={fit} color={color} />}
      {fit > 0 && !math.division && (
        <View style={math.vertical ? styles.column : null}>
          {math.rows.map((r, i) =>
            r === 'line' ? (
              <View key={i} style={[styles.line, { height: fit * 0.06, marginVertical: fit * 0.07, backgroundColor: color }]} />
            ) : (
              <Row key={i} nodes={r} size={fit} color={color} />
            ),
          )}
        </View>
      )}
    </View>
  );
}

/** The answer over the dividend, and the divisor beside it: 4)84, 4|84 or 84|4, as on the page. */
function LongDivision({ bar, rows: [answer, divisor, dividend], size, color }: { bar: Division; rows: Node[][]; size: number; color: ColorValue }) {
  const pen = size * 0.06;
  const field = (nodes: Node[]) => (
    <View style={{ paddingTop: size * 0.12, minHeight: size * LINE }}>
      <Row nodes={nodes} size={size} color={color} />
    </View>
  );
  // The line over the dividend, and the bar beside it: straight on the left or right, or round.
  const under = (
    <View
      style={{
        borderColor: color,
        borderTopWidth: pen,
        borderLeftWidth: bar === 'left' ? pen : 0,
        borderRightWidth: bar === 'right' ? pen : 0,
        paddingLeft: bar === 'longdiv' ? size * 0.4 : bar === 'left' ? size * 0.2 : 0,
        paddingRight: bar === 'right' ? size * 0.2 : 0,
      }}>
      {bar === 'longdiv' && (
        <View
          style={{ position: 'absolute', left: -size * 0.1, top: -pen, bottom: 0, width: size * 0.35, borderColor: color, borderRightWidth: pen, borderTopRightRadius: size, borderBottomRightRadius: size }}
        />
      )}
      {field(dividend)}
    </View>
  );
  if (bar === 'right')
    return (
      <View style={styles.bottoms}>
        <View style={styles.column}>
          {field(answer)}
          {under}
        </View>
        <View style={{ marginLeft: size * 0.15 }}>{field(divisor)}</View>
      </View>
    );
  return (
    <View style={styles.column}>
      {field(answer)}
      <View style={styles.bottoms}>
        <View style={{ marginRight: size * 0.1 }}>{field(divisor)}</View>
        {under}
      </View>
    </View>
  );
}

function Row({ nodes, size, color }: { nodes: Node[]; size: number; color: ColorValue }) {
  return (
    <View style={[styles.row, { gap: size * GAP }]}>
      {nodes.map((n, i) => {
        if (n.type === 'text')
          return (
            <Text key={i} allowFontScaling={false} numberOfLines={1} style={[styles.text, { fontSize: size, lineHeight: size * LINE, color }]}>
              {n.text}
            </Text>
          );
        if (n.type === 'square' || n.type === 'circle')
          return (
            <View
              key={i}
              style={{ width: size * 0.8, height: size * 0.8, margin: size * 0.1, borderWidth: size * 0.05, borderColor: color, borderRadius: n.type === 'circle' ? size * 0.4 : 0 }}
            />
          );
        return (
          <View key={i} style={styles.fraction}>
            <Row nodes={n.top} size={size} color={color} />
            <View style={[styles.line, { height: size * 0.06, backgroundColor: color }]} />
            <Row nodes={n.bottom} size={size} color={color} />
          </View>
        );
      })}
    </View>
  );
}

const styles = StyleSheet.create({
  // Math is left to right, also in a Hebrew or Arabic app.
  space: { direction: 'ltr', alignItems: 'center', justifyContent: 'center', overflow: 'hidden' },
  column: { alignItems: 'flex-end' },
  bottoms: { flexDirection: 'row', alignItems: 'flex-end' },
  row: { flexDirection: 'row', alignItems: 'center', justifyContent: 'center' },
  fraction: { alignItems: 'center' },
  line: { alignSelf: 'stretch' },
  text: { includeFontPadding: false, fontVariant: ['tabular-nums'], writingDirection: 'ltr' },
});
