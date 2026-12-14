import SwiftUI

/// Draws an exercise, as large as fits but no larger than `size`.
public struct MathExercise: View {
    private let sum: Sum
    private let size: CGFloat
    private let color: Color

    /// - Parameter latex: from `ScannedExercise.latex`. Only what this SDK writes can be drawn, not all of LaTeX.
    public init(_ latex: String, size: CGFloat = 40, color: Color = .primary) {
        sum = Sum(latex: latex)
        self.size = size
        self.color = color
    }

    public var body: some View {
        SumView(sum: sum, size: size, color: color)
            .allowsHitTesting(false)
            .accessibilityElement(children: .ignore)
            .accessibilityLabel(sum.spoken)
    }
}

/// What's needed to change it.
struct Editing {
    let caret: Caret
    let colors: Colors
    let place: (Caret) -> Void
}

struct SumView: View {
    let sum: Sum
    let size: CGFloat
    let color: Color
    var editing: Editing?

    var body: some View {
        GeometryReader { space in
            let em: CGFloat = max(1, min(size, space.size.width / CGFloat(sum.width), space.size.height / CGFloat(sum.height)))
            Group {
                if !sum.division.isEmpty {
                    LongDivisionView(sum: sum, em: em, color: color, editing: editing)
                } else {
                    VStack(alignment: sum.vertical ? .trailing : .center, spacing: 0) {
                        ForEach(Array(sum.rows.enumerated()), id: \.offset) { i, row in
                            if let row {
                                FieldView(symbols: row, at: Caret(row: i), vertical: sum.vertical, em: em, color: color, editing: editing)
                            } else {
                                color.frame(height: em * 0.06).padding(.vertical, em * 0.07)
                            }
                        }
                    }
                }
            }
            .fixedSize() // so that a line is only as long as what's over it
            .frame(width: space.size.width, height: space.size.height)
        }
        .environment(\.layoutDirection, .leftToRight) // math is, also in a Hebrew or Arabic app
    }
}

/// The answer over the dividend, and the divisor beside it: 4)84, 4|84 or 84|4, as on the page.
private struct LongDivisionView: View {
    let sum: Sum
    let em: CGFloat
    let color: Color
    let editing: Editing?

    private func field(_ row: Int) -> some View {
        FieldView(symbols: row < sum.rows.count ? sum.rows[row] ?? [] : [], at: Caret(row: row), vertical: true, em: em, color: color, editing: editing)
            .padding(.top, em * 0.12)
    }

    private var dividend: some View {
        let bar = sum.division
        return field(2)
            .padding(.leading, bar == "longdiv" ? em * 0.4 : bar == "left" ? em * 0.2 : 0)
            .padding(.trailing, bar == "right" ? em * 0.2 : 0)
            .overlay(DivisionBar(bar: bar, em: em).stroke(color, lineWidth: em * 0.06))
    }

    var body: some View {
        if sum.division == "right" {
            HStack(alignment: .bottom, spacing: em * 0.15) {
                VStack(alignment: .trailing, spacing: 0) {
                    field(0)
                    dividend
                }
                field(1)
            }
        } else {
            VStack(alignment: .trailing, spacing: 0) {
                field(0)
                HStack(alignment: .bottom, spacing: em * 0.1) {
                    field(1)
                    dividend
                }
            }
        }
    }
}

/// The line over the dividend, and the bar beside it: straight on the left or right, or round as in 4)84.
private struct DivisionBar: Shape {
    let bar: String
    let em: CGFloat

    func path(in r: CGRect) -> Path {
        var p = Path()
        p.move(to: CGPoint(x: r.minX, y: r.minY))
        p.addLine(to: CGPoint(x: r.maxX, y: r.minY))
        switch bar {
        case "right":
            p.move(to: CGPoint(x: r.maxX, y: r.minY))
            p.addLine(to: CGPoint(x: r.maxX, y: r.maxY))
        case "left":
            p.move(to: CGPoint(x: r.minX, y: r.minY))
            p.addLine(to: CGPoint(x: r.minX, y: r.maxY))
        default:
            p.move(to: CGPoint(x: r.minX, y: r.minY))
            p.addQuadCurve(to: CGPoint(x: r.minX, y: r.maxY), control: CGPoint(x: r.minX + em * 0.5, y: r.midY))
        }
        return p
    }
}

/// A row, or the top or bottom of a fraction.
private struct FieldView: View {
    let symbols: [Symbol]
    let at: Caret
    let vertical: Bool
    let em: CGFloat
    let color: Color
    let editing: Editing?

    private var here: Caret? {
        guard let caret = editing?.caret, caret.row == at.row, caret.fraction == at.fraction, caret.bottom == at.bottom else { return nil }
        return caret
    }

    private func caretAt(_ i: Int) -> Bool { here.map { !$0.selected && $0.index == i } ?? false }

    private func place(_ index: Int, selected: Bool) {
        var caret = at
        (caret.index, caret.selected) = (index, selected)
        editing?.place(caret)
    }

    var body: some View {
        HStack(spacing: 0) {
            if symbols.isEmpty && (at.fraction >= 0 || vertical) {
                empty
            } else {
                ForEach(Array(symbols.enumerated()), id: \.offset) { i, symbol in
                    if caretAt(i) { CaretView(em: em, editing: editing) }
                    cell(i, symbol)
                }
                if caretAt(symbols.count) { CaretView(em: em, editing: editing) }
            }
        }
        .frame(minWidth: em * 0.8, minHeight: em * 1.3)
        .contentShape(Rectangle())
        .onTapGesture { place(symbols.count, selected: false) }
    }

    @ViewBuilder private var empty: some View {
        if let colors = editing?.colors {
            rounded(8)
                .strokeBorder(here == nil ? colors.dim : colors.blue, style: StrokeStyle(lineWidth: 1.5, dash: [4, 4]))
                .frame(width: em * 0.75, height: em * 0.95)
                .overlay { if here != nil { CaretView(em: em, editing: editing) } }
        } else {
            BlankView(em: em, color: color)
        }
    }

    private func cell(_ i: Int, _ symbol: Symbol) -> some View {
        let selected = here.map { $0.selected && $0.index == i + 1 } ?? false
        let ink = selected ? editing?.colors.blue ?? color : color
        return Group {
            switch symbol {
            case .blank:
                BlankView(em: em, color: ink)
            case .sign("○"):  // the gap for a < or >
                BlankCircle(em: em, color: ink)
            case .sign(let text):
                let number = text == "." || text.first?.isNumber == true
                Text(text)
                    .font(.system(size: em).monospacedDigit())
                    .foregroundColor(ink)
                    .lineLimit(1)
                    .padding(.horizontal, number ? 0 : text == "(" || text == ")" ? em * 0.06 : em * 0.28)
                    .frame(height: em * 1.3)
            case .fraction(let top, let bottom):
                VStack(spacing: 0) {
                    FieldView(symbols: top, at: Caret(row: at.row, fraction: i), vertical: vertical, em: em, color: ink, editing: editing)
                    ink.frame(height: em * 0.06)
                    FieldView(symbols: bottom, at: Caret(row: at.row, fraction: i, bottom: true), vertical: vertical, em: em, color: ink, editing: editing)
                }
                .fixedSize()
                .padding(.horizontal, em * 0.2)
            }
        }
        .background(rounded(8).fill(selected ? editing?.colors.tint ?? .clear : .clear))
        .contentShape(Rectangle())
        .onTapGesture { place(i + 1, selected: true) }
    }
}

private struct BlankView: View {
    let em: CGFloat
    let color: Color

    var body: some View {
        rounded(em * 0.12)
            .strokeBorder(color, lineWidth: em * 0.05)
            .frame(width: em * 0.75, height: em * 0.75)
            .padding(.horizontal, em * 0.1)
    }
}

private struct BlankCircle: View {
    let em: CGFloat
    let color: Color

    var body: some View {
        Circle()
            .strokeBorder(color, lineWidth: em * 0.05)
            .frame(width: em * 0.8, height: em * 0.8)
            .padding(.horizontal, em * 0.1)
    }
}

/// Blinks, and takes no room.
private struct CaretView: View {
    let em: CGFloat
    let editing: Editing?

    var body: some View {
        TimelineView(.periodic(from: .now, by: 0.5)) { time in
            Capsule()
                .fill(editing?.colors.blue ?? .blue)
                .frame(width: 2.5, height: em)
                .opacity(Int(time.date.timeIntervalSinceReferenceDate * 2) % 2 == 0 ? 1 : 0)
        }
        .frame(width: 0)
        .allowsHitTesting(false)
        .accessibilityHidden(true)
    }
}
