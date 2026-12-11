import XCTest

/// The whole scanner, in the simulator. It has no camera, so the scanner gets a picture.
final class ScanTests: XCTestCase {
    private let app = XCUIApplication()

    private func picture(_ name: String) {
        let shot = XCTAttachment(screenshot: app.screenshot())
        shot.name = name
        shot.lifetime = .keepAlways
        add(shot)
    }

    func testScan() {
        continueAfterFailure = false
        app.launchEnvironment["MATHOCR_TEST_IMAGE"] = URL(fileURLWithPath: #filePath).deletingLastPathComponent().appendingPathComponent("worksheet.png").path
        app.launch()
        app.buttons["Scan"].tap()

        let preview = app.buttons["preview"]
        XCTAssertTrue(preview.waitForExistence(timeout: 20))
        picture("1 camera")
        preview.tap()
        XCTAssertTrue(app.buttons["Use Exercise"].waitForExistence(timeout: 5))
        app.buttons["9"].tap()
        picture("2 editor")
        app.buttons["Use Exercise"].tap()

        XCTAssertTrue(app.buttons["Scan More"].waitForExistence(timeout: 5))
        picture("3 list")
        app.buttons["Scan More"].tap()
        XCTAssertTrue(preview.waitForExistence(timeout: 20))
        app.buttons["Close"].tap() // back to the list: nothing gets lost
        app.buttons["Confirm"].tap()

        XCTAssertTrue(app.buttons["Scan"].waitForExistence(timeout: 5))
        XCTAssertEqual(app.descendants(matching: .any).matching(NSPredicate(format: "label == %@", "17 + 4 = 219")).count, 1)
        picture("4 result")
    }
}
