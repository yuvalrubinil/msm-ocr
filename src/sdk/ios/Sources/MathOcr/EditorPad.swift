import SwiftUI

final class EditorModel: ObservableObject {
    @Published private(set) var state: Editor.State
    private let editor: Editor

    init(latex: String) {
        let editor = Editor(latex: latex)
        self.editor = editor
        state = editor.state
    }

    func press(_ key: String) {
        editor.press(key)
        state = editor.state
    }

    func place(_ caret: Caret) {
        editor.place(caret)
        state = editor.state
    }
}

/// Tap a symbol, then press a key.
struct EditorPad: View {
    @ObservedObject var model: EditorModel
    let height: CGFloat // of the exercise
    let keyHeight: CGFloat
    let labels: ScannerLabels
    let colors: Colors

    private static let keys = [
        ["7", "8", "9", "÷", "delete"],
        ["4", "5", "6", "×", "fraction blank"],
        ["1", "2", "3", "−", "< >"],
        ["0 .", "= ≈", "( )", "+", "left right"],
    ]

    var body: some View {
        VStack(spacing: 8) {
            SumView(sum: model.state.sum, size: 46, color: colors.text, editing: Editing(caret: model.state.caret, colors: colors, place: model.place))
                .padding(16)
                .frame(height: height)
                .background(rounded(22).fill(colors.card))
                .padding(.bottom, 8)
            ForEach(Self.keys, id: \.self) { row in
                HStack(spacing: 8) {
                    ForEach(Array(row.enumerated()), id: \.offset) { column, keys in
                        HStack(spacing: 4) {
                            ForEach(keys.components(separatedBy: " "), id: \.self) { key($0, background: column > 2 ? colors.sign : colors.key) }
                        }
                        .frame(maxWidth: .infinity)
                    }
                }
            }
        }
    }

    private func key(_ key: String, background: Color) -> some View {
        let enabled = !model.state.off.contains(key)
        return Button { model.press(key) } label: {
            face(key)
                .font(.system(size: 25))
                .foregroundColor(colors.text)
                .frame(maxWidth: .infinity)
                .frame(height: keyHeight)
                .background(rounded(14).fill(background))
        }
        .buttonStyle(Press())
        .opacity(enabled ? 1 : 0.35)
        .disabled(!enabled)
        .accessibilityLabel(["delete": labels.delete, "fraction": labels.fraction, "blank": labels.blank, "left": labels.left, "right": labels.right][key] ?? key)
    }

    @ViewBuilder private func face(_ key: String) -> some View {
        switch key {
        case "delete": Image(systemName: "delete.left").font(.system(size: 21))
        case "left": Image(systemName: "chevron.left").font(.system(size: 17, weight: .medium))
        case "right": Image(systemName: "chevron.right").font(.system(size: 17, weight: .medium))
        case "blank": rounded(5).strokeBorder(lineWidth: 1.8).frame(width: 20, height: 20)
        case "fraction":
            VStack(spacing: 3) {
                rounded(3).strokeBorder(lineWidth: 1.8).frame(width: 12, height: 12)
                Rectangle().frame(width: 20, height: 2)
                rounded(3).strokeBorder(lineWidth: 1.8).frame(width: 12, height: 12)
            }
        default: Text(key)
        }
    }
}
