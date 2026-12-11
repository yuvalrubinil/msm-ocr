import SwiftUI

// Small pieces of the scanner's look.

struct Colors {
    let sheet, card, key, sign, text, dim, line, blue, tint: Color

    init(_ scheme: ColorScheme) {
        func rgb(_ hex: UInt, _ opacity: Double = 1) -> Color {
            Color(.sRGB, red: Double(hex >> 16 & 255) / 255, green: Double(hex >> 8 & 255) / 255, blue: Double(hex & 255) / 255, opacity: opacity)
        }
        let dark = scheme == .dark
        sheet = dark ? rgb(0x1C1C1E) : rgb(0xF2F2F7)
        card = dark ? rgb(0x2C2C2E) : .white
        key = dark ? rgb(0x3A3A3C) : .white
        sign = dark ? rgb(0x505054) : rgb(0xE3E3E8)
        text = dark ? .white : .black
        dim = dark ? rgb(0x98989F) : rgb(0x6C6C70)
        line = dark ? rgb(0x545458, 0.6) : rgb(0x3C3C43, 0.18)
        blue = dark ? rgb(0x0A84FF) : rgb(0x007AFF)
        tint = dark ? rgb(0x0A84FF, 0.32) : rgb(0x007AFF, 0.18)
    }
}

/// A button that gives a little under the finger.
struct Press: ButtonStyle {
    var onChange: (Bool) -> Void = { _ in }

    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .contentShape(Rectangle())
            .scaleEffect(configuration.isPressed ? 0.95 : 1)
            .animation(.spring(response: 0.3, dampingFraction: 0.6), value: configuration.isPressed)
            .onChange(of: configuration.isPressed) { onChange($0) }
    }
}

struct BigButton: View {
    let text: String
    let background: Color
    let color: Color
    var enabled = true
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            Text(text)
                .font(.system(size: 18, weight: .semibold))
                .foregroundColor(color)
                .frame(maxWidth: .infinity)
                .frame(height: 54)
                .background(Capsule().fill(background))
        }
        .buttonStyle(Press())
        .opacity(enabled ? 1 : 0.35)
        .disabled(!enabled)
    }
}

func rounded(_ radius: CGFloat) -> RoundedRectangle { RoundedRectangle(cornerRadius: radius, style: .continuous) }
