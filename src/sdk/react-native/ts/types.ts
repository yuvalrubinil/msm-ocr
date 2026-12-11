/** x, y, width, height, in pixels of the upright photo. */
export type Box = [number, number, number, number];

export interface Exercise {
  /** As written: "\\frac{12}{36} = \\frac{\\square}{3}". "\\square" is a blank. */
  latex: string;
  box: Box;
  /** That of the least certain symbol, 0 to 1. */
  confidence: number;
}

export interface MathPage {
  /** Size of the upright photo. */
  width: number;
  height: number;
  exercises: Exercise[];
}

/** One exercise that the user scanned. */
export interface ScannedExercise {
  /** As in `Exercise`. `<Latex>` draws it. */
  latex: string;
  /** Did the user change what the camera read? */
  edited: boolean;
}

/** The words in the scanner. */
export type Labels = Partial<
  Record<
    | 'aim' | 'noCamera' | 'failed' // on the camera
    | 'title' | 'help' | 'done' | 'cancel' // fixing an exercise
    | 'list' | 'more' | 'confirm' // what was scanned so far
    | 'close' | 'remove' | 'delete' | 'fraction' | 'blank' | 'left' | 'right', // for screen readers
    string
  >
>;
