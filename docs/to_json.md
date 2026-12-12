# 3. to_json: build the exercises

**In:** named symbols and where they are. **Out:** exercises.

No AI here either: only rules about where symbols are, next to each other. The code is in `src/vision_pipeline/to_json/group.cpp`.

## The rules

It looks for these, in this order. A symbol that was used isn't used again.

1. **Long division:** a line whose right end meets a vertical bar.
2. **Vertical:** a line with two rows of numbers and a `+ − × ÷` above it. What's under the line is the answer.
3. **Horizontal:** symbols in a row that make an exercise, such as `17 + 4 = 21`, `? = 23 × 4` or `2 × (4 + 9) =`. A short line with a number above or below is a fraction. A `?`, a box or a line next to `=` or an operator is a blank. A bracket without a partner, right against a digit, is a 1.

Whatever is left is dropped: words, page numbers, labels such as `3.`

## The result

```json
{"exercises": [
  {"latex": "17 + 4 = 21", "box": [287, 776, 280, 43], "confidence": 0.92}
]}
```

| | |
|---|---|
| `latex` | The exercise, as written |
| `box` | Where it is: x, y, width, height, in pixels of the photo |
| `confidence` | How sure we are of its least certain symbol, 0 to 1 |

LaTeX is a standard way to write math as text:

| On the page | `latex` |
|---|---|
| 6 × ? = 42 | `6 \times \square = 42` |
| 2 × (4 + 9) = | `2 \times ( 4 + 9 ) =` |
| 12/36 = ?/3, as fractions | `\frac{12}{36} = \frac{\square}{3}` |
| 23 + 45, one above the other | `\begin{array}{r} 23 \\ + 45 \\ \hline \end{array}` |

`\square` is a blank. The app's user never sees LaTeX: the SDK draws it as math.

## Try it

```sh
build/read_math photo.jpg   # from the root of the repo
```

Next: [SDK](sdk.md)
