// swift-tools-version:5.9
import PackageDescription

let package = Package(
    name: "MathOcr",
    platforms: [.iOS(.v15)],
    products: [.library(name: "MathOcr", targets: ["MathOcr"])],
    targets: [
        .target(name: "MathOcr", dependencies: ["MathOcrCore"]),
        .binaryTarget(name: "MathOcrCore", path: "MathOcrCore.xcframework"), // made by build-core.sh
    ]
)
