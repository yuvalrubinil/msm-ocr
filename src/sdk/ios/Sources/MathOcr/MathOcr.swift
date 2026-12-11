import MathOcrCore
import SwiftUI
import UIKit

/// One exercise that the user scanned.
public struct ScannedExercise: Hashable, Sendable {
    /// Such as `\frac{12}{36} = \frac{\square}{3}`, where `\square` is a blank. `MathExercise` draws it.
    public let latex: String
    /// Did the user change what the camera read?
    public let edited: Bool
}

/// The words in the scanner, to translate or change.
public struct ScannerLabels: Sendable {
    // On the camera
    public var aim = "Point the camera at an exercise"
    public var noCamera = "Allow the camera in Settings"
    public var failed = "The camera isn't working"
    // Fixing an exercise
    public var title = "Check the Exercise"
    public var help = "Tap anything to fix it"
    public var done = "Use Exercise"
    public var cancel = "Cancel"
    // What was scanned so far
    public var list = "Exercises"
    public var more = "Scan More"
    public var confirm = "Confirm"
    // For VoiceOver
    public var close = "Close"
    public var remove = "Remove"
    public var delete = "Delete"
    public var fraction = "Fraction"
    public var blank = "Blank"
    public var left = "Left"
    public var right = "Right"

    public init() {}
}

/// Without SwiftUI: the scanner for UIKit, and reading a photo.
public enum MathOcr {
    /// Opens the scanner, and gives what the user scanned. Nothing, if they closed it.
    @MainActor
    public static func scan(from controller: UIViewController, labels: ScannerLabels = ScannerLabels()) async -> [ScannedExercise] {
        await withCheckedContinuation { waiting in
            weak var opened: ScannerController?
            let scanner = MathScanner(
                labels: labels, dismisses: false,
                onResult: {
                    opened?.result = $0
                    opened?.dismiss(animated: true)
                },
                onCancel: { opened?.dismiss(animated: true) })
            let screen = ScannerController(rootView: scanner)
            screen.modalPresentationStyle = .fullScreen
            screen.onGone = { waiting.resume(returning: $0) }
            opened = screen
            var top = controller
            while let next = top.presentedViewController { top = next }
            top.present(screen, animated: true)
        }
    }

    public enum ReadError: Error {
        case photoUnreadable, modelFailed
    }

    public struct Exercise: Hashable, Sendable {
        public let latex: String
        /// In pixels of the upright photo.
        public let box: CGRect
        /// That of the least certain symbol, 0 to 1.
        public let confidence: Double
    }

    /// Every exercise in a photo of a worksheet. Nothing leaves the device.
    public static func read(_ image: UIImage) async throws -> [Exercise] {
        try await withCheckedThrowingContinuation { waiting in
            Worker.shared.async {
                waiting.resume(with: Result { try readNow(image) })
            }
        }
    }

    private static func readNow(_ image: UIImage) throws -> [Exercise] {
        guard Engine.pointer != nil else { throw ReadError.modelFailed }
        guard let pixels = Pixels(image, longSide: 1600) else { throw ReadError.photoUnreadable } // what the engine works at
        struct Page: Decodable {
            struct Exercise: Decodable {
                let latex: String
                let box: [Double]
                let confidence: Double
            }
            let exercises: [Exercise]
        }
        guard let json = Engine.read(pixels.picture), let page = try? JSONDecoder().decode(Page.self, from: Data(json.utf8)) else { throw ReadError.photoUnreadable }
        return page.exercises.map {
            let b = $0.box.map { ($0 * pixels.scale).rounded() }
            return Exercise(latex: $0.latex, box: CGRect(x: b[0], y: b[1], width: b[2], height: b[3]), confidence: $0.confidence)
        }
    }
}

/// A picture the right way up, for the engine.
final class Pixels {
    let scale: Double // how many times larger the photo is
    let picture: mathocr_picture
    private let memory: UnsafeMutableRawPointer

    init?(_ image: UIImage, longSide: Double) {
        let w = Double(image.size.width * image.scale), h = Double(image.size.height * image.scale)
        guard min(w, h) >= 16, max(w, h) <= min(w, h) * 20 else { return nil }
        scale = max(1, max(w, h) / longSide)
        let width = Int(w / scale), height = Int(h / scale)
        guard let memory = calloc(height, width * 4) else { return nil }
        self.memory = memory
        picture = mathocr_picture(bgra: UnsafePointer(memory.assumingMemoryBound(to: UInt8.self)), width: Int32(width), height: Int32(height), stride: Int32(width * 4))
        guard let context = CGContext(
            data: memory, width: width, height: height, bitsPerComponent: 8, bytesPerRow: width * 4,
            space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue)
        else { return nil }
        let all = CGRect(x: 0, y: 0, width: width, height: height)
        context.setFillColor(UIColor.white.cgColor) // anything see-through is on white paper
        context.fill(all)
        // UIKit's y goes down.
        context.translateBy(x: 0, y: CGFloat(height))
        context.scaleBy(x: 1, y: -1)
        UIGraphicsPushContext(context)
        image.draw(in: all)
        UIGraphicsPopContext()
    }

    deinit { free(memory) }
}

final class ScannerController: UIHostingController<MathScanner> {
    var result: [ScannedExercise] = []
    var onGone: (([ScannedExercise]) -> Void)?

    override func viewDidDisappear(_ animated: Bool) {
        super.viewDidDisappear(animated)
        guard isBeingDismissed else { return }
        onGone?(result)
        onGone = nil
    }
}
