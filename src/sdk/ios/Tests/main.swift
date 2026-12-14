// Tests of Core.swift, which needs no iPhone: Tests/run.sh
import Foundation
import MathOcrCore

var failures = 0
func same<T: Equatable>(_ name: String, _ got: T, _ want: T) {
    if got == want { return }
    failures += 1
    print("FAILED: \(name)\n  want \(want)\n  got  \(got)")
}

// The editor, as the keyboard uses it
let editor = Editor(latex: "1 +")
editor.press("fraction")
editor.press("2")
same("fraction", editor.state.latex, "1 + \\frac{2}{\\square}")
same("caret", editor.state.caret, Caret(row: 0, fraction: 2, bottom: false, index: 1))
same("off", editor.state.off, ["+", "−", "×", "÷", "=", "≈", "<", ">", "(", ")", "fraction"])
same("rows", editor.state.sum.rows, [[.sign("1"), .sign("+"), .fraction(top: [.sign("2")], bottom: [])]])
editor.place(Caret(row: 0, index: 1, selected: true))
editor.press("7")
same("replace", editor.state.latex, "7 + \\frac{2}{\\square}")
for _ in 0..<20 { editor.press("right") }
for _ in 0..<20 { editor.press("delete") }
same("empty", editor.state.latex, "")

let vertical = Sum(latex: "\\begin{array}{r} 23 \\\\ + 45 \\\\ \\hline 68 \\end{array}")
same("line", vertical.rows, [[.sign("2"), .sign("3")], [.sign("+"), .sign("4"), .sign("5")], nil, [.sign("6"), .sign("8")]])
same("spoken", vertical.spoken, "23 + 45 = 68")
same("bad LaTeX", Sum(latex: "\\frac{").rows.count, 1)

let division = Sum(latex: "\\begin{array}{r} 21 \\\\ 4 \\enclose{longdiv}{84} \\end{array}")
same("long division", division.division, "longdiv")
same("its rows", division.rows, [[.sign("2"), .sign("1")], [.sign("4")], [.sign("8"), .sign("4")]])
let dividing = Editor(latex: "\\begin{array}{rl} \\enclose{top,right}{84} & 4 \\end{array}")
dividing.press("2")
same("long division, typed", dividing.state.latex, "\\begin{array}{rl} 2 & \\\\ \\enclose{top,right}{84} & 4 \\end{array}")

// What part of the picture is on the screen
let tall = visible(width: 1080, height: 1920, viewWidth: 390, viewHeight: 844)
same("tall screen", [tall.x, tall.y, tall.width, tall.height], [96, 0, 887, 1920])
let wide = visible(width: 1080, height: 1920, viewWidth: 1000, viewHeight: 1000)
same("square screen", [wide.x, wide.y, wide.width, wide.height], [0, 420, 1080, 1080])

// The camera: a picture (width and height, then its pixels), inside a larger one
let file = [UInt8](try! Data(contentsOf: URL(fileURLWithPath: CommandLine.arguments[1])))
let (w, h) = (Int(file[0]) << 8 | Int(file[1]), Int(file[2]) << 8 | Int(file[3]))
let focus = Focus()
var seen: Seen?
var json: String?
file.withUnsafeBufferPointer { all in
    let picture = mathocr_picture(bgra: all.baseAddress! + 4, width: Int32(w), height: Int32(h), stride: Int32(w * 4))
    for _ in 0..<2 { Worker.shared.sync { seen = focus.look(picture, maxPieces: 500) } }
    Worker.shared.sync { json = Engine.read(picture) }
    same("seen", seen?.latex, "17 + 4 = 21")
    same("not tapped", seen?.tapped, false)
    let tapped = focus.tap(x: seen!.x, y: seen!.y)
    same("tapped", tapped?.tapped, true)
    same("read", json?.contains("17 + 4 = 21"), true)
    // only part of it
    let part = mathocr_picture(bgra: all.baseAddress! + 4 + h / 2 * w * 4, width: Int32(w), height: Int32(h / 2), stride: Int32(w * 4))
    Worker.shared.sync { json = Engine.read(part) }
    same("cropped", json?.contains("latex"), false)
}
print(failures == 0 ? "all passed" : "\(failures) failed")
exit(failures == 0 ? 0 : 1)
