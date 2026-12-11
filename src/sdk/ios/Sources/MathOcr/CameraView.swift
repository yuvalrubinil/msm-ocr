import AVFoundation
import MathOcrCore
import SwiftUI
import UIKit

/// The back camera. Reads what it shows, over and over.
struct CameraView: UIViewRepresentable {
    var paused: Bool // keep showing the camera, but stop reading
    var onSeen: (Seen?) -> Void
    var onFail: () -> Void

    func makeUIView(context: Context) -> CameraUIView { CameraUIView() }

    func updateUIView(_ view: CameraUIView, context: Context) {
        view.onSeen = onSeen
        view.onFail = onFail
        view.paused = paused
    }

    static func dismantleUIView(_ view: CameraUIView, coordinator: ()) { view.release() }
}

final class CameraUIView: UIView {
    var onSeen: (Seen?) -> Void = { _ in }
    var onFail: () -> Void = {}
    var paused = false {
        didSet { frames.set(paused: paused) }
    }

    private let frames = Frames()
    private let session = AVCaptureSession()
    private let queue = DispatchQueue(label: "mathocr.session") // everything slow about the session
    private var device: AVCaptureDevice?
    private var started = false
    private var released = false

    override class var layerClass: AnyClass { AVCaptureVideoPreviewLayer.self }
    private var preview: AVCaptureVideoPreviewLayer { layer as! AVCaptureVideoPreviewLayer }

    init() {
        super.init(frame: .zero)
        preview.videoGravity = .resizeAspectFill
        clipsToBounds = true
        addGestureRecognizer(UITapGestureRecognizer(target: self, action: #selector(tapped)))
        frames.onSeen = { [weak self] seen in
            DispatchQueue.main.async {
                guard let self, !self.released, !self.paused else { return }
                self.onSeen(seen)
            }
        }
        let center = NotificationCenter.default
        center.addObserver(self, selector: #selector(restart), name: Notification.Name("AVCaptureSessionRuntimeErrorNotification"), object: session)
        center.addObserver(self, selector: #selector(focusAnywhere), name: Notification.Name("AVCaptureDeviceSubjectAreaDidChangeNotification"), object: nil)
    }

    @available(*, unavailable)
    required init?(coder: NSCoder) { fatalError() }

    override func didMoveToWindow() {
        super.didMoveToWindow()
        guard window != nil, !started else { return }
        started = true
        start()
    }

    override func layoutSubviews() {
        super.layoutSubviews()
        frames.set(viewSize: bounds.size)
        turn()
    }

    /// For good.
    func release() {
        released = true
        frames.set(paused: true)
        queue.async { [session] in session.stopRunning() }
    }

    private func start() {
        #if targetEnvironment(simulator)
        // The simulator has no camera. Show it a picture instead.
        if let path = ProcessInfo.processInfo.environment["MATHOCR_TEST_IMAGE"], let image = UIImage(contentsOfFile: path) { return pretend(image) }
        #endif
        guard let device = AVCaptureDevice.default(.builtInWideAngleCamera, for: .video, position: .back),
              let input = try? AVCaptureDeviceInput(device: device)
        else { return fail("There's no back camera") }
        self.device = device
        preview.session = session
        let output = AVCaptureVideoDataOutput()
        output.videoSettings = [kCVPixelBufferPixelFormatTypeKey as String: kCVPixelFormatType_32BGRA]
        output.alwaysDiscardsLateVideoFrames = true // those that come while reading
        output.setSampleBufferDelegate(frames, queue: frames.queue)
        queue.async { [session] in
            session.beginConfiguration()
            session.sessionPreset = session.canSetSessionPreset(.hd1920x1080) ? .hd1920x1080 : .high
            let fine = session.canAddInput(input) && session.canAddOutput(output)
            if fine {
                session.addInput(input)
                session.addOutput(output)
            }
            session.commitConfiguration()
            if fine { session.startRunning() }
            DispatchQueue.main.async { [weak self] in
                guard let self else { return }
                if !fine { return self.fail("The camera can't be set up") }
                self.turn()
                self.focusAnywhere()
            }
        }
    }

    @objc private func restart() {
        DispatchQueue.main.async { [weak self] in
            guard let self, !self.released else { return }
            self.queue.async { [session = self.session] in session.startRunning() }
        }
    }

    /// Turns the camera's picture the way the phone is held.
    private func turn() {
        let way: AVCaptureVideoOrientation
        switch window?.windowScene?.interfaceOrientation {
        case .landscapeLeft: way = .landscapeLeft
        case .landscapeRight: way = .landscapeRight
        case .portraitUpsideDown: way = .portraitUpsideDown
        default: way = .portrait
        }
        for connection in session.connections + [preview.connection].compactMap({ $0 }) where connection.isVideoOrientationSupported && connection.videoOrientation != way {
            connection.videoOrientation = way
        }
    }

    /// Aims the camera's focus and exposure at one place, and reads the exercise there.
    @objc private func tapped(_ tap: UITapGestureRecognizer) {
        guard !released, !paused, bounds.width > 0, bounds.height > 0 else { return }
        let point = tap.location(in: self)
        focus(preview.captureDevicePointConverted(fromLayerPoint: point), .autoFocus, .autoExpose, untilItMoves: true)
        onSeen(frames.focus.tap(x: point.x / bounds.width, y: point.y / bounds.height))
    }

    @objc private func focusAnywhere() {
        focus(CGPoint(x: 0.5, y: 0.5), .continuousAutoFocus, .continuousAutoExposure, untilItMoves: false)
    }

    private func focus(_ point: CGPoint, _ focus: AVCaptureDevice.FocusMode, _ exposure: AVCaptureDevice.ExposureMode, untilItMoves: Bool) {
        guard let device, (try? device.lockForConfiguration()) != nil else { return }
        if device.isFocusPointOfInterestSupported, device.isFocusModeSupported(focus) {
            device.focusPointOfInterest = point
            device.focusMode = focus
        }
        if device.isExposurePointOfInterestSupported, device.isExposureModeSupported(exposure) {
            device.exposurePointOfInterest = point
            device.exposureMode = exposure
        }
        device.isSubjectAreaChangeMonitoringEnabled = untilItMoves
        device.unlockForConfiguration()
    }

    private func fail(_ why: String) {
        print("MathOcr: \(why)")
        DispatchQueue.main.async { [weak self] in self?.onFail() } // not while SwiftUI is drawing
    }

    #if targetEnvironment(simulator)
    private func pretend(_ image: UIImage) {
        let view = UIImageView(frame: bounds)
        view.image = image
        view.contentMode = .scaleAspectFill
        view.autoresizingMask = [.flexibleWidth, .flexibleHeight]
        addSubview(view)
        guard let pixels = Pixels(image, longSide: 1920) else { return fail("A bad picture") }
        Timer.scheduledTimer(withTimeInterval: 0.3, repeats: true) { [weak self] timer in
            guard let self, !self.released else { return timer.invalidate() }
            self.frames.queue.async { [frames = self.frames] in withExtendedLifetime(pixels) { frames.read(pixels.picture) } }
        }
    }
    #endif
}

/// Reads the camera's pictures, one at a time, on its own queue.
private final class Frames: NSObject, AVCaptureVideoDataOutputSampleBufferDelegate, @unchecked Sendable {
    let queue = DispatchQueue(label: "mathocr.frames", qos: .userInitiated)
    let focus = Focus()
    var onSeen: (Seen?) -> Void = { _ in }

    private let lock = NSLock()
    private var viewSize = CGSize.zero
    private var paused = false

    func set(viewSize: CGSize) {
        lock.lock()
        self.viewSize = viewSize
        lock.unlock()
    }

    func set(paused: Bool) {
        lock.lock()
        self.paused = paused
        lock.unlock()
    }

    func captureOutput(_ output: AVCaptureOutput, didOutput sample: CMSampleBuffer, from connection: AVCaptureConnection) {
        guard let image = CMSampleBufferGetImageBuffer(sample) else { return }
        CVPixelBufferLockBaseAddress(image, .readOnly)
        defer { CVPixelBufferUnlockBaseAddress(image, .readOnly) }
        guard let base = CVPixelBufferGetBaseAddress(image) else { return }
        read(mathocr_picture(
            bgra: UnsafePointer(base.assumingMemoryBound(to: UInt8.self)), width: Int32(CVPixelBufferGetWidth(image)),
            height: Int32(CVPixelBufferGetHeight(image)), stride: Int32(CVPixelBufferGetBytesPerRow(image))))
    }

    /// Reads the part that's on the screen.
    func read(_ picture: mathocr_picture) {
        lock.lock()
        let (size, stop) = (viewSize, paused)
        lock.unlock()
        if stop || size.width <= 0 || size.height <= 0 { return }
        let part = visible(width: Int(picture.width), height: Int(picture.height), viewWidth: Double(size.width), viewHeight: Double(size.height))
        let shown = mathocr_picture(bgra: picture.bgra + part.y * Int(picture.stride) + part.x * 4, width: Int32(part.width), height: Int32(part.height), stride: picture.stride)
        var seen: Seen?
        // More pieces than 500 aren't on any worksheet that's close enough to read.
        Worker.shared.sync { seen = self.focus.look(shown, maxPieces: 500) }
        onSeen(seen)
    }
}
