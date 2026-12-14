# 3. to_json: build the exercises

**In:** named symbols and where they are. **Out:** exercises.

No AI here either: only rules about where symbols are, next to each other. The code is in `src/vision_pipeline/to_json/group.cpp`.

## The rules

It looks for these, in this order. A symbol that was used isn't used again.

1. **Long division:** a line whose end meets a bar going down: at its right end with the divisor right of the bar (`84 | 4`), or at its left end with the divisor left of it (`4 | 84`). On the left the bar can also be round, as in `4 ) 84`, and must be taller than the digits, so that the `1` of a fraction such as `5/12` isn't taken for one. The answer is above the line.
2. **Vertical:** a line with two rows of numbers and a `+ − × ÷` above it. What's under the line is the answer.
   - **Long multiplication:** a `×` by two digits or more, with a second line under the first. The rows between the lines are the partial products, and the row under the second line is the total.
3. **Horizontal:** symbols in a row that make an exercise, such as `17 + 4 = 21`, `? = 23 × 4` or `2 × (4 + 9) =`. After `=` there can be another calculation, and more `=`: `7 × (10 + 3) = 7 × 10 + 7 × 3 = 91`, `6 × 14 = 6 × 10 + 6 × ? = ?`, `7 + 5 = 10 + ?`. A short line with a number above or below is a fraction, and a box joined to the bar under it is a blank numerator; how close the number must be goes by its own height too, so small text elsewhere on the page doesn't matter. A `?`, a box or a line next to `=` or an operator is a blank. So is something the CNN couldn't name, standing where a blank goes: an unusual `?`, or a crossed-out answer. A bracket without a partner, right against a digit, is a 1. A dot touching the top of a digit is part of it, such as the flag of a handwritten 1 that came apart, not a decimal point.
   - **Mixed numbers:** a number just left of a fraction, level with its bar, and 1.15 to 3.2 times as tall as the fraction's digits. Some fonts make it about as tall (0.8 times or more): then it must be right against the bar.
   - **Comparisons:** two sides with `<`, `>` or a gap between them, and no `=`. A round `0`, a `?` or a box alone in the gap, with room on both sides, is the empty circle.
   - **Estimation:** `≈` works like `=`. It also allows rounding, with nothing to calculate: `___ ≈ 0.43`, `7/9 ≈ ___`.
   - **Negative numbers:** a minus at the start, or right after `(`, `=` or an operator, close to the number after it, is its sign.
   - **Powers:** small digits up by the top of a number or a `)`, right after it, are its exponent. Inside a fraction's calculation too.
   - **Remainders:** a number in brackets right after a division's answer: `47 : 5 = 9 (2)`.
   - **Tall brackets:** brackets as tall as the fractions in them are a shape the CNN doesn't know. A tall, thin glyph it couldn't name, beside a fraction bar, is a `(` if the bar is on its right, a `)` if on its left.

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
| 2¾ + 1¼ = | `2\frac{3}{4} + 1\frac{1}{4} =` |
| 3/4 ○ 2/3 | `\frac{3}{4} \bigcirc \frac{2}{3}` |
| 0.45 < 0.5 | `0.45 < 0.5` |
| 608 + 391 ≈ 1000 | `608 + 391 \approx 1000` |
| 7 × (10 + 3) = 7 × 10 + 7 × 3 = 91 | `7 \times ( 10 + 3 ) = 7 \times 10 + 7 \times 3 = 91` |
| −6 − (−5) = ? | `- 6 - ( - 5 ) = \square` |
| 3 × 5² − 21, (3/5)² | `3 \times 5^{2} - 21`, `( \frac{3}{5} )^{2}` |
| 47 : 5 = 9 (2) | `47 \div 5 = 9 \; ( 2 )` |
| 23 + 45, one above the other | `\begin{array}{r} 23 \\ + 45 \\ \hline \end{array}` |
| 47 × 23 with its steps, 141 and 940, and the total | `\begin{array}{r} 47 \\ \times 23 \\ \hline 141 \\ 940 \\ \hline 1081 \end{array}` |
| 84 ÷ 4 = 21 as long division, `4)84` | `\begin{array}{r} 21 \\ 4 \enclose{longdiv}{84} \end{array}` |
| the same with a straight bar, `4\|84` | `\begin{array}{r} 21 \\ 4 \enclose{left,top}{84} \end{array}` |
| the divisor on the right, `84\|4` | `\begin{array}{rl} 21 & \\ \enclose{top,right}{84} & 4 \end{array}` |

`\square` is a blank: a missing number. `\bigcirc` is a missing `<`, `>` or `=`. Long division is written as MathJax writes it, with its `enclose` extension, its bar as it's drawn on the page; without an answer, there's no row for it. The app's user never sees LaTeX: the SDK draws it as math.

## Try it

```sh
build/read_math photo.jpg   # from the root of the repo
```

Next: [SDK](sdk.md)
