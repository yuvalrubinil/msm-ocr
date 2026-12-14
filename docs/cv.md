# 1. cv: find the symbols

**In:** a photo. **Out:** pieces of ink, usually one symbol each.

No AI here, only classic image processing (OpenCV). The code is in `src/vision_pipeline/cv/`.

## Clean the photo (`clean.cpp`)

1. Resize it, so that its long side is 1600 pixels.
2. Compare every pixel to the paper around it. This removes shadows.
3. Keep only what's dark enough to be ink. Notebook lines, stains and ink from the other side of the page are too pale.

The result is a black and white picture of only the ink.

## Cut it into pieces (`find.cpp`)

1. **Find:** ink that touches is one piece.
2. **Fix:** cut long lines loose from digits, separate blurry neighbors, join broken strokes. Keep what's a little too pale to be ink but clearly meant: a thin answer line after `=`, the tiny dots of a `:` or `÷` in small print, and gray digits under a line, such as the steps of a long multiplication.
3. **Recognize the easy ones by shape:** `−`, `=`, `÷`, `:`, dots, commas and long lines. The CNN never sees these.
   Two wavy strokes, one above the other, aren't `=` but `≈`: they stay one glyph, for the CNN. A stroke is wavy if it strays from a smooth curve by more than 1.5% of its width.
4. **Throw away** specks, frames and drawings. A small printed box (□) isn't a frame: it stays one glyph.

Everything else is called a *glyph*. It's scaled to a 32×32 image and goes to the [CNN](cnn.md).

Sizes are compared to the page's typical digit height, so it works from near and far.

## See it

```sh
build/find_symbols --out boxes photo.jpg   # saves the photo with a box around every symbol
```

Next: [cnn](cnn.md)
