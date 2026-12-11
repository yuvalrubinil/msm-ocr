import NativeMathOcr from './NativeMathOcr';
import type { Labels, MathPage, ScannedExercise } from './types';

export type { Box, Exercise, Labels, MathPage, ScannedExercise } from './types';
export { Latex, type LatexProps } from './Latex';

/**
 * Opens the scanner, and gives what the user scanned. Nothing, if they went back.
 *
 * Rejects with `code` "SCANNER_BUSY" if it's already open, or "NO_ACTIVITY" if the app isn't on the screen.
 *
 * @param options.labels other words for the scanner, such as for another language
 */
export async function scanMath({ labels = {} }: { labels?: Labels } = {}): Promise<ScannedExercise[]> {
  return native().scanMath(labels);
}

/**
 * Reads every exercise in a photo of a worksheet, without the scanner. Nothing leaves the device.
 *
 * Rejects with `code` "PHOTO_UNREADABLE" or "MODEL_FAILED".
 *
 * @param uri a file:// or content:// address, or a path
 */
export async function readMath(uri: string): Promise<MathPage> {
  return JSON.parse(await native().readMath(uri));
}

// Only when it's used, so that the rest of the app runs where msm-ocr doesn't.
function native() {
  if (!NativeMathOcr) throw new Error("msm-ocr isn't in this app. It needs a rebuild, or doesn't support this platform yet");
  return NativeMathOcr;
}
