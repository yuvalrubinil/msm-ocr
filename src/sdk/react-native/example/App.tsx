import { useState } from 'react';
import { Pressable, ScrollView, StatusBar, StyleSheet, Text, View } from 'react-native';
import { Latex, scanMath, type ScannedExercise } from 'msm-ocr';

/** Opens the scanner, and shows what it returned. */
export default function App() {
  const [exercises, setExercises] = useState<ScannedExercise[]>([]);

  async function scan() {
    try {
      const scanned = await scanMath();
      console.log(`MATHOCR ${JSON.stringify(scanned)}`);
      if (scanned.length > 0) setExercises(scanned);
    } catch (e) {
      console.log(`MATHOCR ${e}`);
    }
  }

  return (
    <View style={styles.app}>
      <StatusBar barStyle="dark-content" />
      <Text style={styles.title}>Exercises</Text>
      <ScrollView style={styles.list} contentContainerStyle={styles.cards}>
        {exercises.map(({ latex }, i) => (
          <View key={i} style={styles.card}>
            <Latex latex={latex} size={34} style={styles.latex} />
          </View>
        ))}
      </ScrollView>
      <Pressable style={({ pressed }) => [styles.button, pressed && styles.pressed]} onPress={scan}>
        <Text style={styles.buttonText}>Scan</Text>
      </Pressable>
    </View>
  );
}

const styles = StyleSheet.create({
  app: { flex: 1, backgroundColor: '#F2F2F7', paddingHorizontal: 20, paddingTop: 70, paddingBottom: 60, gap: 16 },
  title: { fontSize: 34, fontWeight: '700', color: 'black' },
  list: { flex: 1 },
  cards: { gap: 12 },
  card: { height: 140, padding: 14, borderRadius: 26, backgroundColor: 'white' },
  latex: { flex: 1 },
  button: { height: 54, borderRadius: 27, alignItems: 'center', justifyContent: 'center', backgroundColor: '#007AFF' },
  pressed: { opacity: 0.7 },
  buttonText: { color: 'white', fontSize: 18, fontWeight: '600' },
});
