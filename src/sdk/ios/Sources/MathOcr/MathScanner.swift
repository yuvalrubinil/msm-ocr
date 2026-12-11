import AVFoundation
import SwiftUI
import UIKit

/// The scanner: a whole screen.
///
///     .fullScreenCover(isPresented: $scanning) {
///         MathScanner { exercises in }
///     }
///
/// It closes itself. The app's Info.plist needs NSCameraUsageDescription.
public struct MathScanner: View {
    private let labels: ScannerLabels
    private let dismisses: Bool
    private let onResult: ([ScannedExercise]) -> Void
    private let onCancel: (() -> Void)?

    /// - Parameters:
    ///   - onResult: the user confirmed: everything they scanned, in order
    ///   - onCancel: the user closed it
    public init(labels: ScannerLabels = ScannerLabels(), onResult: @escaping ([ScannedExercise]) -> Void, onCancel: (() -> Void)? = nil) {
        self.init(labels: labels, dismisses: true, onResult: onResult, onCancel: onCancel)
    }

    init(labels: ScannerLabels, dismisses: Bool, onResult: @escaping ([ScannedExercise]) -> Void, onCancel: (() -> Void)?) {
        self.labels = labels
        self.dismisses = dismisses
        self.onResult = onResult
        self.onCancel = onCancel
    }

    private struct Fixing: Equatable {
        let latex: String
        let id: UUID? // nil for a new one
    }

    @Environment(\.dismiss) private var dismiss
    @Environment(\.colorScheme) private var scheme
    @State private var list: [Scanned] = []
    @State private var reviewing = false
    @State private var fixing: Fixing?

    public var body: some View {
        ZStack {
            if reviewing {
                Review(
                    list: list, labels: labels, colors: Colors(scheme),
                    onEdit: { fix($0.latex, $0.id) },
                    onRemove: remove,
                    onMore: { reviewing = false },
                    onConfirm: {
                        onResult(list.map { ScannedExercise(latex: $0.latex, edited: $0.edited) })
                        close()
                    })
            } else {
                Viewfinder(
                    labels: labels, colors: Colors(scheme), paused: fixing != nil,
                    onPick: { fix($0, nil) },
                    onClose: {
                        // Back to the list, if there is one: nothing scanned gets lost by accident.
                        if !list.isEmpty { return reviewing = true }
                        onCancel?()
                        close()
                    })
            }
            if fixing != nil {
                Color.black.opacity(0.45)
                    .ignoresSafeArea()
                    .onTapGesture { stopFixing() }
                    .transition(.opacity)
                    .zIndex(1)
                    .accessibilityHidden(true)
            }
            if let fixing {
                FixSheet(latex: fixing.latex, labels: labels, colors: Colors(scheme), onCancel: stopFixing) { done($0, fixing) }
                    .transition(.move(edge: .bottom))
                    .zIndex(2)
            }
        }
        .environment(\.layoutDirection, .leftToRight)
        .statusBar(hidden: !reviewing)
    }

    private func close() {
        if dismisses { dismiss() }
    }

    private func fix(_ latex: String, _ id: UUID?) {
        withAnimation(.spring(response: 0.4, dampingFraction: 0.85)) { fixing = Fixing(latex: latex, id: id) }
    }

    private func stopFixing() {
        withAnimation(.easeIn(duration: 0.22)) { fixing = nil }
    }

    private func done(_ latex: String, _ before: Fixing) {
        let edited = latex != before.latex
        if let i = list.firstIndex(where: { $0.id == before.id }) {
            list[i] = Scanned(id: list[i].id, latex: latex, edited: list[i].edited || edited)
        } else {
            list.append(Scanned(id: UUID(), latex: latex, edited: edited))
        }
        reviewing = true
        stopFixing()
    }

    private func remove(_ gone: Scanned) {
        withAnimation { list.removeAll { $0.id == gone.id } }
        if list.isEmpty { reviewing = false }
    }
}

private struct Scanned: Identifiable, Equatable {
    let id: UUID
    let latex: String
    let edited: Bool
}

// MARK: - The camera

private struct Viewfinder: View {
    let labels: ScannerLabels
    let colors: Colors
    let paused: Bool
    let onPick: (String) -> Void
    let onClose: () -> Void

    private enum Camera { case asking, on, denied, failed }

    @State private var camera = Camera.asking
    @State private var seen: Seen?
    @State private var shown: Seen? // in the box. Under the finger it mustn't change
    @State private var pressed = false

    var body: some View {
        ZStack {
            Color.black.ignoresSafeArea()
            if camera == .on {
                ZStack {
                    CameraView(paused: paused, onSeen: { seen = $0 }, onFail: { camera = .failed })
                    if let seen { Outline(seen: seen).transition(.opacity) }
                }
                .ignoresSafeArea()
                .animation(.spring(response: 0.3, dampingFraction: 0.8), value: seen)
            }
            VStack {
                HStack {
                    Button(action: onClose) {
                        Image(systemName: "xmark")
                            .font(.system(size: 16, weight: .semibold))
                            .foregroundColor(.white)
                            .frame(width: 44, height: 44)
                            .background(Circle().fill(Color(white: 0.12, opacity: 0.6)))
                            .overlay(Circle().strokeBorder(Color.white.opacity(0.3), lineWidth: 0.5))
                    }
                    .buttonStyle(Press())
                    .accessibilityLabel(labels.close)
                    Spacer()
                }
                Spacer()
                if let shown, camera == .on {
                    preview(shown.latex).transition(.move(edge: .bottom).combined(with: .opacity))
                } else {
                    hint
                }
            }
            .padding(.horizontal, 16)
            .padding(.top, 12)
            .padding(.bottom, 20)
            .animation(.spring(response: 0.4, dampingFraction: 0.75), value: shown == nil)
        }
        .task { await ask() }
        .onChange(of: seen) { if !pressed { shown = $0 } }
        .onChange(of: pressed) { if !$0 { shown = seen } }
    }

    private func ask() async {
        // Without this, iOS closes the app.
        guard Bundle.main.object(forInfoDictionaryKey: "NSCameraUsageDescription") != nil else {
            print("MathOcr: the app's Info.plist needs NSCameraUsageDescription")
            camera = .failed
            return
        }
        #if targetEnvironment(simulator)
        if ProcessInfo.processInfo.environment["MATHOCR_TEST_IMAGE"] != nil { return camera = .on }
        #endif
        camera = await AVCaptureDevice.requestAccess(for: .video) ? .on : .denied
    }

    @ViewBuilder private var hint: some View {
        let text = Text(camera == .denied ? labels.noCamera : camera == .failed ? labels.failed : labels.aim)
            .font(.system(size: 16, weight: .medium))
            .foregroundColor(.white)
            .padding(.horizontal, 20)
            .padding(.vertical, 12)
            .background(Capsule().fill(Color(white: 0.12, opacity: 0.7)))
        if camera == .denied {
            Button { UIApplication.shared.open(URL(string: UIApplication.openSettingsURLString)!) } label: { text }.buttonStyle(Press())
        } else {
            text
        }
    }

    /// The exercise, in a box that floats over the camera.
    private func preview(_ latex: String) -> some View {
        Button { onPick(latex) } label: {
            MathExercise(latex, size: 34, color: colors.text)
                .padding(.horizontal, 60)
                .padding(.vertical, 16)
                .frame(maxWidth: 560)
                .frame(height: 148)
                .background(rounded(32).fill(colors.card).shadow(color: .black.opacity(0.3), radius: 16, y: 6))
                .overlay(alignment: .trailing) {
                    Image(systemName: "chevron.right")
                        .font(.system(size: 16, weight: .semibold))
                        .foregroundColor(.white)
                        .frame(width: 36, height: 36)
                        .background(Circle().fill(colors.blue))
                        .padding(.trailing, 16)
                }
        }
        .buttonStyle(Press { pressed = $0 })
        .accessibilityIdentifier("preview")
    }
}

/// Glides from where the exercise was to where it is.
private struct Outline: View {
    let seen: Seen

    var body: some View {
        GeometryReader { space in
            let color: Color = seen.tapped ? Color(.sRGB, red: 1, green: 0.84, blue: 0.04) : .white
            let (w, h) = (space.size.width, space.size.height)
            rounded(14)
                .fill(color.opacity(0.09))
                .overlay(rounded(14).strokeBorder(color, lineWidth: 2.5))
                .frame(width: CGFloat(seen.width) * w + 20, height: CGFloat(seen.height) * h + 20)
                .position(x: CGFloat(seen.x + seen.width / 2) * w, y: CGFloat(seen.y + seen.height / 2) * h)
        }
        .allowsHitTesting(false)
        .accessibilityHidden(true)
    }
}

// MARK: - Fixing one

private struct FixSheet: View {
    let labels: ScannerLabels
    let colors: Colors
    let onCancel: () -> Void
    let onDone: (String) -> Void
    @StateObject private var model: EditorModel
    @State private var contentHeight: CGFloat = 0
    @State private var drag: CGFloat = 0

    init(latex: String, labels: ScannerLabels, colors: Colors, onCancel: @escaping () -> Void, onDone: @escaping (String) -> Void) {
        self.labels = labels
        self.colors = colors
        self.onCancel = onCancel
        self.onDone = onDone
        _model = StateObject(wrappedValue: EditorModel(latex: latex))
    }

    var body: some View {
        GeometryReader { space in
            VStack(spacing: 0) {
                Spacer(minLength: 0)
                // It only scrolls if there's no room, such as on a phone that's held sideways.
                ScrollView {
                    content(space.size.height)
                        .background(GeometryReader { Color.clear.preference(key: Height.self, value: $0.size.height) })
                }
                .frame(height: contentHeight == 0 ? nil : min(contentHeight, space.size.height))
                .frame(maxWidth: 560)
                // Reaches below the screen, so that nothing shows under it when it bounces.
                .background(rounded(34).fill(colors.sheet).padding(.bottom, -120))
                .offset(y: max(0, drag))
            }
            .frame(maxWidth: .infinity)
        }
        .onPreferenceChange(Height.self) { contentHeight = $0 }
        .accessibilityAddTraits(.isModal)
    }

    private struct Height: PreferenceKey {
        static var defaultValue: CGFloat { 0 }
        static func reduce(value: inout CGFloat, nextValue: () -> CGFloat) { value = max(value, nextValue()) }
    }

    private func content(_ room: CGFloat) -> some View {
        VStack(spacing: 0) {
            VStack(spacing: 0) {
                Capsule().fill(colors.line).frame(width: 38, height: 5)
                Text(labels.title).font(.system(size: 20, weight: .bold)).foregroundColor(colors.text).padding(.top, 14)
                Text(labels.help).font(.system(size: 15)).foregroundColor(colors.dim).padding(.top, 3)
            }
            .frame(maxWidth: .infinity)
            .padding(.bottom, 16)
            .contentShape(Rectangle())
            .gesture(
                DragGesture(coordinateSpace: .global)
                    .onChanged { drag = $0.translation.height }
                    .onEnded { _ in
                        if drag > 100 { onCancel() } else { withAnimation(.spring()) { drag = 0 } }
                    })
            EditorPad(
                model: model, height: min(190, max(120, room * 0.22)), keyHeight: min(54, max(38, room / 16)),
                labels: labels, colors: colors)
            BigButton(text: labels.done, background: colors.blue, color: .white, enabled: !model.state.latex.isEmpty) { onDone(model.state.latex) }
                .padding(.top, 18)
            Button(action: onCancel) {
                Text(labels.cancel).font(.system(size: 17)).foregroundColor(colors.blue).frame(maxWidth: .infinity).frame(height: 48)
            }
            .buttonStyle(Press())
        }
        .padding(.horizontal, 16)
        .padding(.top, 8)
        .padding(.bottom, 8)
    }
}

// MARK: - Everything scanned so far

private struct Review: View {
    let list: [Scanned]
    let labels: ScannerLabels
    let colors: Colors
    let onEdit: (Scanned) -> Void
    let onRemove: (Scanned) -> Void
    let onMore: () -> Void
    let onConfirm: () -> Void

    var body: some View {
        VStack(spacing: 0) {
            HStack {
                Text(labels.list).font(.system(size: 34, weight: .bold)).foregroundColor(colors.text)
                Spacer()
                Text("\(list.count)")
                    .font(.system(size: 17, weight: .semibold))
                    .foregroundColor(colors.dim)
                    .padding(.horizontal, 10)
                    .frame(minWidth: 34, minHeight: 34)
                    .background(Capsule().fill(colors.sign))
            }
            .padding(.horizontal, 20)
            .padding(.top, 20)
            .padding(.bottom, 12)
            ScrollViewReader { scroll in
                ScrollView {
                    VStack(spacing: 12) {
                        ForEach(list) { card($0).id($0.id) }
                    }
                    .padding(.horizontal, 20)
                    .padding(.top, 4)
                    .padding(.bottom, 20)
                }
                .onAppear { scroll.scrollTo(list.last?.id, anchor: .bottom) }
            }
            colors.line.frame(height: 0.5)
            HStack(spacing: 12) {
                BigButton(text: labels.more, background: colors.tint, color: colors.blue, action: onMore)
                BigButton(text: labels.confirm, background: colors.blue, color: .white, action: onConfirm)
            }
            .padding(.horizontal, 20)
            .padding(.vertical, 14)
        }
        .background(colors.sheet.ignoresSafeArea())
    }

    private func card(_ one: Scanned) -> some View {
        ZStack(alignment: .topTrailing) {
            Button { onEdit(one) } label: {
                MathExercise(one.latex, size: 34, color: colors.text)
                    .padding(.horizontal, 52)
                    .padding(.vertical, 14)
                    .frame(maxWidth: .infinity)
                    .frame(height: 140)
                    .background(rounded(26).fill(colors.card))
            }
            .buttonStyle(Press())
            Button { onRemove(one) } label: {
                Image(systemName: "xmark")
                    .font(.system(size: 12, weight: .bold))
                    .foregroundColor(colors.dim)
                    .frame(width: 28, height: 28)
                    .background(Circle().fill(colors.sign))
                    .padding(12)
            }
            .buttonStyle(Press())
            .accessibilityLabel(labels.remove)
        }
    }
}
