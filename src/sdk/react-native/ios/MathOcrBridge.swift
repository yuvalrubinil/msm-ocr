import UIKit

/// The Swift SDK, for RCTMathOcr.mm: Objective-C can't use Swift's types.
@objc(MathOcrBridge)
public final class MathOcrBridge: NSObject {
    /// Gives `[{latex, edited}]`.
    @MainActor
    @objc(scanFrom:labels:done:)
    public static func scan(from controller: UIViewController, labels names: [String: Any], done: @escaping ([[String: Any]]) -> Void) {
        var labels = ScannerLabels()
        let all: [(String, WritableKeyPath<ScannerLabels, String>)] = [
            ("aim", \.aim), ("noCamera", \.noCamera), ("failed", \.failed), ("title", \.title), ("help", \.help), ("done", \.done),
            ("cancel", \.cancel), ("list", \.list), ("more", \.more), ("confirm", \.confirm), ("close", \.close), ("remove", \.remove),
            ("delete", \.delete), ("fraction", \.fraction), ("blank", \.blank), ("left", \.left), ("right", \.right),
        ]
        for (name, path) in all {
            if let word = names[name] as? String { labels[keyPath: path] = word }
        }
        let words = labels
        Task { @MainActor in
            done(await MathOcr.scan(from: controller, labels: words).map { ["latex": $0.latex, "edited": $0.edited] })
        }
    }

    /// Gives JSON like Android's: `{width, height, exercises: [{latex, box, confidence}]}`, or nothing and an error's code.
    @objc(read:done:)
    public static func read(_ uri: String, done: @escaping (String?, String?) -> Void) {
        let file = uri.contains("://") ? URL(string: uri) : URL(fileURLWithPath: uri)
        Task {
            guard let file, let data = try? Data(contentsOf: file), let image = UIImage(data: data) else { return done(nil, "PHOTO_UNREADABLE") }
            do {
                let exercises = try await MathOcr.read(image).map { e -> [String: Any] in
                    ["latex": e.latex, "box": [e.box.minX, e.box.minY, e.box.width, e.box.height].map { Int($0) }, "confidence": e.confidence]
                }
                let page: [String: Any] = ["width": Int(image.size.width * image.scale), "height": Int(image.size.height * image.scale), "exercises": exercises]
                done(String(decoding: try JSONSerialization.data(withJSONObject: page), as: UTF8.self), nil)
            } catch MathOcr.ReadError.modelFailed {
                done(nil, "MODEL_FAILED")
            } catch {
                done(nil, "PHOTO_UNREADABLE")
            }
        }
    }
}
