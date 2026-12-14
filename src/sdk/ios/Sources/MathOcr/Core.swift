import Foundation
import MathOcrCore

// The C++; see Core/mathocr_core.h.

private func take(_ text: UnsafeMutablePointer<CChar>?) -> String? {
    guard let text else { return nil }
    defer { mathocr_free(text) }
    return String(cString: text)
}

/// Runs the engine, always on the same thread, which never ends: the C++ libraries use OpenMP, which on Android crashed
/// when its last thread ended and another started.
final class Worker: @unchecked Sendable {
    static let shared = Worker()

    private let waiting = DispatchSemaphore(value: 0)
    private let lock = NSLock()
    private var jobs: [() -> Void] = []

    private init() {
        let thread = Thread { [self] in
            while true {
                waiting.wait()
                lock.lock()
                let job = jobs.removeFirst()
                lock.unlock()
                #if canImport(ObjectiveC)
                autoreleasepool(invoking: job)
                #else
                job()
                #endif
            }
        }
        thread.name = "mathocr"
        thread.stackSize = 4 << 20
        thread.qualityOfService = .userInitiated
        thread.start()
    }

    func async(_ job: @escaping () -> Void) {
        lock.lock()
        jobs.append(job)
        lock.unlock()
        waiting.signal()
    }

    /// Not from the worker itself.
    func sync(_ job: @escaping () -> Void) {
        let done = DispatchSemaphore(value: 0)
        async {
            job()
            done.signal()
        }
        done.wait()
    }
}

/// Only on the worker. The model is loaded on first use, and stays loaded.
enum Engine {
    private nonisolated(unsafe) static var loaded: UnsafeMutableRawPointer?

    static var pointer: UnsafeMutableRawPointer? {
        if loaded == nil { loaded = mathocr_engine_new() }
        return loaded
    }

    /// The exercises as JSON. Nothing if it failed.
    static func read(_ picture: mathocr_picture) -> String? {
        take(mathocr_read(pointer, picture))
    }
}

/// The exercise that the camera is pointed at. The box is 0 to 1, across and down the picture.
struct Seen: Equatable {
    let latex: String
    let x, y, width, height: Double
    let tapped: Bool

    fileprivate init?(_ target: mathocr_target) {
        guard let latex = take(target.latex) else { return nil }
        self.latex = latex
        (x, y, width, height, tapped) = (target.x, target.y, target.width, target.height, target.tapped)
    }
}

/// See focus.h.
final class Focus: @unchecked Sendable {
    private let focus = mathocr_focus_new()

    deinit { mathocr_focus_delete(focus) }

    /// Only on the worker. A picture with more than `maxPieces` pieces isn't read.
    func look(_ picture: mathocr_picture, maxPieces: Int32) -> Seen? {
        Seen(mathocr_focus_look(focus, Engine.pointer, picture, maxPieces))
    }

    /// 0 to 1
    func tap(x: Double, y: Double) -> Seen? {
        Seen(mathocr_focus_tap(focus, x, y))
    }
}

/// One symbol of an exercise. Digits are one by one.
enum Symbol: Decodable, Equatable {
    case sign(String)
    case blank
    case fraction(top: [Symbol], bottom: [Symbol])

    private enum Keys: CodingKey { case top, bottom }

    init(from decoder: Decoder) throws {
        if let text = try? decoder.singleValueContainer().decode(String.self) {
            self = text.isEmpty ? .blank : .sign(text)
        } else {
            let parts = try decoder.container(keyedBy: Keys.self)
            self = try .fraction(top: parts.decode([Symbol].self, forKey: .top), bottom: parts.decode([Symbol].self, forKey: .bottom))
        }
    }
}

/// Before symbol `index` of a row, or of one part of a fraction in it. With `selected`, the symbol before it is selected.
struct Caret: Equatable {
    var row: Int
    var fraction = -1
    var bottom = false
    var index = 0
    var selected = false
}

/// An exercise to draw; see editor.h.
struct Sum: Decodable, Equatable {
    let vertical: Bool
    let division: String // of a long division, how its bar is drawn: longdiv, left or right. Its rows are the answer, the divisor and the dividend.
    let width, height: Double // at font size 1
    let spoken: String
    let rows: [[Symbol]?] // nil is the line above the answer

    init(vertical: Bool, division: String = "", width: Double, height: Double, spoken: String, rows: [[Symbol]?]) {
        (self.vertical, self.division, self.width, self.height, self.spoken, self.rows) = (vertical, division, width, height, spoken, rows)
    }

    init(latex: String) {
        let json = take(mathocr_drawing(latex)) ?? ""
        self = (try? JSONDecoder().decode(Sum.self, from: Data(json.utf8))) ?? Sum(vertical: false, width: 1, height: 1, spoken: "", rows: [])
    }
}

/// An exercise while the user fixes it; see editor.h.
final class Editor {
    struct State: Decodable {
        let sum: Sum
        let latex: String // empty if there's nothing left
        let off: Set<String> // keys that can't be pressed
        let caret: Caret

        private enum Keys: CodingKey { case latex, off, row, fraction, bottom, index, selected }

        init(from decoder: Decoder) throws {
            sum = try Sum(from: decoder)
            let all = try decoder.container(keyedBy: Keys.self)
            latex = try all.decode(String.self, forKey: .latex)
            off = try all.decode(Set<String>.self, forKey: .off)
            caret = try Caret(
                row: all.decode(Int.self, forKey: .row), fraction: all.decode(Int.self, forKey: .fraction),
                bottom: all.decode(Bool.self, forKey: .bottom), index: all.decode(Int.self, forKey: .index),
                selected: all.decode(Bool.self, forKey: .selected))
        }
    }

    private let editor: UnsafeMutableRawPointer?

    init(latex: String) { editor = mathocr_editor_new(latex) }

    deinit { mathocr_editor_delete(editor) }

    var state: State {
        // Our own JSON: it can't be wrong, and there's a test.
        try! JSONDecoder().decode(State.self, from: Data((take(mathocr_editor_state(editor)) ?? "").utf8))
    }

    func press(_ key: String) { mathocr_editor_press(editor, key) }

    func place(_ caret: Caret) {
        mathocr_editor_place(editor, Int32(caret.row), Int32(caret.fraction), caret.bottom, Int32(caret.index), caret.selected)
    }
}

/// How to show a picture so that it fills the view: what part of it is seen.
func visible(width: Int, height: Int, viewWidth: Double, viewHeight: Double) -> (x: Int, y: Int, width: Int, height: Int) {
    guard width > 0, height > 0, viewWidth > 0, viewHeight > 0 else { return (0, 0, width, height) }
    let aspect = viewWidth / viewHeight
    let w = min(width, max(1, Int((Double(height) * aspect).rounded())))
    let h = min(height, max(1, Int((Double(width) / aspect).rounded())))
    return ((width - w) / 2, (height - h) / 2, w, h)
}
